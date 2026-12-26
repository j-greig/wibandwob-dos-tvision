// Asking the desk in a sentence, in a page with no network (docs/ask.md).
// usage: node tests/web/ask.mjs [dist-web/wwdos.html]     about 5 s; builds nothing, run kernel/build-web.sh first
import { createRequire } from 'node:module';
import { pathToFileURL } from 'node:url';
import { resolve } from 'node:path';

const { chromium } = createRequire(import.meta.url)('playwright');
const page = resolve(process.argv[2] || new URL('../../dist-web/wwdos.html', import.meta.url).pathname);
let bad = 0;
const check = (ok, what, more = '') => { bad += !ok; console.log(`${ok ? 'ok   ' : 'WRONG'} ${what}${ok || !more ? '' : `\n${more.slice(0, 900)}`}`); };
const browser = await chromium.launch({ executablePath: process.env.CHROME || undefined });
try {
  const p = await browser.newPage({ viewport: { width: 1400, height: 900 } });
  let asked = 0;
  await p.route('**/*', r => { if (/^(file|data|blob):/.test(r.request().url())) return r.continue(); asked++; return r.abort(); });
  await p.goto(pathToFileURL(page).href);
  const screen = () => p.evaluate(() => { const b = window.wwdosTerm?.buffer.active; return b ? Array.from({ length: window.wwdosTerm.rows }, (_, y) => b.getLine(y)?.translateToString(true) ?? '').join('\n') : ''; });
  const until = async (f, ms = 15000) => { for (const end = Date.now() + ms; Date.now() < end; await p.waitForTimeout(80)) { const s = await screen(); if (f(s)) return s; } return ''; };
  check(await until(s => s.includes('File')), 'the desk is there');
  await p.keyboard.press('F9');
  check(await until(s => /Find/.test(s)), 'F9 opens the box');
  await p.keyboard.type('open a text editor titled Plan and write "hello from the page" in it', { delay: 8 });
  const t = Date.now();
  check(await until(s => /open a text editor called "Plan"/.test(s)), 'it says what it would do', await screen());
  console.log(`      ${Date.now() - t} ms after the last key, 300 of them waiting for another`);
  await p.keyboard.press('Enter');
  check(await until(s => /Plan/.test(s) && /hello from the page/.test(s) && !/Find/.test(s)), 'and Enter does it', await screen());
  check(asked === 0, 'with nothing asked of the network', `${asked} requests`);
} finally { await browser.close(); }
console.log(bad ? `${bad} wrong` : 'all pass');
process.exit(bad ? 1 : 0);
