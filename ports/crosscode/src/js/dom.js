// The small part of jQuery/DOM that CrossCode uses in normal play.
// The game's jQuery needs a full browser DOM; only $.ajax and size/css helpers are reached.
'use strict';

(function() {
  function Query(nodes) {
    this.length = nodes.length;
    for (var index = 0; index < nodes.length; index++) this[index] = nodes[index];
  }
  Query.prototype = {
    each: function(callback) {
      for (var index = 0; index < this.length; index++) callback.call(this[index], index, this[index]);
      return this;
    },
    _size: function(name, windowName, value) {
      if (value === undefined) {
        var node = this[0];
        if (!node) return 0;
        return node === window ? window[windowName] : parseFloat(node.style && node.style[name]) || node[name] || 0;
      }
      return this.each(function() { this.style[name] = typeof value === 'number' ? value + 'px' : value; });
    },
    width: function(value) { return this._size('width', 'innerWidth', value); },
    height: function(value) { return this._size('height', 'innerHeight', value); },
    css: function(name, value) {
      var values = name;
      if (typeof name === 'string') { values = {}; values[name] = value; }
      return this.each(function() { Object.assign(this.style, values); });
    },
    bind: function(types, callback) {
      return this.each(function() {
        var node = this;
        String(types).split(/\s+/).forEach(function(type) { node.addEventListener(type, callback); });
      });
    },
    append: function(child) {
      return this.each(function() { this.appendChild(child instanceof Query ? child[0] : child); });
    },
    addClass: function(name) { return this.each(function() { this.className = (this.className + ' ' + name).trim(); }); },
    removeClass: function(name) {
      return this.each(function() {
        this.className = this.className.split(/\s+/).filter(function(item) { return item !== name; }).join(' ');
      });
    },
    animate: function(values, duration, easing, done) {
      this.css(values);
      if (typeof done === 'function') setTimeout(done, duration);
      return this;
    },
    hide: function() { return this.css('display', 'none'); },
    show: function() { return this.css('display', 'block'); },
    fadeIn: function() { return this.show(); }
  };
  Query.prototype.on = Query.prototype.bind;

  function $(target) {
    if (target instanceof Query) return target;
    if (typeof target === 'string') return new Query(Array.from(document.querySelectorAll(target)));
    return new Query(target ? [target] : []);
  }

  $.ajax = function(options) {
    var context = options.context || options;
    var method = options.type || 'GET';
    function fail(request, status, reason) {
      console.warn('[crosscode] ajax ' + method + ' ' + options.url + ': ' + status + ' ' + (reason || ''));
      if (options.error) options.error.call(context, request, status, reason);
    }
    if (method === 'HEAD') {
      var found = NativeHost.fs.exists(String(options.url).replace(/\?.*$/, ''));
      setTimeout(function() {
        if (found) { if (options.success) options.success.call(context); } else fail(null, 'error', 'Not Found');
      }, 0);
      return;
    }
    // Remote endpoints (news, language editor, crowdfunding) do not exist here.
    if (method !== 'GET' || /^https?:/i.test(options.url)) {
      setTimeout(function() { fail(null, 'error', 'offline'); }, 0);
      return;
    }
    var request = new XMLHttpRequest();
    request.open('GET', options.url, true);
    request.onload = function() {
      var data = request.responseText;
      if (options.dataType === 'json') {
        try { data = JSON.parse(data); } catch (error) { fail(request, 'parsererror', error); return; }
      }
      if (options.success) options.success.call(context, data, 'success', request);
    };
    request.onerror = function() { fail(request, 'error', 'Not Found'); };
    request.send();
  };
  globalThis.$ = globalThis.jQuery = $;

  globalThis.DOMParser = function DOMParser() {};
  globalThis.DOMParser.prototype.parseFromString = function(text) {
    var body = document.createElement('body');
    body.innerHTML = text;
    return { body: body };
  };
  function defineDom(prototype) {
    Object.defineProperty(prototype, 'firstChild', {
      configurable: true, get: function() { return this.children[0] || null; }
    });
    prototype.insertBefore = function(child, before) {
      this.appendChild(child);
      var index = before ? this.children.indexOf(before) : -1;
      if (index >= 0) { this.children.pop(); this.children.splice(index, 0, child); }
      return child;
    };
  }
  defineDom(GenericElement.prototype);

  // NW.js resolves fs paths from the package root, URLs from assets/. Here /game is assets/.
  ['readdir', 'readdirSync', 'lstat', 'lstatSync', 'statSync', 'existsSync', 'exists'].forEach(function(name) {
    var original = fsModule[name];
    if (typeof original !== 'function') return;
    fsModule[name] = function(path) {
      var args = Array.prototype.slice.call(arguments);
      if (typeof path === 'string') args[0] = path.replace(/^(\.\/)?assets\//, '');
      return original.apply(fsModule, args);
    };
  });
})();
