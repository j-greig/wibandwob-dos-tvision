// A Chromium for the tests: Playwright where it is installed, else the machine's own Chrome.
import { createRequire } from "node:module";
const require = createRequire(import.meta.url);

export async function browser() {
  for (const name of ["playwright", "playwright-core", "/opt/node22/lib/node_modules/playwright"]) {
    let kit;
    try { kit = require(name); } catch { continue; }
    try { return await kit.chromium.launch(); } catch { return kit.chromium.launch({ channel: "chrome" }); }
  }
  throw new Error("Install playwright-core to run this: npm i --no-save playwright-core");
}

/** Ask the assistant on an open page something. */
export async function ask(page, words) {
  await page.waitForFunction(() => /connected/i.test(document.getElementById("assistant-status").textContent), null, { timeout: 40000 });
  const box = page.locator('#agent-app [placeholder^="Type"]').first();
  await box.fill(words);
  await box.press("Enter");
}

export const read = (page, ...ids) => page.evaluate((list) => Object.fromEntries(list.map((id) => [id, document.getElementById(id).textContent])), ids);
