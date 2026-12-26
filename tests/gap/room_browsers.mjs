// The room with a real server and real browsers: wrangler dev, four visitors with a desk each, a seed sent by name along the
// row, cursors, one browser closed in mid-crossing, the server killed and started again.
// usage: npm ci --prefix partykit; node tests/gap/room_browsers.mjs [DIR for screenshots]        about 60 s
// Needs playwright and its chromium. ROOM_PORT picks the server's port. It stops what it started, by pid.
import { spawn } from 'node:child_process';
import { createReadStream, existsSync, mkdtempSync, rmSync } from 'node:fs';
import { createServer } from 'node:http';
import { createRequire } from 'node:module';
import { connect, createServer as plain } from 'node:net';
import { tmpdir } from 'node:os';
import { join, normalize } from 'node:path';
import { fileURLToPath } from 'node:url';

const { chromium } = createRequire(import.meta.url)('playwright');
const REPO = fileURLToPath(new URL('../..', import.meta.url)), SHOTS = process.argv[2], START = Date.now();
const sleep = ms => new Promise(r => setTimeout(r, ms));
let bad = 0;
const check = (good, what) => { if (!good) bad++; console.log(`${good ? 'ok  ' : 'FAIL'} ${((Date.now() - START) / 1000).toFixed(1).padStart(5)} s  ${what}`); };
async function until(what, ask, ms = 15000) {
  let last;
  for (const end = Date.now() + ms; Date.now() < end; await sleep(200)) { try { if (last = await ask()) { check(true, what); return last; } } catch (e) { last = e.message; } }
  check(false, `${what} (${last})`);
}
const free = () => new Promise(r => { const s = plain().listen(0, '127.0.0.1', () => { const { port } = s.address(); s.close(() => r(port)); }); });
const answers = port => new Promise(r => { const s = connect(port, '127.0.0.1', () => { s.destroy(); r(true); }).on('error', () => r(false)); });

// ---- the server, in a process group of its own, with its storage in a folder of its own ----
const port = +process.env.ROOM_PORT || await free(), store = mkdtempSync(join(tmpdir(), 'gaproom-'));
let party = null, said = '';
async function up() {
  party = spawn(join(REPO, 'partykit/node_modules/.bin/wrangler'), ['dev', '--ip', '127.0.0.1', '--port', String(port), '--persist-to', store, '--inspector-port', '0', '--show-interactive-dev-session=false'], { cwd: join(REPO, 'partykit'), detached: true, stdio: ['ignore', 'pipe', 'pipe'], env: { ...process.env, CI: '1', WRANGLER_SEND_METRICS: 'false' } });
  party.on('error', e => { said += e.message; });
  for (const out of [party.stdout, party.stderr]) out.on('data', d => { said = (said + d).slice(-4000); });
  for (const end = Date.now() + 20000; Date.now() < end; await sleep(200)) if (await answers(port)) return true;
  return false;
}
async function down() {
  if (!party || !party.pid) return;
  try { process.kill(-party.pid, 'SIGKILL'); } catch { /* it has ended */ }
  party = null;
  for (let i = 0; i < 50 && await answers(port); i++) await sleep(100);
}

const site = createServer((q, r) => {
  const file = join(REPO, normalize(decodeURIComponent(new URL(q.url, 'http://x').pathname)));
  if (!file.startsWith(REPO) || !existsSync(file)) { r.writeHead(404).end(); return; }
  r.writeHead(200, { 'content-type': { html: 'text/html', js: 'text/javascript', mjs: 'text/javascript' }[file.split('.').pop()] || 'application/octet-stream' });
  createReadStream(file).pipe(r);
});
await new Promise(r => site.listen(0, '127.0.0.1', r));

let browser;
try {
  check(await up(), `wrangler dev answers on ${port}`);
  browser = await chromium.launch({ args: ['--use-gl=swiftshader', '--enable-unsafe-swiftshader'] });
  const url = `http://127.0.0.1:${site.address().port}/embed/gap.html?desks=1&room=ws://127.0.0.1:${port}/parties/gap/test`;
  const errors = [];
  // The last one moves nothing that moves: prefers-reduced-motion. Such a desk is started by its owner, so the page starts it.
  const come = async i => {
    const context = await browser.newContext({ viewport: { width: 1000, height: 760 }, reducedMotion: i === 3 ? 'reduce' : 'no-preference' }), page = await context.newPage();
    page.on('pageerror', e => errors.push(e.message));
    await page.goto(url);
    return { context, page, name: '',
      text: () => page.evaluate(() => window.gapText()),
      run: (name, args) => page.evaluate(([n, a]) => document.querySelector('wibwob-desk').command(n, a), [name, args || {}]),
      things: async () => JSON.parse(await page.evaluate(() => document.querySelector('wibwob-desk').command('things', {}))).things.filter(t => t.mode !== 'held').map(t => t.id),
      title: () => page.textContent('.desk h2'), here: () => page.textContent('.here'), cursors: () => page.$$eval('.cursor:not([hidden])', l => l.map(c => c.textContent + ' ' + c.style.transform)) };
  };
  const v = [];
  for (let i = 0; i < 4; i++) { v.push(await come(i)); await until(`visitor ${i + 1} has a name`, async () => v[i].name = (/\((.+)\)/.exec(await v[i].title()) || [])[1]); }
  const [a, b, c, d] = v;
  await until('all four desks are in the row', async () => (await a.text()).split('\n')[0] === `desks: ${v.map(o => o.name).join(', ')}` || new Set((await a.text()).split('\n')[0].slice(7).split(', ')).size === 4, 30000);
  check(/^3 others here: /.test(await d.here()) || await sleep(10000) || /^3 others here: /.test(await d.here()), `who is here is text: ${await d.here()}`);

  // ---- cursors ----
  await a.page.mouse.move(300, 200); await a.page.mouse.move(403, 333);
  const seen = await until('a cursor is seen by the others, by its made-up name', async () => (await b.cursors()).find(t => t.includes('▲ ' + a.name)));
  const [x, y] = /translate\((\d+)px, (\d+)px\)/.exec(seen || 'translate(1px, 1px)').slice(1).map(Number);
  // Over a's own desk, which on b's page is somewhere else: the hand is over that desk there.
  const box = await b.page.evaluate(name => { const h = document.querySelector('#gap').getBoundingClientRect(), d = [...document.querySelectorAll('.desk')].find(o => o.querySelector('h2').textContent.includes(name)).getBoundingClientRect(); return [d.left - h.left, d.right - h.left, d.top - h.top, d.bottom - h.top]; }, a.name);
  check(x % 8 === 0 && y % 16 === 0 && x >= box[0] - 80 && x <= box[1] && y >= box[2] - 16 && y <= box[3] + 16, `it stands on a cell of the same desk (${x}, ${y} in ${box.map(Math.round)})`);
  const own = await a.cursors();
  check(!own.some(t => t.includes(a.name)), `nobody is shown their own ${own}`);
  await until('with reduced motion it is shown where it came to rest', async () => (await d.cursors()).length === 1, 4000);
  await b.page.evaluate(() => dispatchEvent(new PointerEvent('pointermove', { pointerType: 'touch', clientX: 50, clientY: 50 })));
  await sleep(600);
  check(!(await c.cursors()).some(t => t.includes(b.name)), 'a finger has no cursor');
  const gone = Date.now();

  // ---- a seed by name, past the desks between ----
  await a.page.selectOption('.bar select', d.name);
  await a.page.click('.bar button:has-text("seed")');
  await until('the seed is in the gap, seen by somebody it is not for', async () => (await b.text()).includes(`in the gap, ${a.name} to ${d.name}`), 20000);
  if (SHOTS) await b.page.screenshot({ path: join(SHOTS, 'room-gap.png') });
  const id = await until('it lands on the desk it was sent to', async () => (await d.things())[0], 15000);
  check(!(await a.things()).length && !(await b.things()).length && !(await c.things()).length, 'and is on no other');
  check(Date.now() - gone > 15500 || await sleep(15500 - (Date.now() - gone)) || true, 'fifteen seconds have passed');
  check(!(await b.cursors()).length, 'a cursor that has not moved is gone');

  // ---- closed in mid-crossing ----
  await until('sent on to the second', async () => /^\{/.test(await d.run('thing_send', { id, to: b.name })) || (await b.text()).includes(`in the gap, ${d.name}`), 8000);
  await until('it is on its way', async () => (await b.text()).includes(`in the gap, ${d.name} to ${b.name}`));
  await d.context.close();
  await until('its sender is gone and it still lands', async () => (await b.things()).includes(id), 15000);

  // ---- the server ends without a word and starts again ----
  await until('sent on to the third', async () => /^\{/.test(await b.run('thing_send', { id, to: c.name })) || (await c.text()).includes(`in the gap, ${b.name}`), 8000);
  await until('it is on its way again', async () => (await c.text()).includes(`in the gap, ${b.name} to ${c.name}`));
  await sleep(500);
  await down();
  await until('the page says the room is out of reach', async () => /out of reach/.test(await a.here()));
  if (SHOTS) await a.page.screenshot({ path: join(SHOTS, 'room-away.png') });
  check(await up(), 'the server is there again');
  await until('it lands after the restart', async () => (await c.things()).includes(id), 25000);
  check(JSON.stringify(await Promise.all([a, b, c].map(async o => (/\((.+)\)/.exec(await o.title()) || [])[1]))) === JSON.stringify([a, b, c].map(o => o.name)), 'everybody has the name they had');
  check((await Promise.all([a, b, c].map(o => o.things()))).flat().filter(t => t === id).length === 1, 'and there is one of it');

  // ---- the page is loaded again ----
  await c.page.reload();
  await until('a page loaded again has its name and its seed', async () => (await c.title()).includes(c.name) && (await c.things()).includes(id), 25000);
  await sleep(1000);
  check((await c.things()).length === 1, 'once');
  check((await a.text()).split('\n').filter(l => l.startsWith('seed')).length === 1, `the ledger has one seed: ${(await a.text()).split('\n').filter(l => l.startsWith('seed'))}`);
  if (SHOTS) await c.page.screenshot({ path: join(SHOTS, 'room-back.png') });
  check(!errors.length, `no errors in the pages ${errors.slice(0, 3)}`);
} catch (e) { check(false, e.stack); } finally {
  if (browser) await browser.close();
  await down();
  site.close();
  rmSync(store, { recursive: true, force: true });
}
if (bad) console.log(said.slice(-1500));
console.log(bad ? `${bad} failed` : `all good in ${Math.round((Date.now() - START) / 1000)} s`);
process.exit(bad ? 1 : 0);
