// Wib and Wob say the big words aloud, taking turns. This uses the browser's own speech voices: on a Mac those are the
// `say` voices, and the house pair is Sandy (Wib) and Grandpa (Wob), as in app/sound/voice.cpp; elsewhere the first
// English voice, pitched up for Wib and down for Wob. Off until the person presses Voice (browsers want a click first).
(function (root) {
  'use strict';
  var on = false, turn = 0, synth = root.speechSynthesis;
  var WHO = [{ name: 'wib', want: /sandy/i, pitch: 1.5, rate: 0.95 }, { name: 'wob', want: /grandpa/i, pitch: 0.55, rate: 0.8 }];
  function voiceFor(w) {
    var vs = synth.getVoices(), en = vs.filter(function (v) { return /^en/i.test(v.lang); });
    return en.filter(function (v) { return w.want.test(v.name); })[0] || en[0] || vs[0] || null;
  }
  function say(word) {
    if (!on || !synth || !word) return null;
    var w = WHO[turn++ % 2], u = new SpeechSynthesisUtterance(String(word).toLowerCase()), v = voiceFor(w);
    if (v) u.voice = v;
    if (!v || !w.want.test(v.name)) { u.pitch = w.pitch; u.rate = w.rate; }
    if (synth.pending) synth.cancel();   // never queue up behind a busy block
    synth.speak(u);
    return w.name;
  }
  // the words a program writes in big letters: figlet [ ... ] " WORD " font
  function bigWords(prog) {
    var out = [], re = /\bfiglet\b[^;"]*"\s([^"]*?)\s"/g, m;
    while ((m = re.exec(prog || ''))) out.push(m[1].replace(/ \/ /g, ' '));
    return out;
  }
  root.NanoVoice = { can: !!synth, say: say, bigWords: bigWords, set: function (v) { on = !!v && !!synth; if (!on && synth) synth.cancel(); return on; }, on: function () { return on; } };
})(typeof window !== 'undefined' ? window : this);
