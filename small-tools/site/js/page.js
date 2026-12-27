// The page: one open tool, the shelf of tools, and what the assistant may do with them.
import { Desk } from "./desk.js";
import { Shelf } from "./shelf.js";
import { READY } from "./ready.js";
import { lesson } from "./language.js";
import { linkTo, toolAt } from "./link.js";

const $ = (id) => document.getElementById(id);
const titleOf = (text) => (text.match(/^\s*app (.+)$/m)?.[1] || "Tool").trim();
const clip = (words, most) => (words.length > most ? `${words.slice(0, most - 1).replace(/\s+\S*$/, "")}…` : words);
/** After the first step, only the lines that are new: thirty steps must fit in one answer. */
const changed = (before, words) => {
  if (!before.length) return { words };
  if (words.join("\n") === before.join("\n")) return { nothingChanged: true };
  const old = [...before];
  const fresh = words.filter((w) => { const at = old.indexOf(w); if (at >= 0) old.splice(at, 1); return at < 0; });
  return fresh.length ? { newWords: fresh } : { words };
};
const OURS = "Wib&Wob";

/** An app opened from a card lower down the page would open out of sight. */
function showDesk() {
  const box = $("desk").getBoundingClientRect();
  if (box.top < 0 || box.bottom > innerHeight) $("desk").scrollIntoView({ block: innerWidth < 900 ? "start" : "center" });
}

export class App {
  static page = null;

  static async start() {
    App.page = new App();
    await App.page.begin();
    return App.page;
  }

  constructor() {
    this.desk = new Desk($("desk"));
    this.shelf = new Shelf();
    this.tool = null;
    this.version = 0;
    this.showing = Promise.resolve();
    this.ready = new Promise((resolve) => { this.isReady = resolve; });
  }

  async begin() {
    this.drawReady();
    this.drawShelf();
    $("undo").onclick = () => this.undo();
    $("keep").onclick = () => this.keep();
    $("share").onclick = () => this.share();
    $("inside").onclick = () => { $("text").hidden = !$("text").hidden; $("inside").setAttribute("aria-expanded", String(!$("text").hidden)); };
    try { await this.desk.start(); } catch (error) {
      this.say("Apps cannot run in this browser. Try a newer one.");
      console.error("Desk failed", error);
      this.isReady(false);
      return;
    }
    this.isReady(true);
    const first = !this.asked;      // a card may have been pressed while the desk was loading
    if (!(await this.showLink()) && first) await this.show({ ...READY[0], from: OURS });
    addEventListener("hashchange", () => this.showLink());
    setInterval(() => this.follow(), 1500);
    addEventListener("pagehide", () => this.keepContents());
  }

  async showLink() {
    const sent = await toolAt(location.href);
    if (!sent) return false;
    return (await this.show({ ...sent, from: "a link" })).ok;
  }

  say(words) { $("said").textContent = words; }

  /** Open a tool. A tool that will not start leaves the last one where it was. */
  show(next) {
    this.asked = true;
    this.showing = this.showing.then(() => this.open(next), () => this.open(next));      // one at a time, or two cards pressed quickly open two windows
    return this.showing;
  }

  async open(next) {
    if (!(await this.ready)) return { ok: false, reason: "The desk is not running in this browser." };
    await this.keepContents();
    const before = this.tool;
    const shown = await this.desk.show(next.text, next.from === "you" ? OURS : next.from || OURS);
    if (!shown.ok) {
      if (before && !this.desk.open) await this.desk.show(before.text, OURS);
      if (next.from === "a link") this.say(`The app in that link does not work: ${shown.reason}`);
      return shown;
    }
    this.before = before;
    this.tool = { id: next.id || crypto.randomUUID(), wish: next.wish || "", from: next.from || OURS, text: next.text.trim(), title: titleOf(next.text), test: next.test || null };
    this.version++;
    this.draw(shown);
    this.say(next.from === "a link" ? `${this.tool.title} came in a link. It has not been tested, so try it first. It cannot open your files or go online.` : `${this.tool.title} is open.`);
    return shown;
  }

  /** For the assistant: write a tool, open it and press every button once. */
  async make({ text, wish }) {
    wish = clip(wish, 160);
    if (text.trim() === this.refused?.text) return { ok: false, reason: `This is the same text as last time, so it is refused again. Change this first: ${this.refused.reason}` };
    const id = this.tool?.from === "you" && this.tool.wish === wish ? this.tool.id : undefined;
    const shown = await this.show({ text, wish, from: "you", id });
    this.refused = shown.ok ? null : { text: text.trim(), reason: shown.reason };
    if (!shown.ok) return { ok: false, reason: `${shown.reason}. Mend that line and send the whole tool again.` };
    const { pressed, faults } = await this.desk.pressAll(this.tool.text, OURS);
    this.draw(await this.desk.look());
    this.say(faults.length ? `${this.tool.title} opened, with something to mend.` : `${this.tool.title} opened. Every button was pressed once and nothing broke.`);
    return { ok: true, title: this.tool.title, version: this.version, everyButtonPressed: pressed, faults, ...(await this.desk.look()) };
  }

  async getState() {
    await this.ready;
    if (!this.tool) return { open: false };
    const { title, wish, from, test } = this.tool;
    return { open: true, title, wish, madeBy: from === "you" ? "this visitor, with the assistant" : from, version: this.version, test, ...(await this.desk.look()), link: linkTo(this.tool, location.href) };
  }

  readText() { return this.tool ? { version: this.version, text: this.tool.text } : { ok: false, reason: "No tool is open." }; }
  lesson(kind) { return lesson(kind); }

  async use(steps) {
    if (!this.tool) return { ok: false, reason: "No tool is open." };
    const seen = [];
    let before = [];
    for (const step of steps) {
      const done = await this.desk.use(step);
      const now = await this.desk.look();
      await this.desk.ask("app_key", { id: this.desk.open, key: "esc" });      // a box the tool put up is read, then closed
      seen.push({ step: `${step.do} ${step.what || step.text || ""}`.trim(), ...(done.ok ? {} : { refused: done.reason }), ...changed(before, now.words), ...(now.trouble ? { trouble: now.trouble } : {}) });
      this.draw(now);
      before = now.words;
    }
    return { ok: true, seen, words: before, buttons: (await this.desk.look()).buttons };
  }

  async report({ works, tried, problem = "" }) {
    if (!this.tool) return { ok: false, reason: "No tool is open." };
    if (!works && !problem.trim()) return { ok: false, reason: "Say in problem what it showed and what it should have shown." };
    this.tool.test = { works, tried: clip(tried, 240), problem: clip(problem, 240) };
    await this.desk.show(this.tool.text, OURS);      // what the tester typed does not stay in it
    this.draw(await this.desk.look());
    return { ok: true, shown: true };
  }

  async undo() {
    if (!this.before) return { ok: false, reason: "There is nothing to go back to." };
    return this.show(this.before);
  }

  keep() {
    if (!this.tool) return { ok: false, reason: "No tool is open." };
    const kept = this.shelf.put({ id: this.tool.id, title: this.tool.title, wish: this.tool.wish, text: this.tool.text, test: this.tool.test });
    this.tool.kept = true;
    this.keepContents();
    this.drawShelf();
    this.say(kept ? `${this.tool.title} is saved in this browser.` : "This browser would not save it. Copy the link instead.");
    return { ok: kept };
  }

  /** Write what a kept tool holds back to the shelf, so it is there tomorrow. */
  async keepContents() {
    const tool = this.tool;
    if (!tool || !this.last || !this.shelf.tools.some((t) => t.id === tool.id)) return;
    tool.text = Shelf.withContents(tool.text, this.last);
    this.shelf.put({ id: tool.id, text: tool.text });
  }

  async share() {
    if (!this.tool) return;
    const link = linkTo(this.tool, location.href);
    try { await navigator.clipboard.writeText(link); this.say("Link copied. Anyone who opens it gets this app."); } catch { $("link").hidden = false; $("link").value = link; $("link").select(); this.say("Copy the link below. Anyone who opens it gets this app."); }
  }

  async remove() {
    if (!this.tool) return { ok: false, reason: "No tool is open." };
    const { title, id } = this.tool;
    this.shelf.drop(id);
    this.tool = null;
    this.drawShelf();
    await this.show({ ...READY[0], from: OURS });
    this.before = null;
    this.say(`${title} is deleted.`);
    return { ok: true, removed: title };
  }

  async follow() {
    if (document.hidden || !this.tool) return;
    const now = await this.desk.look();
    const same = JSON.stringify(now) === JSON.stringify(this.last);
    if (!same) { this.draw(now); this.keepContents(); }
  }

  // ---- what is seen beside the desk

  draw(now) {
    this.last = now;
    const { title, wish, test, from, text } = this.tool;
    $("name").textContent = title;
    $("wish").textContent = wish ? `${from === "you" ? "You asked for" : "What it is"}: ${wish}` : "";
    $("test").textContent = test ? (test.works ? `Tested by Wob, our second AI: it works. ${test.tried}` : `Tested by Wob, our second AI: something is wrong. ${test.problem}`) : from === OURS ? "This one is already made. Press its buttons to try it." : "";
    $("test").dataset.works = test ? String(test.works) : "";
    $("text").textContent = text;
    $("undo").disabled = !this.before;
    $("keep").disabled = from === "a link" ? false : this.shelf.tools.some((t) => t.id === this.tool.id);
    this.drawWords(now);
  }

  /** The tool as plain words and real buttons, for a screen reader or a keyboard. */
  drawWords(now) {
    $("words").textContent = now.words.join("\n");
    const labels = now.buttons.join("\n");
    if (this.labels === labels) return;
    this.labels = labels;
    const focused = [...$("presses").children].indexOf(document.activeElement);
    $("presses").replaceChildren(...now.buttons.map((what) => {
      const b = document.createElement("button");
      b.type = "button";
      b.textContent = what;
      b.onclick = async () => { await this.desk.use({ do: "press", what }); this.draw(await this.desk.look()); };
      return b;
    }));
    if (focused >= 0) $("presses").children[focused]?.focus();
  }

  drawReady() {
    $("ready").replaceChildren(...READY.map((r) => this.card(titleOf(r.text), r.wish, () => this.show({ ...r, from: OURS }))));
  }

  drawShelf() {
    $("yours").hidden = !this.shelf.tools.length;
    $("shelf").replaceChildren(...this.shelf.tools.map((t) => this.card(t.title, t.wish, () => this.show({ ...t, from: "you" }))));
  }

  card(title, wish, open) {
    const li = document.createElement("li");
    const b = document.createElement("button");
    b.type = "button";
    const name = document.createElement("b");
    name.textContent = title;
    const says = document.createElement("span");
    says.textContent = wish;
    b.append(name, says);
    b.onclick = () => { open(); showDesk(); };
    li.append(b);
    return li;
  }
}

/** An example goes into the box, for the visitor to change or send. */
function offerExamples() {
  for (const b of document.querySelectorAll(".try")) b.onclick = () => {
    const box = document.querySelector('#agent-app [placeholder^="Type"]');
    if (!box) return;
    Object.getOwnPropertyDescriptor(Object.getPrototypeOf(box), "value").set.call(box, b.textContent);
    box.dispatchEvent(new Event("input", { bubbles: true }));
    box.focus();
  };
}

if (typeof document !== "undefined" && $("desk")) { offerExamples(); App.start(); }
