// Frame measurements, enabled by CC_MEASURE=<seconds per report>.
// CC_MEASURE_CALLS=1 also times every Canvas call. That adds overhead, so run it apart:
// total JS time must come from a run without it.
'use strict';

(function() {
  var env = NativeHost.runtime.env;
  var period = Number(env('CC_MEASURE')) || 0;
  var timeCalls = env('CC_MEASURE_CALLS') === '1';
  var now = function() { return NativeHost.runtime.now(); };
  var frames = [], presents = [], started = 0, lastReport = 0, frameStart = 0, lastFrame = 0;
  var calls = Object.create(null), modes = Object.create(null), canvasMs = 0, depth = 0;

  function percentile(sorted, ratio) {
    return sorted.length ? sorted[Math.min(sorted.length - 1, Math.floor(sorted.length * ratio))] : 0;
  }
  function wrap(name) {
    var original = CanvasContext2D.prototype[name];
    if (typeof original !== 'function') return;
    CanvasContext2D.prototype[name] = function() {
      // Nested calls belong to the outer one.
      if (depth) return original.apply(this, arguments);
      var entry = calls[name] || (calls[name] = { count: 0, ms: 0 });
      entry.count++;
      if (name === 'drawImage' || name === 'fillRect') {
        var t = this._transform, style = this.fillStyle;
        var key = name + '|' + this.globalCompositeOperation +
          (t[1] || t[2] ? '|rot' : t[0] < 0 || t[3] < 0 ? '|flip' : t[0] !== 1 || t[3] !== 1 ? '|scale' : '') +
          (this._clipPaths.length ? '|clip' : '') + (this.globalAlpha < 1 ? '|alpha' : '') +
          (name === 'fillRect' && typeof style === 'object' ? '|pattern' : '') +
          (this.canvas === globalThis.crosscodeCanvas ? '' : '|offscreen');
        var mode = modes[key] || (modes[key] = { count: 0, ms: 0 });
        mode.count++;
      }
      depth++;
      var begin = now();
      try { return original.apply(this, arguments); }
      finally {
        var elapsed = now() - begin;
        depth--; entry.ms += elapsed; canvasMs += elapsed;
        if (mode) mode.ms += elapsed;
      }
    };
  }
  if (period && timeCalls) ['drawImage', 'fillRect', 'clearRect', 'strokeRect', 'fill', 'stroke', 'fillText',
    'measureText', 'getImageData', 'putImageData', 'createPattern', 'save', 'restore', 'setTransform',
    'translate', 'scale', 'rotate', 'clip'].forEach(wrap);

  function perFrame(table, count) {
    return Object.keys(table).map(function(key) {
      return { key: key, perFrame: +(table[key].count / count).toFixed(1), msPerFrame: +(table[key].ms / count).toFixed(3) };
    }).sort(function(a, b) { return b.msPerFrame - a.msPerFrame; });
  }
  function state() {
    var game = window.ig && ig.game, model = window.sc && sc.model;
    return { map: game && game.mapName || null,
      title: !!(model && model.isTitle && model.isTitle()), running: !!(model && model.isRunning && model.isRunning()),
      loading: !!(window.ig && ig.loading), crashed: !!(window.ig && ig.system && ig.system.crashed) };
  }
  function report(time) {
    var sorted = frames.slice().sort(function(a, b) { return a - b; });
    var drawn = presents.slice().sort(function(a, b) { return a - b; });
    var sum = frames.reduce(function(a, b) { return a + b; }, 0);
    // Kernel 4.4 (R36S) has VmRSS but no RssAnon.
    var status = __pmjsBuiltinRequire('node:fs').readFileSync('/proc/self/status', 'utf8');
    var kib = function(name) { var match = new RegExp(name + ':\\s+(\\d+)').exec(status); return match ? Number(match[1]) : NaN; };
    var memory = [0, kib('VmRSS'), kib('RssAnon')];
    var heap = __pmjsBuiltinRequire('node:v8').getHeapStatistics();
    var count = frames.length || 1;
    var line = { t: +((time - started) / 1000).toFixed(1), state: state(), frames: frames.length,
      fps: +(frames.length * 1000 / (time - lastReport)).toFixed(1),
      jsMs: { avg: +(sum / count).toFixed(2), p50: +percentile(sorted, 0.5).toFixed(2),
        p95: +percentile(sorted, 0.95).toFixed(2), max: +(sorted[sorted.length - 1] || 0).toFixed(2) },
      presentMs: { p50: +percentile(drawn, 0.5).toFixed(2), p95: +percentile(drawn, 0.95).toFixed(2) },
      rssMb: Math.round(memory[1] / 1024), anonMb: Math.round(memory[2] / 1024),
      heapMb: Math.round(heap.used_heap_size / 1048576), heapTotalMb: Math.round(heap.total_heap_size / 1048576),
      nativeCanvas: NativeHost.canvas.memory ? NativeHost.canvas.memory() : null,
      igDraws: window.ig && ig.Image ? ig.Image.drawCount : null, voices: crosscodeLiveVoices() };
    if (globalThis.crosscodeFight) line.fight = crosscodeFight.state();
    if (crosscodeGl) line.gl = crosscodeGl.takeStats(count);
    if (timeCalls) {
      line.canvasMsPerFrame = +(canvasMs / count).toFixed(2);
      line.calls = perFrame(calls, count); line.modes = perFrame(modes, count).slice(0, 14);
      calls = Object.create(null); modes = Object.create(null); canvasMs = 0;
    }
    console.log('[cc-measure] ' + JSON.stringify(line));
    frames = []; presents = []; lastReport = time;
  }

  // Isolation modes, switched on only after loading: CC_NULL=native drops the pixel work,
  // CC_NULL=context also drops pmjs's JS layer, leaving only the game's own code.
  var dropped = false;
  globalThis.crosscodeDropDrawing = function() {
    var mode = env('CC_NULL'), nothing = function() {};
    if (dropped || !mode) return;
    dropped = true;
    console.log('[crosscode] drawing dropped: ' + mode);
    if (mode === 'native') ['drawImage', 'drawAffineImage', 'fillRect', 'clear', 'clearRect', 'paintRect',
      'paintPath', 'paintCircle', 'compositePixels', 'drawText'].forEach(function(name) { NativeHost.canvas[name] = nothing; });
    else ['drawImage', 'fillRect', 'clearRect', 'strokeRect', 'fill', 'stroke', 'fillText']
      .forEach(function(name) { CanvasContext2D.prototype[name] = nothing; });
  };

  // frameBegin/frameEnd wrap only the game's rAF work; present is upload + GL draw + swap.
  globalThis.crosscodeMeasure = {
    frameBegin: function() { frameStart = now(); if (!started) started = lastReport = frameStart; },
    frameEnd: function() { lastFrame = now(); frames.push(lastFrame - frameStart); },
    presented: function() {
      var time = now();
      if (lastFrame) presents.push(time - lastFrame);
      if (period && time - lastReport >= period * 1000) report(time);
    }
  };
})();
