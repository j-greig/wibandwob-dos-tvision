// How often does a real model make a working tool from one sentence? Start `npm run dev:real`
// first. Usage: node tests/bench.mjs [how many wishes] [first]. Writes bench-out/.
import { mkdirSync, writeFileSync } from "node:fs";
import { browser, ask, read } from "./browser.mjs";

const WISHES = [
  "A sign-up sheet for our walk with 12 places",
  "A score board for two teams, with a button to swap ends",
  "A tea round: who wants what, and how many cups",
  "Count people in and out of the hall. No more than 80",
  "A till for our plant sale. Pots are 3 and trays are 10. Show the change",
  "A timer for musical chairs that stops at a random moment",
  "Which child is reading next? Pick a name from Ana, Bo, Cy and Dee",
  "Track how much of our 500 target we have raised",
  "Times tables practice for a seven year old",
  "A checklist for closing the hall: lights, heating, back door, alarm",
  "A raffle that never draws the same ticket twice, from 1 to 200",
  "A vote between pizza, curry and chips for the club night",
  // From here on: wishes nobody looked at while the language page and its examples were written.
  "Split the bill at the cafe between us, with a tip",
  "Who is on the rota this week? Four people take turns washing up",
  "A lost property list for the school office",
  "Count birds for our garden survey: robins, sparrows and blackbirds",
  "Ten green bottles, for singing with toddlers",
  "A darts score that counts down from 301",
  "How many chairs do I need? Rows times seats, plus ten spare",
  "A bake timer for scones, twelve minutes, that rings",
  "Put four children in a random order",
  "Which badges has each scout earned?",
  "A tally for the charity walk: laps done and pounds raised at 2 a lap",
  "Quiz night scores for five tables",
];
const many = Number(process.argv[2]) || WISHES.length;
const first = Number(process.argv[3]) || 0;
mkdirSync("bench-out", { recursive: true });
const b = await browser();
const todo = WISHES.map((wish, n) => ({ wish, n })).slice(first, first + many);
const rows = [];

async function one({ wish, n }) {
  const page = await b.newPage({ viewport: { width: 1300, height: 950 } });
  const started = Date.now();
  const calls = [];
  const used = { in: 0, cached: 0, out: 0 };
  page.on("response", async (r) => {
    if (!r.url().includes("/v1/")) return;
    calls.push(r.status());
    const last = (await r.text().catch(() => "")).split("\n").filter((l) => /"usage":\s*\{/.test(l)).at(-1);
    try {
      const u = JSON.parse(last.replace(/^data: /, "")).usage;
      used.in += u.prompt_tokens; used.out += u.completion_tokens; used.cached += u.prompt_tokens_details?.cached_tokens || 0;
    } catch { /* no count in this answer */ }
  });
  const log = [];
  page.on("request", (r) => { if (r.url().includes("/v1/")) log.push(...(r.postDataJSON()?.messages || []).slice(-1)); });
  await page.goto(process.env.SITE || "http://localhost:8787/");
  await page.waitForFunction(() => /is open/.test(document.getElementById("said").textContent), null, { timeout: 60000 });
  // The turn is over when no model call has been made for eight seconds after a verdict.
  await page.evaluate(() => {
    window.quiet = 0;
    setInterval(() => { window.quiet++; }, 1000);
    const real = window.fetch;
    window.fetch = (...a) => { window.quiet = 0; return real(...a); };
  });
  await ask(page, wish);
  const finished = await page.waitForFunction(() => /did not finish within|free chats/.test(document.querySelector('[data-ns-slot="chat"]').innerText) || (document.getElementById("test").dataset.works !== "" && window.quiet > 15), null, { timeout: 150000 }).then(() => true, () => false);
  const now = await read(page, "name", "test", "said", "words", "text");
  const works = await page.evaluate(() => document.getElementById("test").dataset.works);
  const chat = await page.locator('[data-ns-slot="chat"]').innerText();
  writeFileSync(`bench-out/${n}.log.json`, JSON.stringify(log, null, 1));
  await page.screenshot({ path: `bench-out/${n}.png` });
  writeFileSync(`bench-out/${n}.txt`, `${wish}\n\n${now.text}\n\n--- test: ${now.test}\n--- words:\n${now.words}\n--- chat:\n${chat}\n`);
  rows.push({ n, wish, finished, works, seconds: Math.round((Date.now() - started) / 1000), calls: calls.length, used, bad: calls.filter((c) => c !== 200), name: now.name, test: now.test });
  console.log(JSON.stringify(rows.at(-1)));
  await page.close();
}

await Promise.all([0, 1, 2].map(async () => { while (todo.length) { const next = todo.shift(); await one(next).catch((e) => console.log(JSON.stringify({ ...next, error: e.message.slice(0, 200) }))); } }));
writeFileSync("bench-out/rows.json", JSON.stringify(rows.sort((a, c) => a.n - c.n), null, 1));
console.log(`${rows.filter((r) => r.works === "true").length} of ${rows.length} passed their test`);
await b.close();
