// nano in JavaScript: the int8 model file, the word tokenizer, the program grammar and greedy constrained decoding.
// A port of runtime.py, tok.py and dsl.grammar(); test_parity.js checks it against the Python runtime.
// Works in a browser (window.Nano) and in Node (module.exports).
(function (root) {
  'use strict';
  var TYPES = ['text_editor', 'life', 'cube', 'orbit', 'gradient', 'test_pattern', 'verse', 'paint'];
  var REGIONS = ['left', 'right', 'top', 'bottom', 'topleft', 'topright', 'bottomleft', 'bottomright', 'center', 'full'];
  var FONTS = ['standard', 'slant', 'small', 'big', 'banner', 'block', 'bubble', 'digital', 'lean', 'mini', 'script',
    'shadow', 'smslant', 'doom', 'larry3d', 'starwars'];
  var VARS = ['$a', '$b', '$c', '$d', '$e', '$f', '$g', '$h'];
  var OPS = ['open', 'picture', 'primer', 'find', 'write', 'replace', 'figlet', 'reverse', 'copy', 'close', 'keep', 'focus', 'layout', 'tile',
    'cascade', 'fill', 'put', 'size', 'move'];
  var SEL_KINDS = ['type', 'title', 'front', 'only', 'all', 'text', 'narrower', 'wider'];
  var END = '</s>';

  function tokenize(s) { return String(s).match(/[A-Za-z_$]+|[0-9]+|[^\sA-Za-z0-9_$]/g) || []; }

  function isUpperWord(t) { return /[A-Za-z]/.test(t) && t === t.toUpperCase(); }
  function shape(t) {
    if (/^[0-9]+$/.test(t)) return 1;
    if (t.length > 1 && isUpperWord(t)) return 2;
    if (/^[A-Z]/.test(t)) return 3;
    if (t === "'" || t === '"') return 4;
    if (!/^[A-Za-z0-9]/.test(t)) return 5;
    return 0;
  }

  // ---------------- grammar (dsl.grammar) ----------------
  function is() { var s = new Set(arguments); return function (t) { return s.has(t); }; }
  var isDigit = function (t) { return /^[0-9]+$/.test(t); };
  var never = function () { return false; };

  function* grammar() {
    var defined = [], editors = new Set();
    function* dead() { for (;;) yield never; }
    function* string() {
      yield is('"');
      var n = 0;
      for (;;) {
        var t = yield (function (n) { return function (x) { return (x !== '"' && x !== ';' && x !== END) || (x === '"' && n > 0); }; })(n);
        if (t === '"') return;
        n++;
      }
    }
    function* sel(textOnly) {
      var t = yield function (x) { return (textOnly ? editors.has(x) : defined.indexOf(x) >= 0) || x === '['; };
      if (t !== '[') return;
      var k = yield (textOnly ? is('type', 'title', 'only', 'front', 'text') : is.apply(null, SEL_KINDS));
      if (k === 'type') yield (textOnly ? is('text_editor') : is.apply(null, TYPES));
      else if (k === 'title') yield* string();
      else if (k === 'narrower' || k === 'wider') yield isDigit;
      yield is(']');
    }
    function* item() {   // the rest of a bracketed layout item, after '['
      var k = yield is.apply(null, SEL_KINDS);
      if (k === 'type') yield is.apply(null, TYPES);
      else if (k === 'title') yield* string();
      else if (k === 'narrower' || k === 'wider') yield isDigit;
      yield is(']');
    }
    function* num() { yield function (x) { return isDigit(x) || x === '='; }; }
    var first = true;
    for (;;) {
      var op = yield (function (f) { return function (x) { return OPS.indexOf(x) >= 0 || (x === END && !f); }; })(first);
      if (op === END) yield* dead();
      first = false;
      if (op === 'picture' || op === 'primer') {
        var pv = defined.length < VARS.length ? VARS[defined.length] : null;
        yield is(pv);
        yield* string();
        defined.push(pv);
      } else if (op === 'open' || op === 'find') {
        var v = defined.length < VARS.length ? VARS[defined.length] : null;
        yield is(v);
        if (op === 'open') {
          var typ = yield is.apply(null, TYPES);
          var t = yield is('title', ';', END);
          defined.push(v);
          if (typ === 'text_editor') editors.add(v);
          if (t === 'title') yield* string();
          else { if (t === END) yield* dead(); continue; }
        } else {
          yield* sel(false);
          defined.push(v); editors.add(v);
        }
      } else if (op === 'write' || op === 'replace') { yield* sel(true); yield* string(); }
      else if (op === 'figlet') { yield* sel(true); yield* string(); yield is.apply(null, FONTS); }
      else if (op === 'reverse') { yield* sel(true); }
      else if (op === 'close' || op === 'keep' || op === 'focus') { yield* sel(false); }
      else if (op === 'copy') { yield* sel(true); yield* sel(true); }
      else if (op === 'tile' || op === 'cascade') { /* nothing */ }
      else if (op === 'fill' || op === 'put') { yield* sel(false); yield is.apply(null, REGIONS); }
      else if (op === 'size' || op === 'move') { yield* sel(false); yield* num(); yield* num(); }
      else if (op === 'layout') {
        var t2 = yield function (x) { return x === 'in' || defined.indexOf(x) >= 0 || x === '['; };
        if (t2 === 'in') {
          yield is('left', 'right', 'top', 'bottom');
          t2 = yield function (x) { return defined.indexOf(x) >= 0 || x === '['; };
        }
        if (t2 === '[') yield* item();
        var lastBar = false;
        for (;;) {
          var t3 = yield (function (lb) { return function (x) { return defined.indexOf(x) >= 0 || x === '[' || (!lb && (x === '|' || x === ';' || x === END)); }; })(lastBar);
          if (t3 === ';' || t3 === END) { if (t3 === END) yield* dead(); break; }
          if (t3 === '|') { lastBar = true; continue; }
          lastBar = false;
          if (t3 === '[') yield* item();
        }
        continue;
      }
      var e = yield is(';', END);
      if (e === END) yield* dead();
    }
  }

  function Constraint() { this.g = grammar(); this.pred = this.g.next().value; }
  Constraint.prototype.ok = function (t) { return this.pred(t); };
  Constraint.prototype.feed = function (t) { this.pred = this.g.next(t).value; };

  // ---------------- model file ----------------
  function f16(h) {
    var s = (h & 0x8000) ? -1 : 1, e = (h >> 10) & 0x1f, m = h & 0x3ff;
    if (e === 0) return s * Math.pow(2, -14) * (m / 1024);
    if (e === 31) return m ? NaN : s * Infinity;
    return s * Math.pow(2, e - 15) * (1 + m / 1024);
  }
  async function inflate(bytes) {
    if (typeof DecompressionStream !== 'undefined') {
      var ds = new DecompressionStream('deflate');
      var out = new Response(new Blob([bytes]).stream().pipeThrough(ds));
      return new Uint8Array(await out.arrayBuffer());
    }
    return new Uint8Array(require('zlib').inflateSync(Buffer.from(bytes)));
  }

  async function load(buf) {
    var u8 = new Uint8Array(buf);
    if (String.fromCharCode.apply(null, u8.subarray(0, 5)) !== 'NANO1') throw new Error('not a nano file');
    var n = new DataView(u8.buffer, u8.byteOffset).getUint32(5, true);
    var h = JSON.parse(new TextDecoder().decode(await inflate(u8.subarray(9, 9 + n))));
    var base = 9 + n, W = {};
    for (var name in h.t) {
      var e = h.t[name], raw = u8.subarray(base + e.off, base + e.off + e.len);
      var dv = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
      if (e.kind === 'q8') {
        var r = e.shape[0], c = e.shape[1], a = new Float32Array(r * c);
        for (var i = 0; i < r; i++) {
          var sc = f16(dv.getUint16(r * c + i * 2, true));
          for (var j = 0; j < c; j++) a[i * c + j] = dv.getInt8(i * c + j) * sc;
        }
        W[name] = { r: r, c: c, a: a };
      } else {
        var len = e.len / 2, v = new Float32Array(len);
        for (var k = 0; k < len; k++) v[k] = f16(dv.getUint16(k * 2, true));
        W[name] = { r: 1, c: len, a: v };
      }
    }
    return new Model(h, W);
  }

  // ---------------- maths on rows (arrays of Float32Array) ----------------
  function row(M, i) { return M.a.subarray(i * M.c, (i + 1) * M.c); }
  function linRow(x, M, b, r0, r1) {           // y = x M[r0:r1]^T + b[r0:r1]
    r0 = r0 || 0; r1 = r1 === undefined ? M.r : r1;
    var y = new Float32Array(r1 - r0), c = M.c, a = M.a;
    for (var o = r0; o < r1; o++) {
      var s = b ? b.a[o] : 0, off = o * c;
      for (var j = 0; j < c; j++) s += x[j] * a[off + j];
      y[o - r0] = s;
    }
    return y;
  }
  function lin(X, M, b, r0, r1) { return X.map(function (x) { return linRow(x, M, b, r0, r1); }); }
  function ln(x, w, b) {
    var n = x.length, m = 0, v = 0, y = new Float32Array(n);
    for (var i = 0; i < n; i++) m += x[i];
    m /= n;
    for (i = 0; i < n; i++) v += (x[i] - m) * (x[i] - m);
    v /= n;
    var d = Math.sqrt(v + 1e-5);
    for (i = 0; i < n; i++) y[i] = (x[i] - m) / d * w.a[i] + b.a[i];
    return y;
  }
  function add(a, b) { var y = new Float32Array(a.length); for (var i = 0; i < a.length; i++) y[i] = a[i] + b[i]; return y; }

  function Model(h, W) {
    this.cfg = h.cfg; this.vin = h.vin; this.vout = h.vout; this.dsl = new Set(h.dsl); this.W = W;
    this.sin = new Map(h.vin.map(function (w, i) { return [w, i]; }));
    this.sout = new Map(h.vout.map(function (w, i) { return [w, i]; }));
    this.d = h.cfg.d; this.heads = h.cfg.heads;
  }
  Model.prototype.mha = function (p, Q, KV, causal) {
    var W = this.W, d = this.d, H = this.heads, hd = d / H;
    var iw = W[p + 'in_proj_weight'], ib = W[p + 'in_proj_bias'];
    var q = lin(Q, iw, ib, 0, d), k = lin(KV, iw, ib, d, 2 * d), v = lin(KV, iw, ib, 2 * d, 3 * d);
    var T = Q.length, S = KV.length, sq = Math.sqrt(hd), out = [];
    for (var t = 0; t < T; t++) {
      var o = new Float32Array(d);
      for (var hh = 0; hh < H; hh++) {
        var off = hh * hd, sc = new Float64Array(S), mx = -Infinity;
        for (var s = 0; s < S; s++) {
          var z = 0;
          for (var j = 0; j < hd; j++) z += q[t][off + j] * k[s][off + j];
          z /= sq;
          if (causal && s > t) z = -1e9;
          sc[s] = z; if (z > mx) mx = z;
        }
        var sum = 0;
        for (s = 0; s < S; s++) { sc[s] = Math.exp(sc[s] - mx); sum += sc[s]; }
        for (s = 0; s < S; s++) { var a = sc[s] / sum; for (j = 0; j < hd; j++) o[off + j] += a * v[s][off + j]; }
      }
      out.push(o);
    }
    return lin(out, W[p + 'out_proj.weight'], W[p + 'out_proj.bias']);
  };
  Model.prototype.ff = function (p, X) {
    var W = this.W;
    return X.map(function (x) {
      var hdn = linRow(x, W[p + 'linear1.weight'], W[p + 'linear1.bias']);
      for (var i = 0; i < hdn.length; i++) if (hdn[i] < 0) hdn[i] = 0;
      return linRow(hdn, W[p + 'linear2.weight'], W[p + 'linear2.bias']);
    });
  };
  Model.prototype.encode = function (toks) {
    var W = this.W, self = this, unk = this.sin.get('<unk>');
    var x = toks.map(function (t, i) {
      var id = self.sin.has(t.toLowerCase()) ? self.sin.get(t.toLowerCase()) : unk;
      return add(add(row(W['in_emb.weight'], id), row(W['shape_emb.weight'], shape(t))), row(W['in_pos.weight'], i));
    });
    for (var i = 0; i < this.cfg.enc_layers; i++) {
      var p = 'enc.layers.' + i + '.';
      var h = x.map(function (r) { return ln(r, W[p + 'norm1.weight'], W[p + 'norm1.bias']); });
      var a = this.mha(p + 'self_attn.', h, h, false);
      x = x.map(function (r, j) { return add(r, a[j]); });
      var f = this.ff(p, x.map(function (r) { return ln(r, W[p + 'norm2.weight'], W[p + 'norm2.bias']); }));
      x = x.map(function (r, j) { return add(r, f[j]); });
    }
    return x;
  };
  function copyPos(toks, w, last) {
    var pos = [];
    toks.forEach(function (t, i) { if (t === w) pos.push(i); });
    if (!pos.length) return -1;
    for (var i = 0; i < pos.length; i++) if (pos[i] > last) return pos[i];
    return pos[0];
  }
  Model.prototype.program = function (text, opts) {
    opts = opts || {};
    var W = this.W, d = this.d, V = this.vout.length, maxLen = opts.maxLen || 110;
    var con = opts.constrain === false ? null : new Constraint();
    var toks = tokenize(text).slice(0, this.cfg.max_in);
    if (!toks.length) return '';
    var mem = this.encode(toks), out = [], embs = [];
    var prevId = this.sout.get('<s>'), prevCp = -1, lastCp = -1, unk = this.sout.get('<unk>');
    var steps = Math.min(maxLen, this.cfg.max_out - 1);
    for (var step = 0; step < steps; step++) {
      var e = prevCp >= 0 ? linRow(mem[prevCp], W['copy_in.weight'], null) : row(W['out_emb.weight'], prevId);
      embs.push(add(e, row(W['out_pos.weight'], step)));
      var x = embs.slice();
      for (var i = 0; i < this.cfg.dec_layers; i++) {
        var p = 'dec.layers.' + i + '.';
        var h = x.map(function (r) { return ln(r, W[p + 'norm1.weight'], W[p + 'norm1.bias']); });
        var a = this.mha(p + 'self_attn.', h, h, true);
        x = x.map(function (r, j) { return add(r, a[j]); });
        h = x.map(function (r) { return ln(r, W[p + 'norm2.weight'], W[p + 'norm2.bias']); });
        a = this.mha(p + 'multihead_attn.', h, mem, false);
        x = x.map(function (r, j) { return add(r, a[j]); });
        var f = this.ff(p, x.map(function (r) { return ln(r, W[p + 'norm3.weight'], W[p + 'norm3.bias']); }));
        x = x.map(function (r, j) { return add(r, f[j]); });
      }
      var hl = ln(x[x.length - 1], W['norm.weight'], W['norm.bias']);
      var gen = linRow(hl, W['out_emb.weight'], null);
      var pq = linRow(hl, W['ptr_q.weight'], null), sd = Math.sqrt(d);
      var scores = new Float64Array(V + toks.length);
      for (i = 0; i < V; i++) scores[i] = gen[i];
      for (i = 0; i < toks.length; i++) { var z = 0; for (var j = 0; j < d; j++) z += mem[i][j] * pq[j]; scores[V + i] = z / sd; }
      if (con) {
        var mask = [], any = false;
        for (i = 0; i < scores.length; i++) { var okk = con.ok(i < V ? this.vout[i] : toks[i - V]); mask.push(okk); any = any || okk; }
        if (any) for (i = 0; i < scores.length; i++) if (!mask[i]) scores[i] = -1e9;
      }
      var k = 0;
      for (i = 1; i < scores.length; i++) if (scores[i] > scores[k]) k = i;
      var w, src = -1;
      if (k < V) { w = this.vout[k]; if (w === END) break; }
      else { w = toks[k - V]; src = k - V; }
      if (con) con.feed(w);
      out.push(w);
      prevId = this.sout.has(w) ? this.sout.get(w) : unk;
      prevCp = this.dsl.has(w) ? -1 : (src >= 0 ? src : copyPos(toks, w, lastCp));
      if (prevCp >= 0) lastCp = prevCp;
    }
    return out.join(' ');
  };

  var api = { load: load, tokenize: tokenize, Constraint: Constraint, TYPES: TYPES, REGIONS: REGIONS, FONTS: FONTS, VARS: VARS };
  if (typeof module !== 'undefined' && module.exports) module.exports = api; else root.Nano = api;
})(typeof window !== 'undefined' ? window : this);
