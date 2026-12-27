// Does the club's visitor get a link that opens the right app? Real model, real sites, a few at once.
// Usage: CLUB=https://walkers.wibandwob.com/ node tests/club.mjs [how many]
import { browser, ask, read } from "./browser.mjs";

const CLUB = process.env.CLUB || "http://127.0.0.1:8787/";
const WISHES = ["Make a sign-up sheet for the river walk", "I'm leading the owl walk. Make something to count heads at each gate", "Make a sign-up sheet for the river walk", "A tea round for after the river walk"];
const b = await browser();

async function one(n) {
  const wish = WISHES[n % WISHES.length];
  const page = await b.newPage({ viewport: n % 2 ? { width: 390, height: 844 } : { width: 1300, height: 900 } });
  await page.goto(CLUB);
  await ask(page, wish);
  await page.getByRole("button", { name: "Allow", exact: true }).click({ timeout: 45000 });
  const link = await page.waitForFunction(() => document.querySelector('[data-ns-slot="chat"]').innerText.match(/https?:\S+#t=\w{10}/)?.[0], null, { timeout: 90000 }).then((h) => h.jsonValue(), () => null);
  const said = (await page.locator('[data-ns-slot="chat"]').innerText()).split(wish).pop().trim().slice(0, 400);
  if (!link) return { n, wish, link, said };
  await page.goto(link);
  const opened = await page.waitForFunction(() => /came in a link/.test(document.getElementById("said").textContent), null, { timeout: 45000 }).then(() => true, () => false);
  return { n, wish, link, opened, ...(await read(page, "name", "words")), said };
}

const rows = await Promise.all(Array.from({ length: Number(process.argv[2]) || 4 }, (_, n) => one(n).catch((e) => ({ n, error: e.message.slice(0, 200) }))));
for (const r of rows) console.log(JSON.stringify(r));
console.log(`${rows.filter((r) => r.opened).length} of ${rows.length} links opened an app`);
await b.close();
