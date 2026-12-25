// Wib and Wob's small voice: a 96 KB speech engine (216 KB of WebAssembly unpacked) that imitates the two
// macOS voices, Sandy for Wib and Grandpa for Wob. One file for node (small_say.mjs) and for the page
// (linked into wwdos.js by app/web/CMakeLists.txt). The engine's bytes are not in this repo and must not be:
// see docs/voices.md. They come from a file, or from the token page they are published in on Base.
var WWSmallVoice = (function () {
  var CONTRACT = '0x541112BA9c50c32F3C82F326C862b295E7655b77';   // Wib & Wob Talky Board, token 1
  var CALL = '0xc87b56dd' + '1'.padStart(64, '0');                // tokenURI(1)
  var SHA256 = '56ca9d8a99d26bace38c40c36cb218c4766183bbe12807c4595c7db85059f8b9';   // of the packed bytes
  var NODES = ['https://mainnet.base.org', 'https://base-rpc.publicnode.com', 'https://1rpc.io/base'];
  var RATE = 22050;   // what speak() returns: the desk's mixer rate, twice the engine's own

  function bytes(b64) { return Uint8Array.from(atob(b64), function (c) { return c.charCodeAt(0); }); }
  function text(u8) { return new TextDecoder().decode(u8); }

  async function check(packed) {
    var d = new Uint8Array(await crypto.subtle.digest('SHA-256', packed));
    var hex = Array.from(d, function (b) { return b.toString(16).padStart(2, '0'); }).join('');
    if (hex !== SHA256) throw new Error('the voice is not the one we know (sha256 ' + hex.slice(0, 12) + ')');
    return packed;
  }

  // The answer of eth_call tokenURI(1): JSON, holding a page, holding the packed engine.
  function fromTokenURI(result) {
    var b = Uint8Array.from(result.slice(2).match(/../g), function (h) { return parseInt(h, 16); });
    var n = new DataView(b.buffer).getUint32(60);
    var token = JSON.parse(text(bytes(text(b.subarray(64, 64 + n)).split(',')[1])));
    var page = text(bytes(token.animation_url.split(',')[1]));
    var m = /const B64="([^"]+)"/.exec(page);
    if (!m) throw new Error('the token page holds no voice');
    return bytes(m[1]);
  }

  async function fromChain() {
    var why = '';
    for (var i = 0; i < NODES.length; i++) {
      try {
        var r = await fetch(NODES[i], {
          method: 'POST', headers: { 'content-type': 'application/json' },
          body: JSON.stringify({ jsonrpc: '2.0', id: 1, method: 'eth_call', params: [{ to: CONTRACT, data: CALL }, 'latest'] }),
          signal: AbortSignal.timeout(20000)
        });
        var j = await r.json();
        if (!j.result) throw new Error((j.error && j.error.message) || 'no answer');
        return await check(fromTokenURI(j.result));
      } catch (e) { why = e.message; }
    }
    throw new Error('could not read the voice from Base: ' + why);
  }

  async function unpack(packed) {
    var s = new Blob([packed]).stream().pipeThrough(new DecompressionStream('deflate-raw'));
    return new Uint8Array(await new Response(s).arrayBuffer());
  }

  // Twice the rate: a new sample between each two, by a 16-tap windowed sinc, so the join adds no hiss.
  var TAPS = 8, SINC = [];
  for (var k = 0; k < TAPS; k++) {
    var x = k + 0.5;
    SINC.push(Math.sin(Math.PI * x) / (Math.PI * x) * (0.5 + 0.5 * Math.cos(Math.PI * x / TAPS)));
  }
  function doubled(a) {
    var out = new Int16Array(a.length * 2);
    for (var i = 0; i < a.length; i++) {
      var v = 0;
      for (var k = 0; k < TAPS; k++) v += SINC[k] * ((a[i - k] || 0) + (a[i + 1 + k] || 0));
      out[2 * i] = a[i];
      out[2 * i + 1] = Math.max(-32768, Math.min(32767, Math.round(v)));
    }
    return out;
  }

  // Starts the engine. speak(who, text, wpm) answers at once with 16-bit mono at RATE; about 2 ms for 3 s of speech.
  async function start(packed) {
    var mem;
    var made = await WebAssembly.instantiate(await unpack(packed), { wasi_snapshot_preview1: {
      environ_get: function () { return 0; },
      environ_sizes_get: function (c, s) { var v = new DataView(mem.buffer); v.setUint32(c, 0, true); v.setUint32(s, 0, true); return 0; },
      proc_exit: function () { throw new Error('the voice stopped'); }
    } });
    var ex = made.instance.exports;
    mem = ex.memory;
    ex._initialize();
    ex.evv_init();
    return function speak(who, words, wpm) {
      // ` starts a command to the engine, not a word.
      var u = new TextEncoder().encode(words.replace(/`/g, ' '));
      ex.evv_reset();
      var p = ex.evv_alloc(u.length + 1);
      new Uint8Array(mem.buffer, p, u.length + 1).set(u);
      new Uint8Array(mem.buffer)[p + u.length] = 0;
      var n = ex.evv_speak(who === 'wob' ? 1 : 0, wpm || 200, p, u.length);
      ex.evv_free(p);
      return doubled(new Int16Array(mem.buffer.slice(ex.evv_pcm_ptr(), ex.evv_pcm_ptr() + n * 2)));
    };
  }

  return { RATE: RATE, SHA256: SHA256, check: check, fromChain: fromChain, start: start };
})();
if (typeof module === 'object' && module.exports) module.exports = WWSmallVoice;
