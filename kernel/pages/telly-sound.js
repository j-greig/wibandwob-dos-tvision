// The sound of the house (docs/removals.md): every room has a part, and you hear the rooms that Wib and Wob are next to.
// Bring them another room and the tune is another tune. TellySound(state, close) -> {on, playing, heard}.
window.TellySound = function (state, close, given) {
  var ac = given || new (window.AudioContext || window.webkitAudioContext)(), out = ac.createGain(), comp = ac.createDynamicsCompressor(), playing = false;
  comp.threshold.value = -18; comp.ratio.value = 3;
  out.gain.value = 0; out.connect(comp); comp.connect(ac.destination);
  // A room of its own: two long echoes that lose their top.
  var wet = ac.createGain(); wet.gain.value = .28;
  [.31, .47].forEach(function (s) { var d = ac.createDelay(1), f = ac.createBiquadFilter(), g = ac.createGain(); d.delayTime.value = s; f.type = 'lowpass'; f.frequency.value = 1500; g.gain.value = .42; wet.connect(d); d.connect(f); f.connect(g); g.connect(d); f.connect(out); });
  var noiseBuf = ac.createBuffer(1, ac.sampleRate * 2, ac.sampleRate), nd = noiseBuf.getChannelData(0), seed = 7;
  for (var i = 0; i < nd.length; i++) { seed = (seed * 16807) % 2147483647; nd[i] = seed / 1073741823.5 - 1; }
  function rnd() { seed = (seed * 16807) % 2147483647; return seed / 2147483647; }

  function bus() { var g = ac.createGain(); g.gain.value = 0; g.connect(out); var w = ac.createGain(); w.gain.value = .6; g.connect(w); w.connect(wet); return g; }
  var buses = {};
  function of(room) { return buses[room] || (buses[room] = bus()); }
  function tone(to, t, f, len, vol, type, attack, slide) {
    var o = ac.createOscillator(), g = ac.createGain();
    o.type = type || 'sine'; o.frequency.setValueAtTime(f, t); if (slide) o.frequency.exponentialRampToValueAtTime(slide, t + len);
    g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(vol, t + (attack || .008)); g.gain.exponentialRampToValueAtTime(.0001, t + len);
    o.connect(g); g.connect(to); o.start(t); o.stop(t + len + .05);
  }
  function hush(to, t, len, vol, freq, q, type, slide) {
    var s = ac.createBufferSource(), f = ac.createBiquadFilter(), g = ac.createGain();
    s.buffer = noiseBuf; s.loop = true; f.type = type || 'bandpass'; f.frequency.setValueAtTime(freq, t); if (slide) f.frequency.exponentialRampToValueAtTime(slide, t + len); f.Q.value = q || 1;
    g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(vol, t + Math.min(.02, len / 4)); g.gain.exponentialRampToValueAtTime(.0001, t + len);
    s.connect(f); f.connect(g); g.connect(to); s.start(t, rnd()); s.stop(t + len + .05);
  }
  // Four chords that go round, and a scale that sits on all of them.
  var CHORDS = [[0, 4, 7, 11], [-3, 0, 4, 7], [-7, -3, 0, 4], [-5, -1, 2, 5]], SCALE = [0, 2, 4, 7, 9], BASE = 196;
  function hz(semi) { return BASE * Math.pow(2, semi / 12); }
  function deg(i) { return hz(SCALE[((i % 5) + 5) % 5] + 12 * Math.floor(i / 5)); }
  var TUNE = [4, -9, 3, 2, -9, 4, 5, -9, 7, -9, 5, 4, -9, 2, 3, -9, 2, -9, 1, 2, -9, 4, 3, -9, 0, -9, -9, 2, -9, 1, -9, -9], beat = 0, when = 0, STEP = .34;
  // One part each. b counts eighths, c is the chord.
  var PARTS = {
    kitchen: function (g, t, b, c) { if (b % 16 === 6) tone(g, t, 1950, .9, .05); if (b % 4 === 2) tone(g, t, hz(c[(b >> 2) % 4] + 12), .5, .11, 'triangle'); if (b % 32 === 20) hush(g, t, 2.6, .03, 2400, 3, 'bandpass', 3600); },
    bath: function (g, t, b) { if (rnd() < .4) { var f = 500 + rnd() * 900; tone(g, t + rnd() * .2, f, .12, .13, 'sine', .004, f * 1.7); } if (b % 32 === 0) hush(g, t, 4, .03, 500, .7, 'lowpass'); },
    boiler: function (g, t, b, c) { if (b % 8 === 0) tone(g, t, hz(c[0] - 24), 2.4, .36, 'triangle', .06); if (b % 8 === 5) tone(g, t, hz(c[0] - 12), .4, .12, 'triangle'); if (b % 16 === 11) tone(g, t, 330, .3, .03, 'square'); },
    studio: function (g, t, b) { var n = TUNE[b % 32]; if (n > -9) { tone(g, t, deg(n + 5), .8, .15, 'triangle', .012); tone(g, t, deg(n + 5) * 2, .3, .03); } },
    study: function (g, t, b) { if (b % 8 < 5 && rnd() < .8) hush(g, t + rnd() * .04, .07, .05, 3200 + rnd() * 900, 2); if (b % 16 === 15) tone(g, t, 1300, .06, .04, 'square'); },
    garden: function (g, t, b) { var s = state(); if (b % 16 === 3 || b % 16 === 12) { if (s && s.sun > 0) for (var k = 0; k < 3 + rnd() * 3; k++) tone(g, t + k * .11, 2100 + rnd() * 700, .09, .035, 'sine', .005, 2900); else for (k = 0; k < 4; k++) tone(g, t + k * .05, 3900, .03, .018, 'triangle'); } },
    library: function (g, t, b, c) { if (b % 16 === 0) c.forEach(function (n, i) { tone(g, t + i * .05, hz(n - 12), 5, .055, 'triangle', .5); }); },
    bedroom: function (g, t, b, c) { if (b % 8 === 0) { hush(g, t, 1.6, .035, 420, .8, 'lowpass', 900); hush(g, t + 1.5, 1.3, .025, 800, .8, 'lowpass', 300); } if (b % 16 === 4) tone(g, t, hz(c[2] + 24), 2, .03); },
    door: function (g, t, b) { if (b % 64 === 30) [0, .16, .4].forEach(function (d) { tone(g, t + d, 150, .12, .3, 'triangle', .003, 90); }); if (b % 32 === 8) hush(g, t, 3, .02, 700, 4, 'bandpass', 400); },
    stairs: function (g, t, b, c) { if (b % 16 < 8) tone(g, t, hz(c[b % 4] + 12 * ((b % 8) >> 2)), .35, .07, 'triangle'); },
    dining: function (g, t, b, c) { if (rnd() < .3) tone(g, t + rnd() * .2, 2600 + rnd() * 1500, .25, .025); if (b % 8 === 4) tone(g, t, hz(c[1] + 12), 1.2, .06, 'triangle', .05); },
    flat: function (g, t, b, c) { if (b % 16 === 8 || b % 16 === 10) tone(g, t, hz(c[3] - 12), b % 16 === 8 ? .5 : 1.3, .1, 'sawtooth', .08); },
    laundry: function (g, t, b) { hush(g, t, .22, b % 2 ? .035 : .07, b % 2 ? 900 : 420, 1.2); if (b % 4 === 3) hush(g, t + STEP / 2, .1, .03, 1200, 1.5); },
    loo: function (g, t, b) { if (b % 16 === 9) tone(g, t, 700, .1, .07, 'sine', .004, 1100); if (b % 128 === 60) hush(g, t, 4.5, .09, 1500, .6, 'bandpass', 250); },
    telly: function (g, t, b) { if (rnd() < .5) tone(g, t + rnd() * .1, 260 + rnd() * 160, .14, .035, 'square', .02); if (b % 16 === 0) hush(g, t, 2.4, .012, 6000, .5, 'highpass'); },
    pantry: function (g, t, b, c) { if (b % 4 === 1 || b % 8 === 6) tone(g, t, hz(c[(b * 3) % 4] + 24), .5, .07, 'sine', .003); },
    weather: function (g, t, b) { hush(g, t, .7, .05, 1700 + 500 * Math.sin(b / 9), .5); if (b % 64 === 40) hush(g, t, 4, .22, 120, .8, 'lowpass', 60); },
    wibblers: function (g, t, b, c) { if (b % 8 === 2) tone(g, t, hz(c[2] + 12), .18, .06, 'square', .02); if (b % 8 === 3) tone(g, t, hz(c[1] + 12), .3, .06, 'square', .02); },
    clock: function (g, t, b) { hush(g, t, .03, b % 2 ? .1 : .16, b % 2 ? 1800 : 2400, 6); },
    spare: function (g, t, b, c) { if (b % 32 === 16) tone(g, t, hz(c[0] + 24), 3, .05); }
  };
  // How near each room is to them: 1 for the room they are in, less through each open wall.
  function near(s) {
    var out = {}, by = {};
    s.rooms.forEach(function (r) { by[r.name] = r; });
    [s.wib, s.wob].forEach(function (n) {
      var me = by[n]; if (!me) return;
      out[n] = Math.max(out[n] || 0, .9);
      if (me.hand) return;
      [-1, 1].forEach(function (way) {
        var at = me, v = .8;
        for (var k = 0; k < 3; k++) {
          var nx = null; s.rooms.forEach(function (r) { if (!r.hand && r.floor === at.floor && (way > 0 ? r.x === at.x + at.w : r.x + r.w === at.x)) nx = r; });
          if (!nx) break;
          out[nx.name] = Math.max(out[nx.name] || 0, v); v *= .38; at = nx;
        }
      });
    });
    return out;
  }
  function tick() {
    if (!playing) return;
    var s = state(), now = ac.currentTime;
    if (!s || !s.rooms) return;
    var n = near(s), night = s.hour < 6.3 || s.hour > 23, all = (night ? .45 : 1) * (close() ? 1.15 : .8);
    Object.keys(PARTS).forEach(function (r) { var v = (n[r] || 0) * all; if (buses[r] || v) of(r).gain.setTargetAtTime(v, now, .5); });
    if (when < now) when = now + .05;
    while (when < now + .5) {
      var chord = CHORDS[(beat >> 4) % 4];
      for (var r in n) if (PARTS[r]) PARTS[r](of(r), when + (beat % 2 ? .03 : 0), beat, chord);
      beat++; when += night ? STEP * 1.5 : STEP;
    }
  }
  if (!given) setInterval(tick, 120);
  function heard(what) {
    if (!playing) return;
    var a = what.split(' '), t = ac.currentTime + .01, k;
    if (a[0] === 'lift') { hush(out, t, 1.4, .07, 260 + 200 / +a[2], 5, 'bandpass', 420); tone(out, t, 92, .5, .12, 'triangle', .02, 130); }
    else if (a[0] === 'click') { hush(out, t, .02, .2, 3000, 3); hush(out, t + .07, .02, .1, 2200, 3); }
    else if (a[0] === 'open') { tone(out, t, deg(4 + Math.floor(rnd() * 8)), .22, .09, 'triangle'); hush(out, t, .04, .06, 1800, 2); }
    else if (a[0] === 'shut') { tone(out, t, 330, .16, .12, 'triangle', .004, 160); }
    else if (a[0] === 'flick') hush(out, t, .16, .07, 900, 2, 'bandpass', 2400);
    else if (a[0] === 'snap') { tone(out, t, 120, .16, .2, 'triangle', .003, 60); hush(out, t, .03, .07, 1400, 2); }
    else if (a[0] === 'roll') for (k = 0; k < 14; k++) hush(out, t + k * .03, .025, .07, 1200 + k * 90, 4);
    else if (a[0] === 'dock') { tone(out, t, 110 - 12 * Math.min(4, +a[2]), .32, .34, 'triangle', .004, 48); hush(out, t, .12, .09, 700, 1); }
    else if (a[0] === 'pass') [0, 2, 4].forEach(function (d, i) { tone(out, t + i * .09, deg(d + 10), .3, .06); });
    else if (a[0] === 'munch') for (k = 0; k < 7; k++) { hush(out, t + k * .55, .16, .16, 900, 1.5, 'bandpass', 380); hush(out, t + k * .55 + .2, .1, .08, 500, 1); }
    else if (a[0] === 'table') for (k = 0; k < 9; k++) tone(out, t + k * .12, deg(k + 3), .5, .05, 'triangle');
    else if (a[0] === 'ask') for (k = 0; k < 24; k++) hush(out, t + k * .055 + rnd() * .02, .03, .045, 2600 + rnd() * 1200, 3);
    else if (a[0] === 'say') {                     // a mumble, as many notes as there are syllables
      var words = a.slice(2).join(' '), say = Math.min(16, (words.match(/[aeiouy]+/g) || []).length), b = { wib: 420, wob: 250, scramble: 620, bartholomew: 130, gary: 85 }[a[1]] || 330;
      for (k = 0; k < say; k++) { var f = b * (1 + .12 * Math.sin(k * 2.1 + words.length)) * (k === say - 1 && words.indexOf('?') > 0 ? 1.2 : 1); tone(out, t + k * .15, f, .13, .055, a[1] === 'wob' ? 'square' : 'triangle', .02, f * .94); }
    }
  }
  return { on: function (to) { playing = to; if (!given) ac.resume(); out.gain.setTargetAtTime(to ? .8 : 0, ac.currentTime, .3); }, playing: function () { return playing; }, heard: heard, tick: tick, ac: ac, out: out };
};
