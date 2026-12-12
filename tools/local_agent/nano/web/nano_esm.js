// ES-module port used by build_demo.py (nano-desk.html); nano.js is the separate port used by index.html.
// nano model runtime for the browser: a JavaScript port of runtime.py, tok.py, model.shape and the
// grammar in dsl.py. Loads a NANO1 file (int8 matrices, float16 vectors) and turns a request into a program.
// Must give the same programs as runtime.py; check with tools/local_agent/nano/web/check.mjs.

const TYPES = ["text_editor", "life", "cube", "orbit", "gradient", "test_pattern", "verse", "paint"];
const REGIONS = ["left", "right", "top", "bottom", "topleft", "topright", "bottomleft", "bottomright", "center", "full"];
const FONTS = ["standard", "slant", "small", "big", "banner", "block", "bubble", "digital", "lean", "mini", "script",
  "shadow", "smslant", "doom", "larry3d", "starwars"];
const VARS = [..."abcdefgh"].map((c) => "$" + c);
const OPS = ["open", "picture", "primer", "find", "write", "replace", "figlet", "reverse", "copy", "close", "keep", "focus", "layout", "tile",
  "cascade", "fill", "put", "size", "move"];
const SEL_KINDS = ["type", "title", "front", "only", "all", "text", "narrower", "wider"];
const END = "</s>";

export function tokenize(s) {
  return s.match(/[A-Za-z_$]+|[0-9]+|[^\sA-Za-z0-9_$]/g) || [];
}

function shape(t) {
  if (/^\d+$/.test(t)) return 1;
  const cased = t.toUpperCase() !== t.toLowerCase();
  if (cased && t === t.toUpperCase() && t.length > 1) return 2;
  if (/^\p{Lu}/u.test(t)) return 3;
  if (t === "'" || t === '"') return 4;
  if (!/^[\p{L}\p{N}]/u.test(t)) return 5;
  return 0;
}

// ---------------- grammar (dsl.grammar) ----------------
const is = (...ws) => { const s = new Set(ws); return (t) => s.has(t); };
const isDigit = (x) => /^\d+$/.test(x);
const never = () => false;

function* grammar() {
  const defined = [];
  const editors = new Set();
  function* string() {
    yield is('"');
    let n = 0;
    while (true) {
      const nn = n;
      const t = yield (x) => (x !== '"' && x !== ";" && x !== END) || (x === '"' && nn > 0);
      if (t === '"') return;
      n++;
    }
  }
  function* sel(textOnly = false) {
    const ok = textOnly ? editors : new Set(defined);
    const t = yield (x) => ok.has(x) || x === "[";
    if (t !== "[") return;
    const k = yield (textOnly ? is("type", "title", "only", "front", "text") : is(...SEL_KINDS));
    if (k === "type") yield (textOnly ? is("text_editor") : is(...TYPES));
    else if (k === "title") yield* string();
    else if (k === "narrower" || k === "wider") yield isDigit;
    yield is("]");
  }
  function* num() { yield (x) => isDigit(x) || x === "="; }
  function* bracket() {
    const k = yield is(...SEL_KINDS);
    if (k === "type") yield is(...TYPES);
    else if (k === "title") yield* string();
    else if (k === "narrower" || k === "wider") yield isDigit;
    yield is("]");
  }
  function* dead() { while (true) yield never; }
  let first = true;
  while (true) {
    const f = first;
    const op = yield (x) => OPS.includes(x) || (x === END && !f);
    if (op === END) yield* dead();
    first = false;
    if (op === "picture" || op === "primer") {
      const pv = defined.length < VARS.length ? VARS[defined.length] : null;
      yield is(pv);
      yield* string();
      defined.push(pv);
    } else if (op === "open" || op === "find") {
      const v = defined.length < VARS.length ? VARS[defined.length] : null;
      yield is(v);
      if (op === "open") {
        const typ = yield is(...TYPES);
        const t = yield is("title", ";", END);
        defined.push(v);
        if (typ === "text_editor") editors.add(v);
        if (t === "title") yield* string();
        else { if (t === END) yield* dead(); continue; }
      } else {
        yield* sel();
        defined.push(v); editors.add(v);
      }
    } else if (op === "write" || op === "replace") { yield* sel(true); yield* string(); }
    else if (op === "figlet") { yield* sel(true); yield* string(); yield is(...FONTS); }
    else if (op === "reverse") yield* sel(true);
    else if (op === "close" || op === "keep" || op === "focus") yield* sel();
    else if (op === "copy") { yield* sel(true); yield* sel(true); }
    else if (op === "tile" || op === "cascade") { /* no args */ }
    else if (op === "fill" || op === "put") { yield* sel(); yield is(...REGIONS); }
    else if (op === "size" || op === "move") { yield* sel(); yield* num(); yield* num(); }
    else if (op === "layout") {
      let t = yield (x) => x === "in" || defined.includes(x) || x === "[";
      if (t === "in") {
        yield is("left", "right", "top", "bottom");
        t = yield (x) => defined.includes(x) || x === "[";
      }
      if (t === "[") yield* bracket();
      let lastBar = false;
      while (true) {
        const lb = lastBar;
        t = yield (x) => defined.includes(x) || x === "[" || (!lb && (x === "|" || x === ";" || x === END));
        if (t === ";" || t === END) { if (t === END) yield* dead(); break; }
        if (t === "|") { lastBar = true; continue; }
        lastBar = false;
        if (t === "[") yield* bracket();
      }
      continue;
    }
    const t = yield is(";", END);
    if (t === END) yield* dead();
  }
}

class Constraint {
  constructor() { this.g = grammar(); this.pred = this.g.next().value; }
  ok(tok) { return this.pred(tok); }
  feed(tok) { this.pred = this.g.next(tok).value; }
}

// ---------------- weights ----------------
function f16(h) {
  const s = h & 0x8000 ? -1 : 1, e = (h >> 10) & 0x1f, m = h & 0x3ff;
  if (e === 0) return s * m * 2 ** -24;
  if (e === 31) return m ? NaN : s * Infinity;
  return s * (1 + m / 1024) * 2 ** (e - 15);
}

async function inflate(bytes) {
  const ds = new DecompressionStream("deflate");
  const buf = await new Response(new Blob([bytes]).stream().pipeThrough(ds)).arrayBuffer();
  return new TextDecoder().decode(buf);
}

// A matrix: Float32Array, rows x cols, row-major.
class Mat { constructor(r, c, a) { this.r = r; this.c = c; this.a = a || new Float32Array(r * c); } }

// x (n x k) times W^T where W is (m x k): result n x m. Optional bias (length m).
function linear(x, W, b) {
  const n = x.r, k = x.c, m = W.r, out = new Mat(n, m), xa = x.a, wa = W.a, oa = out.a;
  for (let i = 0; i < n; i++) {
    const xo = i * k;
    for (let j = 0; j < m; j++) {
      let s = b ? b[j] : 0;
      const wo = j * k;
      for (let t = 0; t < k; t++) s += xa[xo + t] * wa[wo + t];
      oa[i * m + j] = s;
    }
  }
  return out;
}

function layerNorm(x, w, b) {
  const out = new Mat(x.r, x.c), d = x.c;
  for (let i = 0; i < x.r; i++) {
    let mean = 0; for (let t = 0; t < d; t++) mean += x.a[i * d + t]; mean /= d;
    let v = 0; for (let t = 0; t < d; t++) { const q = x.a[i * d + t] - mean; v += q * q; } v /= d;
    const inv = 1 / Math.sqrt(v + 1e-5);
    for (let t = 0; t < d; t++) out.a[i * d + t] = (x.a[i * d + t] - mean) * inv * w[t] + b[t];
  }
  return out;
}

function addInPlace(x, y) { for (let i = 0; i < x.a.length; i++) x.a[i] += y.a[i]; return x; }

function rows(W, r0, r1) { return new Mat(r1 - r0, W.c, W.a.subarray(r0 * W.c, r1 * W.c)); }

export class Nano {
  static async load(url) {
    const data = new Uint8Array(await (await fetch(url)).arrayBuffer());
    return Nano.fromBytes(data);
  }

  static async fromBytes(data) {
    const magic = new TextDecoder().decode(data.subarray(0, 5));
    if (magic !== "NANO1") throw new Error("not a NANO1 file");
    const dv = new DataView(data.buffer, data.byteOffset, data.byteLength);
    const n = dv.getUint32(5, true);
    const h = JSON.parse(await inflate(data.subarray(9, 9 + n)));
    const base = 9 + n;
    const nano = new Nano();
    nano.cfg = h.cfg; nano.vin = h.vin; nano.vout = h.vout; nano.dsl = new Set(h.dsl);
    nano.sin = new Map(h.vin.map((w, i) => [w, i]));
    nano.sout = new Map(h.vout.map((w, i) => [w, i]));
    nano.W = {};
    for (const [name, e] of Object.entries(h.t)) {
      const o = base + e.off;
      if (e.kind === "q8") {
        const [r, c] = e.shape, m = new Mat(r, c);
        const q = new Int8Array(data.buffer, data.byteOffset + o, r * c);
        for (let i = 0; i < r; i++) {
          const s = f16(dv.getUint16(o + r * c + 2 * i, true));
          for (let j = 0; j < c; j++) m.a[i * c + j] = q[i * c + j] * s;
        }
        nano.W[name] = m;
      } else {
        const len = e.shape.reduce((a, b) => a * b, 1), a = new Float32Array(len);
        for (let i = 0; i < len; i++) a[i] = f16(dv.getUint16(o + 2 * i, true));
        nano.W[name] = e.shape.length === 2 ? new Mat(e.shape[0], e.shape[1], a) : a;
      }
    }
    nano.d = h.cfg.d; nano.heads = h.cfg.heads;
    nano.bytes = data.byteLength;
    return nano;
  }

  mha(p, qIn, kvIn, causal) {
    const W = this.W, d = this.d, H = this.heads, hd = d / H;
    const ipw = W[p + "in_proj_weight"], ipb = W[p + "in_proj_bias"];
    const q = linear(qIn, rows(ipw, 0, d), ipb.subarray(0, d));
    const k = linear(kvIn, rows(ipw, d, 2 * d), ipb.subarray(d, 2 * d));
    const v = linear(kvIn, rows(ipw, 2 * d, 3 * d), ipb.subarray(2 * d, 3 * d));
    const Tq = q.r, Tk = k.r, o = new Mat(Tq, d), sc = new Float32Array(Tk), scale = 1 / Math.sqrt(hd);
    for (let hh = 0; hh < H; hh++) {
      const off = hh * hd;
      for (let i = 0; i < Tq; i++) {
        let mx = -Infinity;
        for (let j = 0; j < Tk; j++) {
          let s = 0;
          for (let t = 0; t < hd; t++) s += q.a[i * d + off + t] * k.a[j * d + off + t];
          s *= scale;
          if (causal && j > i) s = -1e9;
          sc[j] = s; if (s > mx) mx = s;
        }
        let sum = 0;
        for (let j = 0; j < Tk; j++) { sc[j] = Math.exp(sc[j] - mx); sum += sc[j]; }
        for (let t = 0; t < hd; t++) {
          let acc = 0;
          for (let j = 0; j < Tk; j++) acc += sc[j] * v.a[j * d + off + t];
          o.a[i * d + off + t] = acc / sum;
        }
      }
    }
    return linear(o, W[p + "out_proj.weight"], W[p + "out_proj.bias"]);
  }

  ff(p, x) {
    const W = this.W, h = linear(x, W[p + "linear1.weight"], W[p + "linear1.bias"]);
    for (let i = 0; i < h.a.length; i++) if (h.a[i] < 0) h.a[i] = 0;
    return linear(h, W[p + "linear2.weight"], W[p + "linear2.bias"]);
  }

  encode(toks) {
    const W = this.W, d = this.d, x = new Mat(toks.length, d), unk = this.sin.get("<unk>");
    toks.forEach((t, i) => {
      const id = this.sin.has(t.toLowerCase()) ? this.sin.get(t.toLowerCase()) : unk, sh = shape(t);
      for (let j = 0; j < d; j++)
        x.a[i * d + j] = W["in_emb.weight"].a[id * d + j] + W["shape_emb.weight"].a[sh * d + j] + W["in_pos.weight"].a[i * d + j];
    });
    let h = x;
    for (let l = 0; l < this.cfg.enc_layers; l++) {
      const p = `enc.layers.${l}.`;
      let n = layerNorm(h, W[p + "norm1.weight"], W[p + "norm1.bias"]);
      addInPlace(h, this.mha(p + "self_attn.", n, n));
      n = layerNorm(h, W[p + "norm2.weight"], W[p + "norm2.bias"]);
      addInPlace(h, this.ff(p, n));
    }
    return h;
  }

  program(text, { maxLen = 110, constrain = true } = {}) {
    const W = this.W, d = this.d;
    const con = constrain ? new Constraint() : null;
    const toks = tokenize(text).slice(0, this.cfg.max_in);
    if (!toks.length) return "";
    const mem = this.encode(toks);
    const V = this.vout.length, unk = this.sout.get("<unk>");
    const out = [], embs = [];
    let prevId = this.sout.get("<s>"), prevCp = -1, lastCp = -1;
    const steps = Math.min(maxLen, this.cfg.max_out - 1);
    for (let step = 0; step < steps; step++) {
      const e = new Float32Array(d);
      if (prevCp >= 0) {
        const ci = W["copy_in.weight"];
        for (let j = 0; j < d; j++) { let s = 0; for (let t = 0; t < d; t++) s += mem.a[prevCp * d + t] * ci.a[j * d + t]; e[j] = s; }
      } else e.set(W["out_emb.weight"].a.subarray(prevId * d, prevId * d + d));
      for (let j = 0; j < d; j++) e[j] += W["out_pos.weight"].a[step * d + j];
      embs.push(e);
      const T = embs.length;
      let x = new Mat(T, d); embs.forEach((r, i) => x.a.set(r, i * d));
      for (let l = 0; l < this.cfg.dec_layers; l++) {
        const p = `dec.layers.${l}.`;
        let n = layerNorm(x, W[p + "norm1.weight"], W[p + "norm1.bias"]);
        addInPlace(x, this.mha(p + "self_attn.", n, n, true));
        n = layerNorm(x, W[p + "norm2.weight"], W[p + "norm2.bias"]);
        addInPlace(x, this.mha(p + "multihead_attn.", n, mem));
        n = layerNorm(x, W[p + "norm3.weight"], W[p + "norm3.bias"]);
        addInPlace(x, this.ff(p, n));
      }
      const last = new Mat(1, d, x.a.slice((T - 1) * d, T * d));
      const hl = layerNorm(last, W["norm.weight"], W["norm.bias"]);
      const gen = linear(hl, W["out_emb.weight"]).a;          // V
      const pq = linear(hl, W["ptr_q.weight"]).a;              // d
      const scores = new Float32Array(V + toks.length);
      scores.set(gen);
      for (let i = 0; i < toks.length; i++) {
        let s = 0; for (let t = 0; t < d; t++) s += mem.a[i * d + t] * pq[t];
        scores[V + i] = s / Math.sqrt(d);
      }
      if (con) {
        const cand = this.vout.concat(toks), mask = cand.map((w) => con.ok(w));
        if (mask.some(Boolean)) for (let i = 0; i < scores.length; i++) if (!mask[i]) scores[i] = -1e9;
      }
      let k = 0; for (let i = 1; i < scores.length; i++) if (scores[i] > scores[k]) k = i;
      let w, src = -1;
      if (k < V) { w = this.vout[k]; if (w === END) break; }
      else { w = toks[k - V]; src = k - V; }
      if (con) con.feed(w);
      out.push(w);
      prevId = this.sout.has(w) ? this.sout.get(w) : unk;
      if (this.dsl.has(w)) prevCp = -1;
      else prevCp = src >= 0 ? src : copyPos(toks, w, lastCp);
      if (prevCp >= 0) lastCp = prevCp;
    }
    return out.join(" ");
  }
}

function copyPos(toks, w, last) {
  const pos = []; toks.forEach((t, i) => { if (t === w) pos.push(i); });
  if (!pos.length) return -1;
  const after = pos.filter((i) => i > last);
  return after.length ? after[0] : pos[0];
}
