// Films the real sites being used, for the entry's video. Pictures go to a folder with the time of each and named marks.
// Usage: node tests/film.mjs tools|ready|club FOLDER
import { mkdirSync, writeFileSync } from "node:fs";
import { browser, ask } from "./browser.mjs";

const [scene, out] = process.argv.slice(2);
const SITE = process.env.SITE || "https://smalltools.wibandwob.com/";
const CLUB = process.env.CLUB || "https://walkers.wibandwob.com/";
mkdirSync(out, { recursive: true });
const b = await browser();
const context = await b.newContext({ viewport: { width: 1280, height: 720 }, deviceScaleFactor: 1.5 });
// A pointer that shows in the pictures: a headless browser draws none.
await context.addInitScript(() => {
  if (window !== top) return;
  addEventListener("DOMContentLoaded", () => {
    const p = document.createElement("div");
    p.id = "film-pointer";
    p.style.cssText = "position:fixed;left:900px;top:600px;z-index:99999;pointer-events:none;width:0;height:0;border:11px solid transparent;border-left-color:#000;border-top-color:#000;filter:drop-shadow(0 0 1px #fff)";
    document.body.append(p);
  });
});
const page = await context.newPage();
const start = Date.now(), frames = [], marks = {};
let rolling = true, at = { x: 900, y: 600 };
const mark = (name) => { marks[name] = (Date.now() - start) / 1000; console.log(name, marks[name].toFixed(1)); };
const pause = (ms) => page.waitForTimeout(ms);
const roll = (async () => {
  while (rolling) {
    const t = (Date.now() - start) / 1000;
    const jpg = await page.screenshot({ type: "jpeg", quality: 92 }).catch(() => null);
    if (jpg) { const name = `${String(frames.length).padStart(5, "0")}.jpg`; writeFileSync(`${out}/${name}`, jpg); frames.push([name, t]); }
    await new Promise((r) => setTimeout(r, 20));
  }
})();

/** Moves the pointer there as a hand would, then presses. */
async function press(target) {
  const box = await target.boundingBox();
  const to = { x: box.x + box.width / 2, y: box.y + box.height / 2 }, from = at;
  for (let i = 1; i <= 12; i++) {
    const k = i / 12, e = k * k * (3 - 2 * k);
    at = { x: from.x + (to.x - from.x) * e, y: from.y + (to.y - from.y) * e };
    await page.evaluate(({ x, y }) => { const p = document.getElementById("film-pointer"); if (p) { p.style.left = `${x}px`; p.style.top = `${y}px`; } }, at);
    await page.mouse.move(at.x, at.y);
    await pause(35);
  }
  await page.mouse.click(at.x, at.y);
}
/** A place in the open app, in cells from its corner. */
const cell = async (x, y) => {
  const box = await page.evaluate(async ([x, y]) => {
    const { desk } = (await import("/js/page.js")).App.page;
    const at = await desk.ask("describe", { id: desk.open }), frame = desk.frame.getBoundingClientRect();
    const w = frame.width / desk.cols, h = frame.height / desk.rows;
    return { x: frame.x + (at.x + x + 0.5) * w, y: frame.y + (at.y + y + 0.5) * h, width: 0, height: 0 };
  }, [x, y]);
  return { boundingBox: async () => box };
};
const bench = (id) => page.evaluate((i) => document.getElementById(i).textContent, id);
const until = (id, pattern, ms) => page.waitForFunction(([i, p]) => new RegExp(p, "i").test(document.getElementById(i).textContent), [id, pattern], { timeout: ms }).then(() => true, () => false);
const ready = () => until("assistant-status", "connected", 40000);

async function wish(words) {
  const box = page.locator('#agent-app [placeholder^="Type"]').first();
  await press(box);
  await box.pressSequentially(words, { delay: 55 });
  await pause(500);
  mark("asked");
  await box.press("Enter");
}

const scenes = {
  async tools() {
    await page.goto(SITE); await ready(); await pause(1500); mark("open");
    const before = await bench("name");
    await wish("A sign-up sheet for our walk with 12 places");
    await page.waitForFunction((n) => document.getElementById("name").textContent !== n, before, { timeout: 85000 }); mark("built");
    const said = await until("test", "Wob.*it works", 85000); mark(said ? "tested" : "not tested");
    console.log(await bench("test")); await pause(4000); mark("use");
    for (const person of [["Priya", "0141 555"], ["Tom", "0177 555"], ["Mo", "0161 555"]]) {
      for (const [row, words] of person.entries()) { await press(await cell(12, 2 + row)); await pause(150); await page.keyboard.type(words, { delay: 70 }); }
      await press(await cell(6, 4)); await pause(700);
    }
    console.log(await bench("words")); mark("used"); await pause(1000);
    await press(page.locator("#keep")); await pause(1500); await press(page.locator("#share")); await pause(3000); mark("end");
  },
  async ready() {
    await page.goto(SITE); await ready(); mark("open");
    const cards = page.locator("#ready button");
    console.log(await cards.count());
    await page.locator("#ready").scrollIntoViewIfNeeded(); await pause(1500);
    for (let i = 0; i < Math.min(6, await cards.count()); i++) { await cards.nth(i).scrollIntoViewIfNeeded(); await press(cards.nth(i)); await pause(2800); mark(`card ${i}`); }
  },
  async club() {
    await page.goto(CLUB); await ready(); await pause(1500); mark("open");
    await page.locator("#agent-app").scrollIntoViewIfNeeded();
    await wish("Make a sign-up sheet for the river walk");
    const yes = page.getByRole("button", { name: "Allow", exact: true });
    await yes.waitFor({ timeout: 45000 }); mark("card"); await pause(3000); await press(yes); mark("allowed");
    const link = await page.waitForFunction(() => document.querySelector('[data-ns-slot="chat"]').innerText.match(/https?:\S+#t=\w{10}/)?.[0], null, { timeout: 90000 }).then((h) => h.jsonValue());
    mark("link"); await pause(3500); await page.goto(link); await until("said", "came in a link", 45000); mark("opened"); await pause(5000); mark("end");
  },
};
let fault;
try { await scenes[scene](); } catch (e) { fault = e.message.slice(0, 300); }
rolling = false; await roll;
writeFileSync(`${out}/times.json`, JSON.stringify({ frames, marks, end: (Date.now() - start) / 1000, fault }));
console.log(frames.length, "pictures", fault || "ok");
await b.close();
