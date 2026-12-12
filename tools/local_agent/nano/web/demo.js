// The demo page's panel: a request box, the nano model (nano.js), and an executor that runs the model's
// program on the WibWob-DOS desk in the same page. A port of dsl.py's Executor onto the app's IPC commands,
// which the page reaches through Module.wwdosIpcIn / Module.wwdosIpcOut (wwdos_app.cpp, idle()).
// Inlined by build_demo.py together with nano.js (its `export`s removed), fonts.json and the model files.

const DEFAULT_SIZE = { text_editor: [60, 16] };
const artUsed = new Set();   // artworks shown lately, so a block does not repeat one
const content = new Map();   // window id -> editor text the page has sent (the app does not report it)

// ---------------- IPC ----------------
const pending = [];
function ipc(name, args = {}) {
  const M = window.wwdosModule;
  const line = "cmd:" + name + Object.entries(args).map(([k, v]) => " " + k + "=" + encodeURIComponent(String(v))).join("");
  return new Promise((resolve) => {
    pending.push(resolve);
    (M.wwdosIpcIn = M.wwdosIpcIn || []).push(line);
    if (M.wwdosWake) M.wwdosWake();
  });
}
function installReplies() {
  window.wwdosModule.wwdosIpcOut = (line, reply) => { const r = pending.shift(); if (r) r(reply.trim()); };
}
function jsonOr(reply) { try { return JSON.parse(reply); } catch { return null; } }

class ProgramError extends Error {}

// ---------------- the program language (dsl.py) ----------------
function splitStatements(toks) {
  const out = []; let cur = [], inStr = false;
  for (const t of toks) {
    if (t === '"') inStr = !inStr;
    if (t === ";" && !inStr) { if (cur.length) out.push(cur); cur = []; } else cur.push(t);
  }
  if (inStr) throw new ProgramError("unclosed string");
  if (cur.length) out.push(cur);
  return out;
}
function readString(toks, i) {
  if (toks[i] !== '"') throw new ProgramError("expected string at " + toks.slice(i, i + 3).join(" "));
  const j = toks.indexOf('"', i + 1);
  const lines = []; let cur = [];
  for (const w of toks.slice(i + 1, j)) { if (w === "/") { lines.push(cur.join(" ")); cur = []; } else cur.push(w); }
  lines.push(cur.join(" "));
  return [lines.join("\n"), j + 1];
}
function detok(s) {
  for (const p of [" ,", " .", " !", " ?", " :", " ;", " '", "' "]) s = s.split(p).join(p === "' " ? "'" : p.trim());
  return s;
}
const overlaps = (a, b) => a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;

class Executor {
  constructor() { this.vars = {}; this.log = []; }
  async state() {
    const s = jsonOr(await ipc("get_state")) || {};
    return s;
  }
  async area() {
    const s = jsonOr(await ipc("get_canvas_size")) || {};
    return [s.width || 80, (s.height || 25) - 1];
  }
  async wins() {
    const s = await this.state();
    return (s.windows || []).slice().sort((a, b) => (a.z || 0) - (b.z || 0));
  }
  async rectOf(id) {
    const w = (await this.wins()).find((x) => x.id === id);
    if (!w) throw new ProgramError(`window ${id} is gone`);
    return { x: w.x, y: w.y, w: w.w, h: w.h };
  }
  async select(t, i) {
    const tok = t[i];
    if (tok && tok.startsWith("$")) {
      if (!(tok in this.vars)) throw new ProgramError(`${tok} was never opened or found`);
      return [[this.vars[tok]], i + 1];
    }
    if (tok !== "[") throw new ProgramError("expected selector at " + t.slice(i, i + 3).join(" "));
    let j = i + 1; const kind = t[j], ws = await this.wins(); let ids;
    if (kind === "type") { const typ = t[j + 1]; j += 2; ids = ws.filter((w) => w.type === typ).map((w) => w.id); }
    else if (kind === "title") {
      let s; [s, j] = readString(t, j + 1);
      ids = ws.filter((w) => (w.title || "").trim().toLowerCase() === detok(s).trim().toLowerCase()).map((w) => w.id);
    } else if (kind === "front" || kind === "only") { ids = ws.length ? [ws[0].id] : []; j++; }
    else if (kind === "all") { ids = ws.map((w) => w.id); j++; }
    else if (kind === "text") { ids = ws.filter((w) => w.type === "text_editor" && (content.get(w.id) || "").trim()).map((w) => w.id); j++; }
    else if (kind === "narrower" || kind === "wider") {
      const n = +t[j + 1]; j += 2;
      ids = ws.filter((w) => (kind === "narrower" ? w.w < n : w.w > n)).map((w) => w.id);
    } else throw new ProgramError("unknown selector " + kind);
    if (t[j] !== "]") throw new ProgramError("selector not closed");
    return [ids, j + 1];
  }
  async one(t, i) {
    const [ids, j] = await this.select(t, i);
    if (!ids.length) throw new ProgramError("no window matches " + t.slice(i, j).join(" "));
    return [ids[0], j];
  }
  async needEditor(id) {
    const w = (await this.wins()).find((x) => x.id === id);
    if (!w || w.type !== "text_editor") throw new ProgramError(`${id} is not a text editor`);
  }
  async regionRect(region) {
    const [W, H] = await this.area(), hw = W >> 1, hh = H >> 1;
    return { left: [0, 0, hw, H], right: [hw, 0, W - hw, H], top: [0, 0, W, hh], bottom: [0, hh, W, H - hh],
      topleft: [0, 0, hw, hh], topright: [hw, 0, W - hw, hh], bottomleft: [0, hh, hw, H - hh],
      bottomright: [hw, hh, W - hw, H - hh], center: [0, 0, W, H], full: [0, 0, W, H] }[region]
      .reduce((o, v, k) => (o["xywh"[k]] = v, o), {});
  }
  async move(id, r) {
    await ipc("move_window", { id, x: r.x, y: r.y });
    await ipc("resize_window", { id, width: r.w, height: r.h });
  }
  async freeSlot(w, h) {
    const [W, H] = await this.area(), taken = (await this.wins()).map((x) => ({ x: x.x, y: x.y, w: x.w, h: x.h }));
    for (let [ww, hh] of [[w, h], [(w * 2 / 3) | 0, (h * 2 / 3) | 0], [w >> 1, h >> 1], [24, 8]]) {
      ww = Math.min(ww, W); hh = Math.min(hh, H);
      for (let y = 0; y <= H - hh; y++)
        for (let x = 0; x <= W - ww; x += 2) {
          const r = { x, y, w: ww, h: hh };
          if (!taken.some((t) => overlaps(r, t))) return r;
        }
    }
    return { x: 0, y: 0, w: Math.min(w, W), h: Math.min(h, H) };
  }
  async layout(rowsIn, area) {
    const rows = rowsIn.filter((r) => r.length);
    if (!rows.length) throw new ProgramError("empty layout");
    const rh = Math.floor(area.h / rows.length);
    for (let ri = 0; ri < rows.length; ri++) {
      const row = rows[ri], y = area.y + ri * rh, h = ri < rows.length - 1 ? rh : area.h - ri * rh;
      const cw = Math.floor(area.w / row.length);
      for (let ci = 0; ci < row.length; ci++) {
        const x = area.x + ci * cw, w = ci < row.length - 1 ? cw : area.w - ci * cw;
        await this.move(row[ci], { x, y, w, h });
      }
    }
  }
  async sendText(id, text, mode) {
    const old = content.get(id) || "";
    content.set(id, mode === "append" ? old + text : text);
    const r = await ipc("send_text", { id, content: text, mode });
    if (r.startsWith("err")) throw new ProgramError(r);
  }
  // An artwork as a text editor holding the drawing: a Wib&Wob primer, or a jgs piece titled "<name> (jgs)" with
  // Joan G. Stark's signature kept in the drawing. pictures.js picks it; art.js (NANO_ART) holds the drawings.
  async openArt(words, primerOnly) {
    const pk = window.NanoArt && window.NanoArt.picker(primerOnly);
    if (!pk) throw new ProgramError("no artworks loaded");
    artUsed.size > 200 && artUsed.clear();
    const e = pk.pick(words, artUsed); artUsed.add(e.id);
    const r = await this.freeSlot(e.w + 2, e.h + 2);
    const title = e.kind === "jgs" ? e.title + " (jgs)" : e.name;
    const res = jsonOr(await ipc("create_window", { type: "text_editor", title, ...r }));
    if (!res || !res.id) throw new ProgramError("could not open " + title);
    await this.sendText(res.id, e.art, "replace");
    return res.id;
  }
  async run(toks) { for (const st of splitStatements(toks)) { await this.step(st); this.log.push(st.join(" ")); } }
  async step(t) {
    // "write CAT in big letters" with no editor open: open one for it instead of failing
    if (/^(write|replace|figlet)$/.test(t[0]) && t.slice(1, 5).join(" ") === "[ type text_editor ]" &&
        !(await this.select(t, 1))[0].length) await this.step(["open", "$h", "text_editor"]);
    const op = t[0];
    if (op === "open") {
      const v = t[1], typ = t[2], args = { type: typ }, rest = t.slice(3);
      if (rest[0] === "title") args.title = detok(readString(rest, 1)[0]);
      const [w, h] = DEFAULT_SIZE[typ] || [50, 16], r = await this.freeSlot(w, h);
      Object.assign(args, r);
      const res = jsonOr(await ipc("create_window", args));
      if (!res || !res.id) throw new ProgramError("could not open " + typ);
      this.vars[v] = res.id;
    } else if (op === "picture" || op === "primer") {
      this.vars[t[1]] = await this.openArt(detok(readString(t, 2)[0]), op === "primer");
    } else if (op === "find") {
      const [ids] = await this.select(t, 2);
      if (!ids.length) throw new ProgramError("find: nothing matches " + t.slice(2).join(" "));
      this.vars[t[1]] = ids[0];
    } else if (op === "write" || op === "replace") {
      const [id, j] = await this.one(t, 1); await this.needEditor(id);
      await this.sendText(id, detok(readString(t, j)[0]), op === "write" ? "append" : "replace");
    } else if (op === "figlet") {
      const [id, j0] = await this.one(t, 1); await this.needEditor(id);
      const [s, j] = readString(t, j0);
      const art = figlet(s, t[j] || "standard");
      // widen the editor to the art (up to the desk width) so long words do not wrap
      const need = Math.max(...art.split("\n").map((l) => l.length)) + 4;
      const st = jsonOr(await ipc("get_state")) || {}, cv = jsonOr(await ipc("get_canvas_size")) || {};
      const w = (st.windows || []).find((x) => x.id === id);
      if (w && need > w.w) {
        const nw = Math.min(need, cv.width || need), nx = Math.min(w.x, Math.max(0, (cv.width || nw) - nw));
        await ipc("move_window", { id, x: nx, y: w.y });
        await ipc("resize_window", { id, width: nw, height: w.h });
      }
      await this.sendText(id, art + "\n", "append");
    } else if (op === "reverse") {
      const [id] = await this.one(t, 1);
      const lines = (content.get(id) || "").split("\n").filter((l) => l.trim());
      await this.sendText(id, lines.reverse().join("\n"), "replace");
    } else if (op === "copy") {
      const [src, j] = await this.one(t, 1), [dst] = await this.one(t, j);
      await this.sendText(dst, content.get(src) || "", "replace");
    } else if (op === "close") {
      const [ids] = await this.select(t, 1);
      for (const id of ids) { await ipc("close_window", { id }); content.delete(id); }
    } else if (op === "keep") {
      const [ids] = await this.select(t, 1);
      for (const w of await this.wins()) if (!ids.includes(w.id)) { await ipc("close_window", { id: w.id }); content.delete(w.id); }
    } else if (op === "focus") {
      const [id] = await this.one(t, 1); await ipc("focus_window", { id });
    } else if (op === "tile" || op === "cascade") {
      await ipc(op);
    } else if (op === "layout") {
      let j = 1, area = await this.regionRect("full");
      if (t[j] === "in") { area = await this.regionRect(t[j + 1]); j += 2; }
      const rows = []; let cur = []; const seen = new Set();
      while (j < t.length) {
        if (t[j] === "|") { rows.push(cur); cur = []; j++; continue; }
        let ids; [ids, j] = await this.select(t, j);
        for (const id of ids) if (!seen.has(id)) { cur.push(id); seen.add(id); }
      }
      rows.push(cur);
      await this.layout(rows, area);
    } else if (op === "fill" || op === "put") {
      const [ids, j] = await this.select(t, 1), regName = t[j], reg = await this.regionRect(regName);
      for (const id of ids) {
        if (op === "fill") { await this.move(id, reg); continue; }
        const r = await this.rectOf(id), w = Math.min(r.w, reg.w), h = Math.min(r.h, reg.h);
        let x = ["left", "topleft", "bottomleft"].includes(regName) ? reg.x : reg.x + reg.w - w;
        let y = ["top", "topleft", "topright"].includes(regName) ? reg.y : reg.y + reg.h - h;
        if (regName === "center" || regName === "full") { x = reg.x + ((reg.w - w) >> 1); y = reg.y + ((reg.h - h) >> 1); }
        if (regName === "left" || regName === "right") y = r.y + h <= reg.y + reg.h ? r.y : reg.y;
        if (regName === "top" || regName === "bottom") x = r.x + w <= reg.x + reg.w ? r.x : reg.x;
        await this.move(id, { x, y, w, h });
      }
    } else if (op === "size" || op === "move") {
      const [ids, j] = await this.select(t, 1), a = t[j], b = t[j + 1], [W, H] = await this.area();
      for (const id of ids) {
        const r = await this.rectOf(id);
        if (op === "size") {
          r.w = a === "=" ? r.w : Math.min(+a, W); r.h = b === "=" ? r.h : Math.min(+b, H);
          r.x = Math.min(r.x, W - r.w); r.y = Math.min(r.y, H - r.h);
        } else { r.x = a === "=" ? r.x : +a; r.y = b === "=" ? r.y : +b; }
        await this.move(id, r);
      }
    } else throw new ProgramError("unknown statement " + op);
  }
}

async function runProgram(program) {
  const ex = new Executor();
  try { await ex.run(program.replace(/;/g, " ; ").split(/\s+/).filter(Boolean)); return [true, "ok"]; }
  catch (e) { return [false, `${e.message} (after ${ex.log.length} statements)`]; }
}

// ---------------- FIGlet (fonts.json: printable ASCII of 16 fonts; letters kerned, no smushing) ----------------
function figlet(text, fontName) {
  const F = window.WWDEMO_FONTS[fontName] || window.WWDEMO_FONTS.standard, H = F.h;
  let rows = Array(H).fill("");
  for (const ch of text) {
    const c = ch.charCodeAt(0);
    const g = c >= 32 && c < 127 ? F.g[c - 32] : F.g[0];
    const gw = Math.max(...g.map((l) => l.length));
    const glyph = g.map((l) => l.padEnd(gw));
    // kerning: slide the glyph left while every row keeps a space between ink
    let shift = gw;
    for (let r = 0; r < H; r++) {
      const trail = rows[r].length - rows[r].trimEnd().length, lead = glyph[r].length - glyph[r].trimStart().length;
      shift = Math.min(shift, trail + lead);
    }
    const width = Math.max(...rows.map((l) => l.length));
    rows = rows.map((l) => l.padEnd(width));
    shift = Math.min(shift, width);
    rows = rows.map((l, r) => {
      const keep = l.slice(0, l.length - shift), over = l.slice(l.length - shift);
      let merged = "";
      for (let i = 0; i < glyph[r].length; i++) {
        const a = i < over.length ? over[i] : " ", b = glyph[r][i];
        merged += b !== " " ? b : a;
      }
      return keep + merged;
    });
  }
  return rows.map((l) => l.replace(/ /g, " ").trimEnd()).join("\n");
}

// ---------------- panel ----------------
const EXAMPLES = [
  "open a cube window and a gradient window",
  "open text editor, type HELLO big FIGlet",
  "open a life window and a text editor, write 'alive' in the editor, then make the life window active",
  "make a 2 by 3 grid of six gradient windows, none overlapping",
  "open two text editors side by side, type 'wib' in the left one and 'wob' in the right one",
  "close all windows",
  "tile the windows",
  "open an orbit window on the left half of the screen",
];
const models = {};
async function getModel(name) {
  if (!models[name]) models[name] = await Nano.fromBytes(Uint8Array.from(atob(window.WWDEMO_MODELS[name]), (c) => c.charCodeAt(0)));
  return models[name];
}
const $ = (id) => document.getElementById(id);
function logLine(cls, text) {
  const d = document.createElement("div"); d.className = cls; d.textContent = text;
  $("dlog").appendChild(d); $("dlog").scrollTop = $("dlog").scrollHeight;
}
let busy = false;
async function submit(text) {
  text = text.trim(); if (!text || busy) return;
  busy = true; $("dgo").disabled = true;
  const name = $("dmodel").value;
  logLine("you", "> " + text);
  try {
    const m = await getModel(name), t0 = performance.now();
    await new Promise((r) => setTimeout(r, 0));
    const prog = m.program(text), ms = performance.now() - t0;
    logLine("prog", prog + `   (${ms.toFixed(0)} ms)`);
    const [ok, why] = await runProgram(prog);
    if (!ok) logLine("err", "! " + why);
  } catch (e) { logLine("err", "! " + e.message); }
  busy = false; $("dgo").disabled = false; $("din").focus();
}
function setupPanel() {
  const ex = $("dex");
  for (const e of EXAMPLES) {
    const b = document.createElement("button"); b.textContent = e;
    b.onclick = () => { $("din").value = e; submit(e); };
    ex.appendChild(b);
  }
  $("dform").onsubmit = (e) => { e.preventDefault(); const v = $("din").value; submit(v); $("din").select(); };
  for (const [name, b64] of Object.entries(window.WWDEMO_MODELS)) {
    const o = document.createElement("option"); o.value = name;
    o.textContent = `${name} (${Math.round(b64.length * 3 / 4 / 1024)} KB)`; $("dmodel").appendChild(o);
  }
}
(function waitForApp() {
  const M = window.wwdosModule;
  if (!M) return setTimeout(waitForApp, 50);
  installReplies();
  setupPanel();
  setupChain();
  const tab = (chain) => { $("tab1").classList.toggle("on", !chain); $("tab2").classList.toggle("on", chain);
    $("dex").hidden = chain; $("dchain").hidden = !chain; };
  $("tab1").onclick = () => tab(false); $("tab2").onclick = () => tab(true);
  $("din").focus();
})();
