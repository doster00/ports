// Minimal WebAudio for CrossCode on top of pmjs native voices (NativeHost.media).
// Encoded bytes stay compressed; each BufferSource becomes one native voice.
// Not implemented: compressor, panner position (accepted but without effect).
'use strict';

(function() {
  var media = NativeHost.media;
  var clock = PMJS.rpgmaker.audio.clock;
  var live = new Set();
  // Voices die with their source even when the game forgets to stop it.
  var finalizer = new FinalizationRegistry(function(box) { releaseBox(box); });

  function releaseBox(box) {
    if (!box.handle) return;
    var handle = box.handle;
    box.handle = 0;
    try { media.releaseAudio(handle); } catch (_) {}
  }

  function Param(value, changed) { this._value = value; this._changed = changed; }
  Object.defineProperty(Param.prototype, 'value', {
    get: function() { return this._value; },
    set: function(value) {
      value = Number(value);
      if (!Number.isFinite(value) || value === this._value) return;
      this._value = value;
      if (this._changed) this._changed();
    }
  });
  Param.prototype.setValueAtTime = function(value) { this.value = value; return this; };
  Param.prototype.linearRampToValueAtTime = function(value) { this.value = value; return this; };
  Param.prototype.cancelScheduledValues = function() { return this; };

  function AudioNode(context) { this.context = context; this._outputs = []; }
  AudioNode.prototype.connect = function(target) {
    if (this._outputs.indexOf(target) < 0) this._outputs.push(target);
    refreshGains();
    return target;
  };
  AudioNode.prototype.disconnect = function(target) {
    if (target === undefined) this._outputs.length = 0;
    else {
      var index = this._outputs.indexOf(target);
      if (index >= 0) this._outputs.splice(index, 1);
    }
    refreshGains();
  };
  // The game graph is a tree into the destination: the gain is the product of the path.
  function pathGain(node, destination) {
    if (node === destination) return 1;
    var own = node.gain ? node.gain._value : 1, total = 0;
    for (var index = 0; index < node._outputs.length; index++)
      total += pathGain(node._outputs[index], destination);
    return own * total;
  }
  function refreshGains() { live.forEach(function(source) { source._applyGain(); }); }

  function BufferSource(context) {
    AudioNode.call(this, context);
    this.buffer = null;
    this.loop = false;
    this.loopStart = this.loopEnd = 0;
    this.onended = null;
    this.playbackState = 0;
    this.playbackRate = new Param(1, this._applyGain.bind(this));
    this._box = { handle: 0 };
    this._timer = null;
    finalizer.register(this, this._box);
  }
  BufferSource.prototype = Object.create(AudioNode.prototype);
  BufferSource.prototype._applyGain = function() {
    if (!this._box.handle) return;
    var gain = Math.max(0, Math.min(1, pathGain(this, this.context.destination)));
    media.setAudioParameters(this._box.handle, gain, this.playbackRate._value, 0);
  };
  BufferSource.prototype.start = function(when, offset) {
    if (this.playbackState || !this.buffer) return;
    this.playbackState = 1;
    var source = this, delay = (Number(when) || 0) - clock.currentTime;
    offset = Math.max(0, Number(offset) || 0);
    function begin() {
      source._timer = null;
      if (source.playbackState !== 1) return;
      try {
        source._box.handle = media.loadAudioBytes(source.buffer._bytes,
          { intent: 'unknown' }).handle;
      } catch (error) { console.error('[crosscode-audio] ' + error.message); return; }
      source.playbackState = 2;
      live.add(source);
      source._applyGain();
      media.playAudio(source._box.handle, !!source.loop, offset);
    }
    if (delay > 0.01) this._timer = setTimeout(begin, delay * 1000);
    else begin();
  };
  BufferSource.prototype._finish = function() {
    if (this._timer !== null) { clearTimeout(this._timer); this._timer = null; }
    this.playbackState = 3;
    live.delete(this);
    releaseBox(this._box);
  };
  BufferSource.prototype.stop = function(when) {
    if (this.playbackState === 0 || this.playbackState === 3) return;
    var delay = (Number(when) || 0) - clock.currentTime;
    if (delay > 0.01) setTimeout(this._finish.bind(this), delay * 1000);
    else this._finish();
  };

  function AudioContext() {
    this.sampleRate = 44100;
    this.destination = new AudioNode(this);
    this.listener = { setPosition: function() {}, setOrientation: function() {} };
  }
  Object.defineProperty(AudioContext.prototype, 'currentTime', {
    get: function() { return clock.currentTime; }
  });
  Object.defineProperty(AudioContext.prototype, 'state', { get: function() { return clock.state; } });
  AudioContext.prototype.resume = function() { return clock.resume(); };
  AudioContext.prototype.suspend = function() { return clock.suspend(); };
  AudioContext.prototype.createGain = function() {
    var node = new AudioNode(this);
    node.gain = new Param(1, refreshGains);
    return node;
  };
  AudioContext.prototype.createPanner = function() {
    var node = new AudioNode(this);
    node.setPosition = node.setOrientation = node.setVelocity = function() {};
    return node;
  };
  AudioContext.prototype.createDynamicsCompressor = function() {
    var node = new AudioNode(this);
    ['threshold', 'knee', 'ratio', 'attack', 'release'].forEach(function(name) {
      node[name] = new Param(0);
    });
    return node;
  };
  AudioContext.prototype.createBufferSource = function() { return new BufferSource(this); };
  AudioContext.prototype.decodeAudioData = function(bytes, success, failure) {
    var buffer = null, problem = null;
    try {
      var probe = media.loadAudioBytes(bytes, { intent: 'unknown' });
      buffer = { _bytes: bytes, duration: probe.duration, sampleRate: 44100,
        numberOfChannels: 2, length: Math.round(probe.duration * 44100) };
      media.releaseAudio(probe.handle);
    } catch (error) { problem = error; }
    PMJS.tasks.enqueue(function() {
      if (buffer) { if (success) success(buffer); }
      else { console.error('[crosscode-audio] decode: ' + problem.message); if (failure) failure(problem); }
    }, { errorMode: 'event' });
  };
  globalThis.AudioContext = AudioContext;
  // Silent test runs: mixing still happens, the console volume is left alone.
  if (NativeHost.runtime.env('CC_MUTE') === '1') PMJS.rpgmaker.audio.setMasterVolume(0);

  // CrossCode only asks "new Audio" which formats play; sound itself uses WebAudio.
  globalThis.Audio = function Audio() {
    var element = document.createElement('audio');
    element.load = element.play = element.pause = function() {};
    return element;
  };

  globalThis.crosscodeUpdateAudio = function() {
    live.forEach(function(source) {
      if (!media.audioIsPlaying(source._box.handle)) {
        source._finish();
        if (typeof source.onended === 'function') source.onended();
      }
    });
  };
  globalThis.crosscodeLiveVoices = function() { return live.size; };
})();
