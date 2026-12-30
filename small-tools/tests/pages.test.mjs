// Both sites in a browser, with the scripted model. Start `npm run dev` first.
import test from "node:test";
import assert from "node:assert/strict";
import { browser, ask, read } from "./browser.mjs";

const TOOLS = "http://localhost:8787/";
const CLUB = "http://127.0.0.1:8787/";
const said = (page, words) => page.waitForFunction((w) => document.getElementById("said").textContent.includes(w), words, { timeout: 40000 });

test("both sites", { timeout: 110000 }, async (t) => {
  const b = await browser();
  t.after(() => b.close());

  const ready = t.test("every ready tool opens, fits a phone, and has no fault when each button is pressed", async () => {
    const page = await b.newPage({ viewport: { width: 390, height: 844 } });
    await page.goto(TOOLS);
    await said(page, "is open");
    const faults = await page.evaluate(async () => {
      const [{ App }, { READY, MORE }] = [await import("/js/page.js"), await import("/js/ready.js")];
      const out = [];
      const reading = setInterval(() => App.page.follow(), 150);      // the page reads the open tool while the next one opens
      for (const r of [...READY, ...MORE]) {
        const made = await App.page.make({ text: r.text, wish: r.wish || r.kind });
        if (!made.ok || made.faults.length || !made.everyButtonPressed.length) out.push([r.kind, made.reason || made.faults]);
      }
      clearInterval(reading);
      return out;
    });
    assert.deepEqual(faults, []);
    assert.equal(await page.evaluate(() => document.documentElement.scrollWidth), 390);
  });

  const pressed = t.test("on a laptop the box is in view, and a card pressed at once is the only app that opens, in view", async () => {
    const page = await b.newPage({ viewport: { width: 1280, height: 720 } });
    await page.goto(TOOLS);
    await page.locator('#agent-app [placeholder^="Type"]').first().waitFor();
    assert.ok(await page.evaluate(() => document.querySelector('#agent-app [placeholder^="Type"]').getBoundingClientRect().bottom < innerHeight));
    const cards = page.locator("#ready button");
    await cards.nth(1).click();
    await cards.nth(3).click();
    await said(page, "Speaker timer is open");
    await page.waitForTimeout(1500);
    const now = await page.evaluate(async () => {
      const { App } = await import("/js/page.js");
      const box = document.getElementById("desk").getBoundingClientRect();
      return { name: document.getElementById("name").textContent, windows: (await App.page.desk.ask("get_state")).windows.length, seen: box.top >= 0 && box.bottom <= innerHeight };
    });
    assert.deepEqual(now, { name: "Speaker timer", windows: 1, seen: true });
  });

  const made = t.test("a tool is made, tried by the second agent, and handed over empty", async () => {
    const page = await b.newPage({ viewport: { width: 1300, height: 900 } });
    await page.goto(TOOLS);
    await said(page, "is open");
    await ask(page, "A sign-up sheet for our walk with 12 places");
    await page.waitForFunction(() => document.getElementById("test").dataset.works === "true", null, { timeout: 40000 });
    const now = await read(page, "name", "words");
    assert.equal(now.name, "Walk sign-up");
    assert.match(now.words, /12\n/);
    assert.match(now.words, /0 coming/);
  });

  const kept = t.test("a kept tool still holds what was typed after the page is loaded again", async () => {
    const context = await b.newContext({ viewport: { width: 1300, height: 900 } });
    const page = await context.newPage();
    await page.goto(TOOLS);
    await said(page, "is open");
    await page.evaluate(async () => {
      const { App } = await import("/js/page.js");
      App.page.keep();
      await App.page.use([{ do: "press", what: "Give a number" }, { do: "press", what: "Give a number" }]);
      await App.page.keepContents();
    });
    await page.reload();
    await said(page, "is open");
    await page.click("#shelf button");
    await page.waitForFunction(() => /Last number given: 2/.test(document.getElementById("words").textContent), null, { timeout: 15000 });
    await context.close();
  });

  const handed = t.test("another site asks for a tool, after a yes, and its link opens here", async () => {
    const page = await b.newPage({ viewport: { width: 1300, height: 900 } });
    await page.goto(CLUB);
    await ask(page, "Make a sign-up sheet for the river walk");
    await page.getByRole("button", { name: "Allow", exact: true }).click({ timeout: 20000 });
    await page.waitForFunction(() => /#t=\w{10}/.test(document.body.innerText), null, { timeout: 30000 });
    const link = await page.evaluate(() => document.body.innerText.match(/http\S+#t=\w{10}/)[0]);
    const other = await b.newPage();
    await other.goto(link);
    await said(other, "came in a link");
    assert.equal((await read(other, "name")).name, "Walk sign-up");
  });

  const first = t.test("the first click and the first tap on a tool press its button", async () => {
    for (const phone of [false, true]) {
      const context = await b.newContext(phone ? { viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true } : { viewport: { width: 1300, height: 950 } });
      const page = await context.newPage();
      await page.goto(TOOLS);
      await said(page, "is open");
      const at = await page.evaluate(async () => {
        const { desk } = (await import("/js/page.js")).App.page;
        const [w, box] = [await desk.ask("describe", { id: desk.open }), desk.frame.getBoundingClientRect()];
        return { x: box.x + (w.x + 25.5) * box.width / desk.cols, y: box.y + (w.y + 10.5) * box.height / desk.rows };      // on "Give a number"
      });
      await (phone ? page.touchscreen.tap(at.x, at.y) : page.mouse.click(at.x, at.y));
      await page.waitForFunction(() => /Last number given: 1/.test(document.getElementById("words").textContent), null, { timeout: 8000 });
      await context.close();
    }
  });

  const slips = t.test("a small model's usual slips: colons in labels, slow timers, blank lines, a fault with no reason", async () => {
    const page = await b.newPage({ viewport: { width: 1300, height: 900 } });
    await page.goto(TOOLS);
    await said(page, "is open");
    const got = await page.evaluate(async () => {
      const [{ App }, { READY }] = [await import("/js/page.js"), await import("/js/ready.js")];
      const by = (kind) => READY.find((r) => r.kind === kind);
      await App.page.show({ ...by("timer"), from: "you" });
      const timer = await App.page.use([{ do: "press", what: "[Start]" }, { do: "wait", text: "60" }]);
      const blank = await App.page.make({ wish: "names", text: 'app Names\nlist names = ""\nbutton A : add names "x"' });
      const mute = await App.page.report({ works: false, tried: "Pressed it" });
      await App.page.make({ wish: "names", text: 'app Names\nlet who = ""\nlist names\nfield who Name\nbutton Add : add names who\nshow names 4' });
      const typed = await App.page.use([{ do: "type", what: "Name:", text: "Ann" }, { do: "press", what: "Add" }]);
      return { timer: timer.words.join(" "), blank, mute: mute.ok, typed: typed.seen };
    });
    const [, m, sec] = got.timer.match(/(\d):(\d\d)/);
    const left = m * 60 + Number(sec);
    assert.ok(left >= 110 && left <= 121, got.timer);
    assert.match(got.blank.reason, /^line 2: .*only: list names/);
    assert.equal(got.mute, false);
    assert.equal(got.typed[0].refused, undefined);
    assert.ok((got.typed[1].words || got.typed[1].newWords).some((w) => /Ann/.test(w)), JSON.stringify(got.typed));
  });

  await Promise.all([ready, pressed, made, kept, handed, first, slips]);
});
