// The desk: a WibWob-DOS desktop in a sandboxed frame. It holds the open tool and checks its text.
// Nothing in a tool can reach this page, the network or a file: its language has no words for it.
import "../desk/wibwob-embed.js";
import { slip } from "./slips.js";

const here = new URL("../desk/", import.meta.url).href;
const LIMIT = 12000;
const plainLabel = (words, doing) => (doing === "type" ? words.replace(/:$/, "") : words);
export const TALLEST = 22;    // rows of the desk that every screen has

export class Desk {
  constructor(place) { this.place = place; this.open = null; this.count = 0; this.queue = Promise.resolve(); }

  /** How many cells fit, and how large a cell is. The desk draws a cell in whole dots of the screen; drawn is the largest it can draw, and it is enlarged from there. */
  static size(width, height, dots = devicePixelRatio || 1) {
    const cell = [16, 12, 10, 8].find((c) => width / c >= 43 && height / (2 * c) >= TALLEST) || Math.min(8, Math.floor((width / 43) * 4) / 4);
    const whole = Math.floor((cell * dots) / 8 + 0.001);
    const drawn = cell < 8 || whole < 1 ? cell : (whole * 8) / dots + (Number.isInteger((whole * 8) / dots) ? 0 : 0.03);      // a hair over, or rounding costs a whole dot
    return { cell, drawn, cols: Math.max(43, Math.floor(width / cell)), rows: Math.max(TALLEST, Math.floor(height / (cell * 2))) };
  }

  async start() {
    const box = this.place.getBoundingClientRect();
    const { cell, drawn, cols, rows } = Desk.size(box.width, box.height);
    Object.assign(this, { cols, rows });
    const stretch = cell / drawn;
    this.frame = window.WibwobEmbed.create({ src: `${here}desk.html`, label: "The desk, where the tool runs", cols, rows, cell: drawn, bars: "off", autoplay: "", boot: { empty: true, files: {}, commands: [] } });
    const ready = new Promise((resolve, reject) => {
      this.frame.addEventListener("ready", resolve, { once: true });
      this.frame.addEventListener("error", (e) => reject(new Error(e.detail?.message || "The desk did not start.")), { once: true });
    });
    this.frame.setAttribute("press", "");     // a tool answers the first click
    this.frame.setAttribute("keep", "");      // it runs while the visitor is reading the chat below or above it
    if (stretch > 1) this.frame.style.transform = `scale(${stretch})`;
    this.place.append(this.frame);
    await ready;
    await this.ask("desktop_gallery", { on: "true" });     // the whole screen is desk: no menu bar
  }

  /** One command at a time, in order. Answers are JSON, or text that starts with "err ". */
  ask(name, args = {}) {
    const run = this.queue.then(async () => {
      const said = String(await this.frame.command(name, args));
      if (said.startsWith("err")) return { ok: false, reason: said.replace(/^err:? ?/, "") };
      try { return { ok: true, ...JSON.parse(said) }; } catch { return { ok: true, said }; }
    });
    this.queue = run.catch(() => {});
    return run;
  }

  /** What a text may not do here, before the desk's own checker reads it. */
  static refuse(text) {
    if (typeof text !== "string" || !text.trim()) return "The tool has no text.";
    if (text.length > LIMIT) return "The tool is too long. Keep it under 100 lines.";
    if (!/^app \S/.test(text.trim())) return "The first line must be: app NAME";
    if (/^\s*can\s+(?!sound\s*$)/m.test(text)) return "A tool here may only have: can sound";
    if (/(^|[:;]|\bdo\b)\s*run\s/m.test(text)) return "A tool here may not use run.";
    const found = slip(text);
    return found ? `line ${found.line}: ${found.reason}` : "";
  }

  async show(text, from) {
    const no = Desk.refuse(text);
    if (no) return { ok: false, reason: no };
    const put = await this.ask("app_write", { text: text.trim(), from, called: `tool-${++this.count}` });      // a new name each time, so nothing typed before is in it
    if (!put.ok) return put;
    if (this.open) await this.ask("close_window", { id: this.open });
    this.open = null;
    const opened = await this.ask("open_app", { called: put.called, x: 0, y: 0 });
    if (!opened.ok) return opened;
    this.open = opened.id;
    await this.centre();
    return { ok: true, called: put.called, ...(await this.look()) };
  }

  async centre() {
    const w = await this.ask("describe", { id: this.open });
    if (!w.ok) return;
    this.tall = w.h;
    await this.ask("move_window", { id: this.open, x: Math.max(0, Math.floor((this.cols - w.w) / 2)), y: Math.max(0, Math.floor((this.rows - w.h) / 3)) });
  }

  /** The tool as words: what it shows, its buttons and what it holds. */
  async look() {
    if (!this.open) return { words: [], buttons: [], values: {}, lists: {}, trouble: "" };
    const id = this.open;
    const [seen, held] = [await this.ask("window_text", { id }), await this.ask("app_state", { id })];
    if (this.open !== id) return this.look();      // another tool was opened while this one was read
    if (!seen.ok || !held.ok) { this.open = null; return { words: [], buttons: [], values: {}, lists: {}, trouble: "" }; }
    const { said, ...values } = held.values;
    const lines = seen.lines.map((l) => l.trim()).filter(Boolean);
    const trouble = [held.trouble, held.cut && `Cut off: ${held.cut}`, held.hidden_rows > 0 && `${held.hidden_rows} rows do not fit`, this.tall > TALLEST && `It is ${this.tall} rows tall and only ${TALLEST} fit: put buttons side by side or leave something out`].filter(Boolean).join(". ");
    return {
      words: lines.filter((l) => !/^\[.*\]$/.test(l)),
      buttons: lines.filter((l) => /^\[.*\]$/.test(l)).map((l) => l.slice(1, -1).replace(/^▸?\s*/, "")),
      values, lists: held.lists, trouble,
    };
  }

  /** Press every button once and note what goes wrong. The tool is opened fresh afterwards. */
  async pressAll(text, from) {
    const first = await this.look();
    const pressed = [], faults = first.trouble ? [first.trouble] : [];
    for (let i = 0; i < Math.min(first.buttons.length, 14); i++) {
      const now = await this.look();                       // a label may have changed: "Start" is "Pause"
      const what = now.buttons.length === first.buttons.length ? now.buttons[i] : first.buttons[i];
      if (!now.buttons.includes(what)) continue;
      const done = await this.ask("app_press", { id: this.open, what });
      await this.ask("app_key", { id: this.open, key: "esc" });     // closes a box that a tool put up
      pressed.push(what);
      const after = done.ok ? (await this.look()).trouble : done.reason;
      if (after && !faults.includes(after)) faults.push(`${what}: ${after}`);
    }
    await this.show(text, from);
    return { pressed, faults };
  }

  /** Let the desk's own clock run: a minute of a tool's time takes four seconds. */
  async wait(seconds) {
    const pace = 16;
    await this.ask("desk_clock", { rate: pace });
    await new Promise((r) => setTimeout(r, (seconds * 1000) / pace));
    await this.ask("desk_clock", { rate: 1 });
    return { ok: true };
  }

  async use(given) {
    // A field shows as "Name:" and a chosen button as "▸ Join"; its label is without them.
    const bare = String(given.what || "").replace(/^[\s\[▸►]+|[\s\]]+$/g, "");
    const step = { ...given, what: plainLabel(bare, given.do) };
    if (step.do === "press") return this.ask("app_press", { id: this.open, what: step.what });
    if (step.do === "type") return this.ask("app_fill", { id: this.open, what: step.what, text: step.text || "" });
    if (step.do === "wait") return this.wait(Math.min(120, Math.max(1, Number(step.text) || 1)));
    return { ok: false, reason: "do is press, type or wait." };
  }
}
