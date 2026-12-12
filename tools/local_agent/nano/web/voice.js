// Wib and Wob read the cut-up aloud, taking alternate lines as they are typed (root.NanoCut, from lenses.js), and the
// line being spoken is marked with ►. With no cut-up on screen they say the big words a program writes.
// EvvVoice (evvvoice.js) speaks: OpenEVV in a worker when the page is cross-origin isolated, the browser's own voices
// otherwise (Sandy for Wib and Grandpa for Wob on a Mac). Browsers want a click before sound, so the voice comes on
// with the person's first click on the page unless they turned it off before (localStorage nano.voice).
(function (root) {
  'use strict';
  var EV = root.EvvVoice || null, synth = root.speechSynthesis, on = false, turn = 0;
  var drive = { id: 0, i: 0, busy: false, timer: null };

  function speak(text, who) {
    if (!on || !text) return Promise.resolve();
    if (EV) return Promise.resolve(EV.say(text, who));
    return new Promise(function (ok) {
      var u = new SpeechSynthesisUtterance(String(text).toLowerCase()), vs = synth.getVoices().filter(function (v) { return /^en/i.test(v.lang); });
      var v = vs.filter(function (x) { return (who === 'wob' ? /grandpa/i : /sandy/i).test(x.name); })[0];
      if (v) u.voice = v; else { u.pitch = who === 'wob' ? 0.55 : 1.5; u.rate = who === 'wob' ? 0.8 : 0.95; if (vs[0]) u.voice = vs[0]; }
      u.onend = u.onerror = ok; setTimeout(ok, 15000); synth.speak(u);
    });
  }
  // a cut-up is live while its lens has drawn in the last second
  function liveCut() { var c = root.NanoCut; return c && Date.now() - c.seen < 1000 ? c : null; }

  // Each tick: if the next line of the live cut-up has been typed out, speak it and mark it; one line at a time.
  function tick() {
    var c = liveCut();
    if (!on || drive.busy || !c) return;
    if (c.id !== drive.id) { drive.id = c.id; drive.i = 0; }
    var row = c.lines[drive.i];
    if (!row || c.typed() < row.end) return;
    drive.busy = true; c.now = drive.i;
    speak(row.text, row.who).then(function () {
      if (root.NanoCut === c) { c.now = -1; drive.i++; }
      drive.busy = false;
    });
  }

  function say(word) {
    if (!on || !word || liveCut()) return null;   // the cut-up has the floor while it is on screen
    var who = turn++ % 2 ? 'wob' : 'wib';
    speak(word, who);
    return who;
  }
  // the words a program writes in big letters: figlet [ ... ] " WORD " font
  function bigWords(prog) {
    var out = [], re = /\bfiglet\b[^;"]*"\s([^"]*?)\s"/g, m;
    while ((m = re.exec(prog || ''))) out.push(m[1].replace(/ \/ /g, ' '));
    return out;
  }
  function set(v) {
    on = !!v && !!(EV || synth);
    try { localStorage.setItem('nano.voice', on ? 'on' : 'off'); } catch (e) {}
    if (EV) { if (on) EV.enable(); else EV.disable(); } else if (!on && synth) synth.cancel();
    clearInterval(drive.timer); drive.timer = on ? setInterval(tick, 150) : null;
    if (on) { var c = liveCut(); if (c) { drive.id = c.id; drive.i = 0; while (c.lines[drive.i + 1] && c.typed() >= c.lines[drive.i + 1].end) drive.i++; } }
    return on;
  }
  function wanted() { try { return localStorage.getItem('nano.voice') !== 'off'; } catch (e) { return true; } }
  root.NanoVoice = { can: !!(EV || synth), say: say, bigWords: bigWords, set: set, on: function () { return on; }, wanted: wanted,
    credit: EV && EV.credit || '' };
})(typeof window !== 'undefined' ? window : this);
