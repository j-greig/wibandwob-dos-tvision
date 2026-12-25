/* What the browser tests of the Gap share: the repository on a free port, a headless Chromium, and the count of what failed. */
import { readFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
const { chromium } = createRequire(import.meta.url)('playwright');

export const ROOT = fileURLToPath(new URL('../..', import.meta.url));
export const sleep = ms => new Promise(r => setTimeout(r, ms));
let failed = 0;
const errors = [];
export const check = (name, ok, got) => { if (!ok) failed++; console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok && got === undefined ? '' : '  ' + JSON.stringify(got)}`); };

export async function launch() {
  // Not python's http.server: it lets five connections wait, and three pages that open at once sometimes left one hanging.
  const TYPES = { html: 'text/html', js: 'text/javascript', json: 'application/json', txt: 'text/plain', png: 'image/png' };
  const server = createServer(async (q, r) => {
    const path = decodeURIComponent(new URL(q.url, 'http://x').pathname).slice(1);
    try { if (path.includes('..')) throw 0; const body = await readFile(ROOT + path); r.writeHead(200, { 'Content-Type': TYPES[path.split('.').pop()] || 'application/octet-stream' }); r.end(body); } catch { r.writeHead(404); r.end(); }
  });
  await new Promise(done => server.listen(0, '127.0.0.1', done));
  const A = `http://127.0.0.1:${server.address().port}`;
  const browser = await chromium.launch({ args: ['--use-gl=swiftshader', '--enable-unsafe-swiftshader'] });
  return {
    async open(path, opts, before) {
      const page = await (await browser.newContext({ viewport: { width: 1300, height: 900 }, ...opts })).newPage();
      page.on('pageerror', e => { errors.push(e.message); console.log('     page error:', e.message); });
      page.on('requestfailed', r => { console.log('     not loaded:', r.url(), r.failure().errorText); });
      page.until = (f, a, ms = 30000) => page.waitForFunction(f, a, { timeout: ms, polling: 50 }).then(() => true, () => false);
      if (before) await before(page, A);
      await page.goto(A + path);
      return page;
    },
    async shut() { await browser.close(); server.close(); }
  };
}
export function done() {
  check('no page errors', !errors.length, errors.length ? errors : undefined);
  console.log(failed ? `${failed} failed` : 'all passed');
  process.exit(failed ? 1 : 0);
}
