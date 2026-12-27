// Does the club's visitor get a link that opens the right app? Real model, real sites, a few at once.
// MINE=1 puts this checkout's pages in place of the live ones in the browser, to try a change with the real model before a deploy.
// Usage: CLUB=https://walkers.wibandwob.com/ node tests/club.mjs [how many]
import { readFileSync, existsSync } from "node:fs";
import { browser, ask, read } from "./browser.mjs";

const CLUB = process.env.CLUB || "http://127.0.0.1:8787/";
const WISHES = ["Make a sign-up sheet for the river walk", "I'm leading the owl walk. Make something to count heads at each gate", "Make a sign-up sheet for the river walk", "A tea round for after the river walk"];
const b = await browser();
const FOLDERS = { "smalltools.wibandwob.com": "site", "walkers.wibandwob.com": "club" };

/** Answers a page's request from this checkout. The model and the handed-over apps still come from the live site. */
async function mine(route) {
  const { host, pathname } = new URL(route.request().url());
  const file = new URL(`../${FOLDERS[host]}${pathname}`, import.meta.url);
  if (!/\.(js|json)$/.test(pathname) || !existsSync(file)) return route.continue();
  const live = await route.fetch();
  return route.fulfill({ response: live, body: readFileSync(file) });
}

async function one(n) {
  const wish = WISHES[n % WISHES.length];
  const page = await b.newPage({ viewport: n % 2 ? { width: 390, height: 844 } : { width: 1300, height: 900 } });
  if (process.env.MINE) await page.context().route(/(smalltools|walkers)\.wibandwob\.com/, mine);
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
