// GLES backend for the canvases that change every frame (native half: src/native/ccgl.c).
// pmjs keeps its software canvas; each surface here may hold a CPU copy, a GPU copy or both:
//   - the main canvas, and any canvas that keeps changing while it is drawn from, live on the GPU;
//   - images and static canvases (map chunks, fonts) are uploaded once and only sampled;
//   - an operation without a GPU path runs in pmjs's software and the result is uploaded.
// CC_GL_ADDON=<ccgl.node> enables it, CC_GL=0 disables it. CC_VERIFY=1 also runs every operation in
// software, on the same input, so crosscodeGl.compare() can measure the difference.
'use strict';

globalThis.crosscodeGl = (function() {
  var env = NativeHost.runtime.env, path = env('CC_GL_ADDON');
  if (!path || env('CC_GL') === '0') return null;
  var gl = __pmjsBuiltinRequire('node:module').createRequire(path)(path);
  gl.init();

  var verify = env('CC_VERIFY') === '1';
  var host = NativeHost.canvas, raw = Object.assign({}, host), prototype = CanvasContext2D.prototype;
  // Same order as factors[] in ccgl.c. The last two also change pixels outside the drawn area.
  var MODES = { 'source-over': 0, lighter: 1, 'source-atop': 2, 'destination-out': 3, 'destination-over': 4,
    screen: 5, xor: 6, copy: 7, 'destination-in': 8 };
  var REPLACE = 7, UNBOUNDED = 7, RECORD = 24, MAX_QUADS = 4096, PROMOTE_AFTER = 3;
  var surfaces = new Map();
  var records = new Float32Array(RECORD * MAX_QUADS), count = 0, batch = 1, software = false;
  var stats = { quads: 0, draws: 0, flushes: 0, uploads: 0, uploadBytes: 0, textureBytes: 0, slow: Object.create(null) };

  function slow(reason) { stats.slow[reason] = (stats.slow[reason] || 0) + 1; }
  function flush() {
    if (!count) return;
    var size = count;
    count = 0; batch++;
    stats.flushes++; stats.quads += size;
    stats.draws += gl.flush(records, size);
  }

  function surface(handle, width, height, canvas) {
    var item = { handle: handle, width: width, height: height, canvas: canvas, empty: canvas,
      texture: 0, target: false, cpu: true, gpu: false, live: false, released: false, uploads: 0, batch: 0 };
    surfaces.set(handle, item);
    return item;
  }
  // Kept on the resource too: loading draws hundreds of thousands of times.
  function surfaceOf(resource, width, height) {
    var item = resource._crosscodeSurface;
    if (item && !item.released) return item;
    return resource._crosscodeSurface = surfaces.get(resource.handle) ||
      surface(resource.handle, resource.width || width, resource.height || height, false);
  }
  function targetOf(context) {
    var canvas = context.canvas, item = surfaceOf(canvas._ensureNativeCanvas(), canvas.width, canvas.height);
    if (canvas === globalThis.crosscodeCanvas) item.live = true;
    return item;
  }
  function pixelsOf(item) {
    if (item.canvas) return raw.readPremultipliedPixels(item.handle, 0, 0, item.width, item.height);
    var copy = raw.create(item.width, item.height);
    try {
      raw.drawImage(copy.handle, item.handle, 0, 0, item.width, item.height, 0, 0, item.width, item.height, 1, false);
      return raw.readPremultipliedPixels(copy.handle, 0, 0, item.width, item.height);
    } finally { raw.release(copy.handle); }
  }
  function dropTexture(item) {
    if (!item.texture) return;
    if (item.batch === batch) flush();
    gl.release(item.texture);
    stats.textureBytes -= item.width * item.height * 4;
    item.texture = 0; item.gpu = item.target = false;
  }
  function toGpu(item, target) {
    // Only targets can be newer than their CPU copy, so a plain texture is safe to rebuild.
    if (target && item.texture && !item.target) dropTexture(item);
    if (item.gpu) return;
    var pixels = item.empty ? null : pixelsOf(item);
    if (!item.texture) {
      item.texture = gl.create(item.width, item.height, pixels || (target ? null : pixelsOf(item)), target ? 1 : 0);
      item.target = !!target;
      stats.textureBytes += item.width * item.height * 4;
    } else {
      if (item.batch === batch) flush();
      gl.update(item.texture, 0, 0, item.width, item.height, pixels || pixelsOf(item));
    }
    item.gpu = true;
    stats.uploads++; stats.uploadBytes += item.width * item.height * 4;
    if (item.canvas && ++item.uploads >= PROMOTE_AFTER) item.live = true;
  }
  function toCpu(item) {
    if (item.cpu) return;
    flush();
    raw.writePremultipliedPixels(item.handle, 0, 0, item.width, item.height, gl.read(item.texture));
    item.cpu = true;
  }

  // Intersection of the clip regions as whole pixels; undefined when one is not an upright rectangle.
  var NO_CLIP = [0, 0, -1, -1];
  function clipOf(context) {
    var regions = context._clipPaths;
    if (!regions.length) return NO_CLIP;
    var left = 0, top = 0, right = context.canvas.width, bottom = context.canvas.height;
    for (var index = 0; index < regions.length; index++) {
      var path = regions[index].paths.length === 1 && regions[index].paths[0];
      if (!path || path.length < 4 || path.length > 5) return undefined;
      var a = path[0], c = path[2];
      for (var corner = 0; corner < 4; corner++) {
        var next = path[(corner + 1) % 4];
        // Each edge changes exactly one coordinate, between the two opposite corners.
        if (path[corner][0] !== a[0] && path[corner][0] !== c[0] || path[corner][1] !== a[1] && path[corner][1] !== c[1] ||
            path[corner][0] !== next[0] && path[corner][1] !== next[1]) return undefined;
      }
      // A pixel belongs to the clip when its center does.
      left = Math.max(left, Math.ceil(Math.min(a[0], c[0]) - 0.5)); right = Math.min(right, Math.ceil(Math.max(a[0], c[0]) - 0.5));
      top = Math.max(top, Math.ceil(Math.min(a[1], c[1]) - 0.5)); bottom = Math.min(bottom, Math.ceil(Math.max(a[1], c[1]) - 0.5));
    }
    return [left, top, Math.max(0, right - left), Math.max(0, bottom - top)];
  }

  function emit(target, texture, mode, linear, clip, r, g, b, a, x, y, ux, uy, vx, vy, su, sv, sw, sh) {
    if (count === MAX_QUADS) flush();
    var at = count++ * RECORD;
    records[at] = target.texture; records[at + 1] = texture; records[at + 2] = mode; records[at + 3] = linear ? 1 : 0;
    records[at + 4] = clip[0]; records[at + 5] = clip[1]; records[at + 6] = clip[2]; records[at + 7] = clip[3];
    records[at + 8] = r; records[at + 9] = g; records[at + 10] = b; records[at + 11] = a;
    records[at + 12] = x; records[at + 13] = y; records[at + 14] = ux; records[at + 15] = uy;
    records[at + 16] = vx; records[at + 17] = vy;
    records[at + 18] = su; records[at + 19] = sv; records[at + 20] = sw; records[at + 21] = sh;
    target.batch = batch; target.empty = false;
    if (!verify) target.cpu = false;
  }
  function covers(target, clip, x, y, ux, uy, vx, vy) {
    return clip === NO_CLIP && !uy && !vx && Math.min(x, x + ux) <= 0 && Math.min(y, y + vy) <= 0 &&
      Math.max(x, x + ux) >= target.width && Math.max(y, y + vy) >= target.height;
  }
  // Each returns false when the operation needs software, PLAIN when nothing in it is on the GPU.
  var PLAIN = 2, NO_SHADOW = 'rgba(0, 0, 0, 0)';
  function drawImage(context, args) {
    var source = args[0];
    var resource = source && (source._nativeImage || source._renderImage || source._nativeCanvas ||
      source._ensureNativeCanvas && source._ensureNativeCanvas());
    if (!resource || args.length !== 3 && args.length !== 5 && args.length !== 9) return false;
    var image = surfaceOf(resource, source.width, source.height), target = targetOf(context);
    if (image === target) return false;
    // What was drawn on the GPU stays there.
    if (!image.cpu || image.live) target.live = true;
    if (!target.live) { target.gpu = target.empty = false; return PLAIN; }

    var width = source.naturalWidth || source.width, height = source.naturalHeight || source.height;
    var sx = 0, sy = 0, sw = width, sh = height, dx, dy, dw, dh;
    if (args.length === 9) {
      sx = +args[1]; sy = +args[2]; sw = +args[3]; sh = +args[4]; dx = +args[5]; dy = +args[6]; dw = +args[7]; dh = +args[8];
    } else {
      dx = +args[1]; dy = +args[2]; dw = args.length === 5 ? +args[3] : sw; dh = args.length === 5 ? +args[4] : sh;
    }
    if (!Number.isFinite(sx + sy + sw + sh + dx + dy + dw + dh)) return true;
    // As pmjs: negative sizes do not mirror, and the part outside the source is cropped.
    if (sw < 0) { sx += sw; sw = -sw; }
    if (sh < 0) { sy += sh; sh = -sh; }
    if (dw < 0) { dx += dw; dw = -dw; }
    if (dh < 0) { dy += dh; dh = -dh; }
    var t = context._transform;
    if (!sw || !sh || !dw || !dh || !(t[0] * t[3] - t[1] * t[2])) return true;
    var left = Math.max(0, sx), top = Math.max(0, sy);
    var right = Math.min(image.width, sx + sw), bottom = Math.min(image.height, sy + sh);
    if (right <= left || bottom <= top) return true;
    dx += (left - sx) / sw * dw; dy += (top - sy) / sh * dh;
    dw *= (right - left) / sw; dh *= (bottom - top) / sh;
    sx = left; sy = top; sw = right - left; sh = bottom - top;

    var mode = MODES[context._compositeOperation], clip = clipOf(context);
    if (mode === undefined || !clip) return false;
    if (!clip[2] || !clip[3]) return true;
    var x = t[0] * dx + t[2] * dy + t[4], y = t[1] * dx + t[3] * dy + t[5];
    var ux = t[0] * dw, uy = t[1] * dw, vx = t[2] * dh, vy = t[3] * dh;
    if (mode >= UNBOUNDED) { if (!covers(target, clip, x, y, ux, uy, vx, vy)) return false; }
    else if (Math.max(x, x + ux, x + vx, x + ux + vx) <= 0 || Math.max(y, y + uy, y + vy, y + uy + vy) <= 0 ||
      Math.min(x, x + ux, x + vx, x + ux + vx) >= target.width ||
      Math.min(y, y + uy, y + vy, y + uy + vy) >= target.height) return true;
    // Upload first: it can flush, and the record must name final textures.
    toGpu(target, true); toGpu(image, image.target);
    image.batch = batch;
    // Chromium scales paint alpha in 1/256 steps.
    var alpha = Math.round(context._globalAlpha * 256) / 256;
    emit(target, image.texture, mode, canvasImageSmoothing(context, sw, sh, dw, dh), clip, alpha, alpha, alpha, alpha,
      x, y, ux, uy, vx, vy, sx, sy, sw, sh);
    image.batch = batch;
    return true;
  }
  // Pixel runs [start, length, coverage] of one axis, cropped to the canvas: at most a partial pixel at each end.
  function spans(from, to, limit) {
    from = Math.max(0, from); to = Math.min(limit, to);
    if (to <= from) return [];
    var first = Math.ceil(from), last = Math.floor(to), runs = [];
    if (first > last) return [[last, 1, to - from]];
    if (from < first) runs.push([first - 1, 1, first - from]);
    if (last > first) runs.push([first, last - first, 1]);
    if (to > last) runs.push([last, 1, to - last]);
    return runs;
  }
  function fill(context, args, clear) {
    var target = targetOf(context);
    if (!target.live) return false;
    var x = +args[0], y = +args[1], width = +args[2], height = +args[3];
    if (!Number.isFinite(x + y + width + height)) return true;
    var area = axisAlignedRect(context, x, y, width, height), mode = clear ? REPLACE : MODES[context._compositeOperation];
    // Patterns, gradients and rotated areas are painted by pmjs.
    if (!area || mode === undefined || !clear && typeof context._fillStyle !== 'string') return false;
    var clip = clipOf(context);
    if (!clip) return false;
    if (!area.width || !area.height || !clip[2] || !clip[3]) return true;
    var whole = covers(target, clip, area.x, area.y, area.width, 0, 0, area.height);
    if (!clear && mode >= UNBOUNDED && !whole) return false;
    // A camera zoom gives every full-screen fill fractional edges, mostly outside the canvas.
    var columns = spans(area.x, area.x + area.width, target.width), rows = spans(area.y, area.y + area.height, target.height);
    if (!columns.length || !rows.length) return true;
    function partial(run) { return run[2] < 1; }
    // Replacing cannot express partial coverage.
    if (mode === REPLACE && (columns.some(partial) || rows.some(partial))) return false;
    // Nothing of the old content survives, so do not upload it.
    if (clear && whole && !target.gpu) target.empty = true;
    toGpu(target, true);
    var color = clear ? 0 : premultiplyCanvasColor(colorWithGlobalAlpha(context._fillStyle, context._globalAlpha));
    rows.forEach(function(row) {
      columns.forEach(function(column) {
        var unit = row[2] * column[2] / 255;
        emit(target, 0, mode, false, clip, (color >>> 24) * unit, (color >>> 16 & 255) * unit, (color >>> 8 & 255) * unit,
          (color & 255) * unit, column[0], row[0], column[1], 0, 0, row[1], 0, 0, 1, 1);
      });
    });
    return true;
  }

  function override(name, fast) {
    var original = prototype[name];
    prototype[name] = function() {
      if (software || this._shadowColor !== NO_SHADOW || !this.canvas.width || !this.canvas.height) return original.apply(this, arguments);
      var done = fast(this, arguments);
      if (!done) return original.apply(this, arguments);
      if (done === PLAIN || verify && targetOf(this).live) {
        software = true;
        try { original.apply(this, arguments); } finally { software = false; }
      }
    };
  }
  override('drawImage', drawImage);
  override('fillRect', function(context, args) { return fill(context, args, false); });
  override('clearRect', function(context, args) { return fill(context, args, true); });

  // Shapes and text on a live canvas: painted in software on a clear sheet, then composited.
  var sheet = null, sheetSize = '';
  function paintOnSheet(target, name, args) {
    var mode = 0, descriptor = name === 'paintPath' || name === 'paintCircle' ? args[1] : null;
    if (descriptor) {
      mode = MODES[descriptor.composite];
      if (mode > 1 || mode === undefined || descriptor.clear) return undefined;
      descriptor.composite = 'source-over';
    }
    var size = target.width + 'x' + target.height;
    if (sheetSize !== size) {
      if (sheet) host.release(sheet.handle);
      sheet = host.create(target.width, target.height); sheetSize = size;
    }
    raw.clear(sheet.handle);
    var result = raw[name].apply(host, [sheet.handle].concat(Array.prototype.slice.call(args, 1)));
    if (descriptor) descriptor.composite = mode ? 'lighter' : 'source-over';
    if (result === false) return false;
    var paint = surfaces.get(sheet.handle);
    paint.gpu = paint.empty = paint.live = false; paint.uploads = 0;
    toGpu(target, true); toGpu(paint, false);
    emit(target, paint.texture, mode, false, NO_CLIP, 1, 1, 1, 1, 0, 0, target.width, 0, 0, target.height, 0, 0, target.width, target.height);
    paint.batch = batch;
    return result === undefined ? null : result;
  }

  host.create = function(width, height) {
    var result = raw.create.apply(host, arguments);
    // Opaque canvases start black, not empty.
    if (result) surface(result.handle, width, height, true).empty = !arguments[2];
    return result;
  };
  [host, NativeHost.images].forEach(function(owner) {
    var release = owner.release;
    owner.release = function(handle) {
      var item = surfaces.get(handle);
      if (item) { dropTexture(item); item.released = true; surfaces.delete(handle); }
      return release.apply(owner, arguments);
    };
  });
  var sheetPainters = ['paintPath', 'paintCircle', 'paintRect', 'drawText', 'drawOutlinedText'];
  ['fillRect', 'fillRadialGradient', 'clear', 'clearRect', 'drawImage', 'drawImageBatch', 'drawAffineImage', 'paintShadow',
    'compositePixels', 'writePixels', 'writePremultipliedPixels', 'adjustTone', 'rotateHue', 'blur', 'blurMv',
    'copyTransformedPixels', 'captureScene'].concat(sheetPainters).forEach(function(name) {
    if (typeof raw[name] !== 'function') return;
    var painter = sheetPainters.indexOf(name) >= 0, sampler = /^(drawImage|drawImageBatch|drawAffineImage|paintShadow|copyTransformedPixels)$/.test(name);
    host[name] = function(handle, source) {
      if (software) return raw[name].apply(host, arguments);
      var item = surfaces.get(handle), from = sampler && surfaces.get(source);
      if (from) toCpu(from);
      if (item && item.live) {
        slow(name);
        if (painter) {
          var result = paintOnSheet(item, name, arguments);
          if (result !== undefined) {
            if (verify && result !== false) raw[name].apply(host, arguments);
            return result === null ? undefined : result;
          }
        }
      }
      if (item) { toCpu(item); item.gpu = item.empty = false; }
      return raw[name].apply(host, arguments);
    };
  });
  ['pixel', 'readPixels', 'readPremultipliedPixels', 'encodePng', 'encodeWebP', 'encodeJpeg'].forEach(function(name) {
    if (typeof raw[name] !== 'function') return;
    host[name] = function(handle) {
      var item = surfaces.get(handle);
      if (item && !item.cpu) { slow(name); toCpu(item); }
      return raw[name].apply(host, arguments);
    };
  });

  console.log('[crosscode] GLES canvas on' + (verify ? ', verifying against software' : ''));
  return {
    verify: verify,
    flush: flush,
    present: function(canvas) {
      var item = surfaceOf(canvas._ensureNativeCanvas(), canvas.width, canvas.height);
      toGpu(item, true);
      flush();
      var view = NativeHost.render.presentation();
      gl.present(item.texture, view.viewportX, view.drawableHeight - view.viewportY - view.viewportHeight,
        view.viewportWidth, view.viewportHeight, view.filter === 'linear' || view.filter === 1 ? 1 : 0);
    },
    // Differences per channel between the GPU and the software result (CC_VERIFY=1).
    compare: function(canvas) {
      var item = surfaceOf(canvas._ensureNativeCanvas());
      flush();
      var ours = gl.read(item.texture), theirs = raw.readPremultipliedPixels(item.handle, 0, 0, item.width, item.height);
      var max = 0, sum = 0, over = [0, 0, 0, 0], worst = -1;
      for (var pixel = 0; pixel < ours.length; pixel += 4) {
        var difference = Math.max(Math.abs(ours[pixel] - theirs[pixel]), Math.abs(ours[pixel + 1] - theirs[pixel + 1]),
          Math.abs(ours[pixel + 2] - theirs[pixel + 2]));
        sum += difference;
        if (difference > max) { max = difference; worst = pixel / 4; }
        [0, 2, 8, 32].forEach(function(limit, index) { if (difference > limit) over[index]++; });
      }
      var total = ours.length / 4;
      return { pixels: total, max: max, worst: [worst % item.width, Math.floor(worst / item.width)], mean: +(sum / total).toFixed(4),
        over0: over[0], over2: over[1], over8: over[2], over32: over[3], gpu: ours, glError: gl.error() };
    },
    pngOf: function(pixels, width, height) {
      var copy = raw.create(width, height);
      try {
        raw.writePremultipliedPixels(copy.handle, 0, 0, width, height, pixels);
        return raw.encodePng(copy.handle);
      } finally { raw.release(copy.handle); }
    },
    takeStats: function(frames) {
      var result = { quads: +(stats.quads / frames).toFixed(1), draws: +(stats.draws / frames).toFixed(1),
        flushes: +(stats.flushes / frames).toFixed(2), uploads: stats.uploads, uploadMb: +(stats.uploadBytes / 1048576).toFixed(2),
        textureMb: +(stats.textureBytes / 1048576).toFixed(1), slow: stats.slow };
      stats.quads = stats.draws = stats.flushes = stats.uploads = stats.uploadBytes = 0; stats.slow = Object.create(null);
      return result;
    }
  };
})();
