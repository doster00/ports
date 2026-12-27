// CrossCode boot: replaces assets/node-webkit.html. The game files are never modified.
'use strict';

(function() {
  var env = NativeHost.runtime.env;

  // Same globals as node-webkit.html. Scale 1 draws at 568x320; the GPU enlarges it.
  window.IG_GAME_SCALE = Number(env('CC_SCALE')) || 1;
  window.IG_GAME_CACHE = '';
  window.IG_ROOT = '';
  // CC_ASPECT=4:3 narrows the viewport to 427x320 so the 640x480 screen fills
  // without distortion (less horizontal view). Anything else keeps 568x320.
  window.IG_WIDTH = env('CC_ASPECT') === '4:3' ? 427 : 568;
  window.IG_HEIGHT = 320;
  window.IG_HIDE_DEBUG = false;
  window.IG_SCREEN_MODE_OVERRIDE = 2;
  window.IG_WEB_AUDIO_BGM = false;
  window.IG_FORCE_HTML5_AUDIO = false;
  window.LOAD_LEVEL_ON_GAME_START = null;
  window.IG_GAME_DEBUG = false;
  window.IG_GAME_BETA = false;

  // Impact sniffs the browser; NW.js 0.35 is Chromium 70.
  navigator.userAgent = navigator.appVersion =
    'Mozilla/5.0 (X11; Linux) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/70.0.3538.77 Safari/537.36';
  navigator.vendor = 'Google Inc.';
  // The game reads this browser global without declaring it.
  if (!('name' in window)) window.name = '';

  // Automated runs end by themselves: CC_EXIT_TITLE=<seconds after the title appears>, or at the first game error.
  var exitAfterTitle = Number(env('CC_EXIT_TITLE')) || 0, titleSince = 0;
  window.GAME_ERROR_CALLBACK = function(error, info) {
    if (exitAfterTitle) setTimeout(function() { NativeHost.runtime.quit(); }, 500);
    console.error('[crosscode] game error: ' + (error && error.stack || error) + ' ' + JSON.stringify(info));
  };

  var game = document.createElement('div');
  game.id = 'game';
  var canvas = globalThis.crosscodeCanvas = document.createElement('canvas');
  canvas.id = 'canvas';
  game.appendChild(canvas);
  document.body.appendChild(game);

  ['impact/page/js/aes.js', 'impact/page/js/seedrandom.js', 'impact/webworker/image-tasks.js',
    'js/game.compiled.js'].forEach(function(file) { NativeHost.runtime.loadScript(file); });

  // SELECT+START, in any order, ends the game normally. The guide button is hidden from pmjs: its own
  // settings menu would open under our picture and hold the input.
  var snapshot = NativeHost.input.snapshot, quitting = false;
  NativeHost.input.snapshot = function() {
    var state = snapshot.apply(NativeHost.input, arguments);
    (state && state.gamepads || []).forEach(function(pad) {
      if (!pad || !pad.buttonsDown) return;
      if (!quitting && pad.buttonsDown.includes(8) && pad.buttonsDown.includes(9)) {
        quitting = true;
        console.log('[crosscode] SELECT+START: leaving');
        NativeHost.runtime.quit();
      }
      pad.buttonsDown = pad.buttonsDown.filter(function(button) { return button !== 16; });
    });
    return state;
  };

  var measure = globalThis.crosscodeMeasure;
  globalThis.__pmjsTick = function(now) {
    crosscodeUpdateAudio();
    if (fight) fight.update();
    measure.frameBegin();
    return pmjsDrainScheduler(now).then(function() { measure.frameEnd(); });
  };
  globalThis.__pmjsRender = function() {
    // Every frame's quads are flushed here, so frameEnd/present times split JS from GL work.
    if (crosscodeGl) { crosscodeGl.flush(); return; }
    // pmjs presents the overlay layer inside the fitted viewport; the game canvas is that layer.
    NativeHost.render.setPresentationLayers(0, 0, 0, canvas._ensureNativeCanvas().handle, 1);
  };
  // Repeatable fight for measurements (CC_COMBAT=<enemies>): keeps that many enemies of the map's own kind on
  // the player, who alternates 3 s of melee and 3 s of throwing and is healed so the scene does not end.
  var fight = null;
  function startCombat(wanted) {
    var control = sc.control, began = performance.now(), info = { type: env('CC_ENEMY') || 'hedgehog', targetOnSpawn: true };
    var enemies = [], pulses = 0, previous = 0, defeated = 0;
    function player() { return ig.game.playerEntity; }
    function toEnemy(out) {
      var from = player().coll.pos, best = Infinity;
      enemies.forEach(function(enemy) {
        var x = enemy.coll.pos.x - from.x, y = enemy.coll.pos.y - from.y, distance = x * x + y * y;
        if (distance < best) { best = distance; out.x = x; out.y = y; }
      });
      return Math.sqrt(best);
    }
    function throwing() { return (performance.now() - began) % 6000 >= 3000; }
    control.attacking = control.fullScreenAttacking = function() { return !throwing() && pulses === 1; };
    control.aimStart = control.aiming = throwing;
    control.thrown = function() { return throwing() && pulses === 1; };
    control.moveDir = function(out) {
      var distance = toEnemy(out);
      if (distance < 28 || distance === Infinity || throwing()) { out.x = out.y = 0; return 0; }
      Vec2.normalize(out); return 1;
    };
    fight = { update: function() {
      var now = performance.now(), hero = player();
      if (!hero) return;
      pulses = now - previous >= 250 ? 1 : 0;
      if (pulses) previous = now;
      enemies = enemies.filter(function(enemy) { var alive = !enemy._killed && enemy.params && !enemy.params.isDefeated(); if (!alive) defeated++; return alive; });
      hero.params.currentHp = hero.params.getStat('hp');
      while (enemies.length < wanted) {
        var angle = (defeated + enemies.length) * 2.4, at = hero.coll.pos;
        var enemy = ig.game.spawnEntity(ig.ENTITY.Enemy, at.x + Math.cos(angle) * 70, at.y + Math.sin(angle) * 50, at.z, { enemyInfo: info }, true);
        enemy.setTarget(hero, true);
        enemies.push(enemy);
      }
    }, state: function() { return { enemies: enemies.length, defeated: defeated, combat: sc.model.isCombatMode(),
      entities: ig.game.entities.length }; } };
    globalThis.crosscodeFight = fight;
    console.log('[crosscode] combat started: ' + wanted + ' x ' + info.type);
  }

  // Test phases: title, then (CC_MAP) a map entered as a new game. Exit and screenshots
  // count from the start of the last phase.
  var map = env('CC_MAP') || '', mapRequested = false;
  function followPhase() {
    var time = performance.now(), model = window.sc && sc.model;
    if (titleSince) {
      if (time - titleSince >= exitAfterTitle * 1000) { titleSince = Infinity; NativeHost.runtime.quit(); }
      return;
    }
    if (!model || !model.isTitle || ig.loading) return;
    if (map && !mapRequested && model.isTitle()) {
      mapRequested = true;
      console.log('[crosscode] title reached ms=' + Math.round(time - began) + ', entering ' + map);
      window.LOAD_LEVEL_ON_GAME_START = map;
      // The game's own option: a tutorial prompt pauses the world and would falsify the numbers.
      sc.options.set('skip-tutorials', true);
      ig.game.start();
      return;
    }
    if (map ? !(ig.game.mapName === map && ig.game.playerEntity && !ig.game.isTeleporting()) : !model.isTitle()) return;
    titleSince = time;
    console.log('[crosscode] phase ' + (map || 'title') + ' reached ms=' + Math.round(time - began));
    crosscodeDropDrawing();
    if (Number(env('CC_COMBAT'))) startCombat(Number(env('CC_COMBAT')));
    shots = String(env('CC_SHOTS') || '').split(',').filter(Boolean).map(function(item) {
      return Number(item) + (time - began) / 1000;
    });
  }
  function saveShot(name, png) {
    if (NativeHost.storage.writeBytes) NativeHost.storage.writeBytes(name, png);
    else __pmjsBuiltinRequire('node:fs').writeFileSync(env('CC_SHOT_DIR') + '/' + name, png);
  }
  var afterPresent = globalThis.__pmjsAfterPresent;
  var shots = String(env('CC_SHOTS') || '').split(',').filter(Boolean).map(Number), began = performance.now();
  globalThis.__pmjsAfterPresent = function() {
    afterPresent();
    // pmjs has drawn its empty frame; the swap comes after this hook.
    if (crosscodeGl) crosscodeGl.present(canvas);
    measure.presented();
    if (exitAfterTitle) followPhase();
    if (shots.length && performance.now() - began >= shots[0] * 1000) {
      var name = 'shot-' + shots.shift().toFixed(1) + 's';
      if (crosscodeGl && crosscodeGl.verify) {
        var result = crosscodeGl.compare(canvas), gpu = result.gpu;
        delete result.gpu;
        console.log('[cc-verify] ' + name + ' ' + JSON.stringify(result));
        saveShot(name + '-gpu.png', crosscodeGl.pngOf(gpu, canvas.width, canvas.height));
      }
      // What the player sees: the window itself, read before the swap.
      var view = NativeHost.canvas.captureDrawable();
      saveShot(name + '-window.png', NativeHost.canvas.encodePng(view.handle));
      NativeHost.canvas.release(view.handle);
      saveShot(name + '.png', NativeHost.canvas.encodePng(canvas._ensureNativeCanvas().handle));
    }
  };

  // Automated runs: CC_KEYS="20:13,25:13" presses keyCode 13 at 20 s and 25 s.
  String(env('CC_KEYS') || '').split(',').filter(Boolean).forEach(function(item) {
    var parts = item.split(':').map(Number);
    function send(type) {
      var event = { type: type, keyCode: parts[1], which: parts[1], target: document.body, preventDefault: function() {}, stopPropagation: function() {} };
      globalThis.dispatchEvent(event);
    }
    setTimeout(function() { send('keydown'); setTimeout(function() { send('keyup'); }, 120); }, parts[0] * 1000);
  });

  if (typeof window.startCrossCode !== 'function') throw new Error('startCrossCode was not defined');
  window.startCrossCode();
})();
