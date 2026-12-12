// EvvVoice: Wib and Wob speak with OpenEVV, compiled to WebAssembly and served beside the page as evv/evv.js
// and evv/evv.wasm. The engine loads on the first enable(), which the page calls from the Voice button's click,
// so the AudioContext starts inside that click. Wib is the Sandy preset with breath, Wob is Grandpa, Scramble (who "cat") is Reed.
// If the engine does not load (a threaded build on a page that is not cross-origin isolated, a missing file),
// the browser's own speech voices speak instead.
// Interface: enable(), disable(), say(text, who) -> Promise that settles when the line has been spoken,
// mode() -> 'off' | 'loading' | 'evv' | 'speech', credit (HTML for the about panel).
(function () {
  var DIR = (window.EVV_DIR || 'evv/');
  var ctx = null, gain = null, vol = 1, last = null, engine = null, loading = null, mode = 'off', chain = Promise.resolve(), playing = null, gen = 0;
  var PRESET = { wib: ['-v', '3'], wob: ['-v', '8'], cat: ['-v', '1'] };   // 3 Sandy, 8 Grandpa, 1 Reed (Scramble)
  var BREATH = { wib: '`vy50 `vf30 ', wob: '' };

  var worker = null, waiting = {}, nextId = 1;
  function load() {
    if (loading) return loading;
    mode = 'loading';
    loading = new Promise(function (ok, no) {
      // The threaded engine needs SharedArrayBuffer, which a page has only when cross-origin isolated.
      if (!window.crossOriginIsolated) return no(new Error('page is not cross-origin isolated'));
      try { worker = new Worker(DIR + 'evvworker.js'); } catch (e) { return no(e); }
      var t = setTimeout(function () { no(new Error('engine took too long')); }, 30000);
      worker.onerror = function (e) { clearTimeout(t); no(new Error(e.message || 'worker failed')); };
      worker.onmessage = function (e) {
        var d = e.data;
        if ('ready' in d) { clearTimeout(t); return d.ready ? ok() : no(new Error(d.error)); }
        var w = waiting[d.id]; delete waiting[d.id]; if (w) w(d);
      };
    }).then(function () { mode = 'evv'; }, function (e) {
      mode = 'speech'; if (worker) worker.terminate(); worker = null;
      if (window.console) console.warn('EvvVoice: speech fallback:', e && e.message);
    });
    return loading;
  }

  // The engine reads ` as the start of an annotation and is happiest with plain Latin text.
  function clean(text) {
    return String(text).replace(/[`\\]/g, ' ').replace(/[^\x20-\x7e\u00a0-\u00ff]+/g, ' ').replace(/\s+/g, ' ').trim().slice(0, 240);
  }

  // Resolves to the WAV bytes, or null when the engine fails on this line.
  function wav(text, who) {
    var args = ['-A', '-r', '-s', '175', '-R', '22050', '-o', '/say.wav'].concat(PRESET[who] || PRESET.wib, [(BREATH[who] || '') + text]);
    return new Promise(function (ok) {
      var id = nextId++; waiting[id] = function (d) { ok(d.rc === 0 ? d.buf : null); };
      worker.postMessage({ id: id, args: args });
    });
  }

  function rms(buf) {
    var d = new DataView(buf), n = 0, sum = 0;
    for (var o = 44; o + 1 < buf.byteLength; o += 2) { var x = d.getInt16(o, true); sum += x * x; n++; }
    return n ? Math.round(Math.sqrt(sum / n)) : 0;
  }

  function play(buf, my) {
    return ctx.decodeAudioData(buf).then(function (audio) {
      if (my !== gen) return;
      return new Promise(function (ok) {
        var src = ctx.createBufferSource(); src.buffer = audio; src.connect(gain);
        src.onended = function () { if (playing === src) playing = null; ok(); };
        playing = src; src.start();
      });
    });
  }

  function speech(text, who) {
    var synth = window.speechSynthesis; if (!synth) return Promise.resolve();
    var u = new SpeechSynthesisUtterance(text.toLowerCase()), vs = synth.getVoices().filter(function (v) { return /^en/i.test(v.lang); });
    var want = who === 'wob' ? /grandpa/i : who === 'cat' ? /reed/i : /sandy/i, v = vs.filter(function (x) { return want.test(x.name); })[0];
    if (v) u.voice = v; else { u.pitch = who === 'wob' ? 0.55 : who === 'cat' ? 1 : 1.5; u.rate = who === 'wob' ? 0.8 : 0.95; if (vs[0]) u.voice = vs[0]; }
    return new Promise(function (ok) { u.onend = u.onerror = ok; setTimeout(ok, 15000); synth.speak(u); });
  }

  var EvvVoice = {
    enable: function () {
      var AC = window.AudioContext || window.webkitAudioContext;
      if (!ctx && AC) { ctx = new AC(); gain = ctx.createGain(); gain.gain.value = vol; gain.connect(ctx.destination); }
      if (ctx && ctx.state === 'suspended') ctx.resume();
      if (!ctx) { mode = 'speech'; return Promise.resolve(); }
      return load();
    },
    disable: function () {
      gen++;
      if (playing) { try { playing.stop(); } catch (e) {} playing = null; }
      if (window.speechSynthesis) speechSynthesis.cancel();
      chain = Promise.resolve();
    },
    say: function (text, who) {
      text = clean(text); if (!text) return Promise.resolve();
      who = who === 'wob' ? 'wob' : 'wib';
      var my = gen;
      var run = function () {
        if (my !== gen) return;
        return (loading || EvvVoice.enable()).then(function () {
          if (my !== gen) return;
          if (mode !== 'evv') return speech(text, who);
          return wav(text, who).then(function (buf) {
            if (my !== gen) return;
            if (buf) last = { text: text, who: who, bytes: buf.byteLength, rms: rms(buf) };
            return buf ? play(buf, my) : speech(text, who);
          });
        });
      };
      var p = chain.then(run, run);
      chain = p.catch(function () {});
      return p;
    },
    mode: function () { return mode; },
    // volume(0) plays silently (tests); last() describes the newest WAV: its text, voice, size and RMS.
    volume: function (v) { vol = v; if (gain) gain.gain.value = v; },
    last: function () { return last; },
    credit:
      '<p>Voices: OpenEVV, a C rebuild of the IBM Embedded ViaVoice (Eloquence) speech engine by Stanislaw Przedzinkowski and contributors, ' +
      'MIT licence, compiled to WebAssembly with its British English data. Wib speaks with the Sandy preset, Wob with Grandpa, Scramble with Reed.</p>' +
      '<p>From OpenEVV\'s NOTICE: the British English language data (<code>lang/engb</code>) is transcribed out of IBM\'s Embedded ViaVoice objects. ' +
      '"That data is IBM\'s work, not ours. The MIT licence does not cover it and we are in no position to license it to anyone." ' +
      'The SDK it was read out of says: Licensed Materials - Property of IBM. (C) Copyright IBM Corp. 1999, 2004 All Rights Reserved. ' +
      'Parts of the English rules are ETI Eloquence 6.1\'s, read out of the language modules Apple ships, and are no more OpenEVV\'s to license than IBM\'s are. ' +
      'IBM, ViaVoice and Embedded ViaVoice are trademarks of International Business Machines Corporation; Eloquence is a trademark of its respective owner. ' +
      'Wib&amp;Wob and OpenEVV are not affiliated with or endorsed by IBM, Cerence, Nuance, Microsoft or Apple.</p>'
  };

  window.EvvVoice = EvvVoice;
  if (!window.CabinetVoice) window.CabinetVoice = EvvVoice;
  function fill() { var el = document.getElementById('voice-credit'); if (el && !el.innerHTML) el.innerHTML = EvvVoice.credit; }
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', fill); else fill();
})();
