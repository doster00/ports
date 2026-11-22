// Substitui cordova.js: o jogo so espera o evento "deviceready" e alguns plugins opcionais (anuncios, compartilhar).
(function () {
  var noop = function () {};
  var proxy = function () { return new Proxy(noop, { get: function (t, k) { return k === 'then' ? undefined : proxy(); }, apply: function () { return proxy(); } }); };
  window.cordova = { platformId: 'browser', plugins: {}, file: { applicationDirectory: '', dataDirectory: '' }, exec: noop, require: noop, define: noop };
  window.plugins = window.plugins || {};
  window.admob = proxy();     // cordova-plugin-admob-free
  window.Cocoon = window.Cocoon || proxy();
  window.device = { platform: 'Linux', cordova: 'stub' };
  window.navigator.app = window.navigator.app || { exitApp: noop, overrideBackbutton: noop };
  function fire() { var e = document.createEvent('Event'); e.initEvent('deviceready', true, true); document.dispatchEvent(e); }
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', function () { setTimeout(fire, 0); });
  else setTimeout(fire, 0);
})();
