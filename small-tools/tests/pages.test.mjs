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
      const [{ App }, { READY }] = [await import("/js/page.js"), await import("/js/ready.js")];
      const out = [];
      for (const r of READY) {
        const made = await App.page.make({ text: r.text, wish: r.wish });
        if (!made.ok || made.faults.length || !made.everyButtonPressed.length) out.push([r.wish, made.reason || made.faults]);
      }
      return out;
    });
    assert.deepEqual(faults, []);
    assert.equal(await page.evaluate(() => document.documentElement.scrollWidth), 390);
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

  await Promise.all([ready, made, kept, handed]);
});
