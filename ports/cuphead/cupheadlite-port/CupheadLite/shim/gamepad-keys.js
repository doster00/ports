// Gamepad -> teclado. O Construct 2 do Cuphead Lite le teclado; este mapa vira KeyboardEvents.
// Ajuste CHL_MAP depois de ver no launch.log qual tecla cada acao usa (log "[chl/pad]").
(function () {
  var MAP = window.CHL_MAP || {
    0: 'z', 1: 'x', 2: 'c', 3: 'v',        // A B X Y
    4: 'a', 5: 's',                          // LB RB
    6: 'q', 7: 'w',                          // LT RT (botoes analogicos tratados como botao)
    8: 'Escape', 9: 'Enter',                 // SELECT START
    12: 'ArrowUp', 13: 'ArrowDown', 14: 'ArrowLeft', 15: 'ArrowRight'
  };
  var CODE = { ArrowUp: 38, ArrowDown: 40, ArrowLeft: 37, ArrowRight: 39, Escape: 27, Enter: 13 };
  var down = {};
  function key(type, k) {
    var code = CODE[k] || k.toUpperCase().charCodeAt(0);
    var e = new KeyboardEvent(type, { key: k, code: k.length === 1 ? 'Key' + k.toUpperCase() : k, bubbles: true, cancelable: true });
    Object.defineProperty(e, 'keyCode', { get: function () { return code; } });
    Object.defineProperty(e, 'which', { get: function () { return code; } });
    (document.activeElement || document).dispatchEvent(e); document.dispatchEvent(e); window.dispatchEvent(e);
  }
  function set(k, on) {
    if (!!down[k] === on) return;
    down[k] = on; key(on ? 'keydown' : 'keyup', k);
    if (window.CHL_PADLOG) console.log('[chl/pad] ' + k + (on ? ' down' : ' up'));
  }
  function poll() {
    var pads = (navigator.getGamepads && navigator.getGamepads()) || [];
    for (var i = 0; i < pads.length; i++) {
      var p = pads[i]; if (!p) continue;
      if (p.buttons[8] && p.buttons[9] && p.buttons[8].pressed && p.buttons[9].pressed) console.log('CHL_EXIT');
      for (var b in MAP) if (p.buttons[b]) set(MAP[b], p.buttons[b].pressed);
      var x = p.axes[0] || 0, y = p.axes[1] || 0;
      set('ArrowLeft', x < -0.5 || !!(p.buttons[14] && p.buttons[14].pressed));
      set('ArrowRight', x > 0.5 || !!(p.buttons[15] && p.buttons[15].pressed));
      set('ArrowUp', y < -0.5 || !!(p.buttons[12] && p.buttons[12].pressed));
      set('ArrowDown', y > 0.5 || !!(p.buttons[13] && p.buttons[13].pressed));
      break;
    }
    requestAnimationFrame(poll);
  }
  window.addEventListener('load', function () { requestAnimationFrame(poll); });
})();
