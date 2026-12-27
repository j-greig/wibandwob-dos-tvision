// The visitor's own tools. They stay in this browser, with what is in them.
const KEY = "small-tools/shelf";

export class Shelf {
  constructor(store = globalThis.localStorage) {
    this.store = store;
    try { this.tools = JSON.parse(store.getItem(KEY)) || []; } catch { this.tools = []; }
    if (!Array.isArray(this.tools)) this.tools = [];
  }

  save() { try { this.store.setItem(KEY, JSON.stringify(this.tools.slice(0, 40))); return true; } catch { return false; } }

  put(tool) {
    const at = this.tools.findIndex((t) => t.id === tool.id);
    if (at < 0) this.tools.unshift(tool); else this.tools[at] = { ...this.tools[at], ...tool };
    return this.save();
  }

  drop(id) { this.tools = this.tools.filter((t) => t.id !== id); return this.save(); }

  /** The tool's text with what it holds now written in as its starting values. */
  static withContents(text, { values = {}, lists = {} }) {
    const quote = (s) => `"${String(s).replace(/\\/g, "\\\\").replace(/"/g, '\\"')}"`;
    return text.split("\n").map((line) => {
      const keep = line.match(/^(\s*keep\s+(\w+)\s*=\s*)/);
      if (keep && keep[2] in values) { const v = values[keep[2]]; return keep[1] + (/^-?\d+(\.\d+)?$/.test(v) ? v : quote(v)); }
      const list = line.match(/^(\s*list\s+(\w+))\s*(=|$)/);
      if (list && lists[list[2]]) return list[1] + (lists[list[2]].length ? ` = ${lists[list[2]].map(quote).join(", ")}` : "");
      return line;
    }).join("\n");
  }
}
