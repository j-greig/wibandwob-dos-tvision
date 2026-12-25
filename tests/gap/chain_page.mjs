/* The page of the signs (embed/chain.html) in a real browser: two pages at one moment show the same, and the desks show it too.
 *
 * usage: node tests/gap/chain_page.mjs [SHOTS_DIR]     (needs the `playwright` package and its Chromium; under a minute)
 *
 * Serves the repository on a free port and stops it by pid. The live mode reads a small node made here, on this machine: no network.
 * PORT picks the port. Exit 0 when every check passes. */
import { spawn } from 'node:child_process';
import { createServer } from 'node:net';
import { createServer as http } from 'node:http';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
const { chromium } = createRequire(import.meta.url)('playwright');

const ROOT = fileURLToPath(new URL('../..', import.meta.url)), SHOTS = process.argv[2], began = Date.now();
const freePort = () => new Promise(r => { const s = createServer().listen(0, '127.0.0.1', () => { const p = s.address().port; s.close(() => r(p)); }); });
const port = +process.env.PORT || await freePort(), A = `http://127.0.0.1:${port}`;
const server = spawn('python3', ['-m', 'http.server', String(port), '--bind', '127.0.0.1', '--directory', ROOT], { stdio: 'ignore' });
for (let i = 0; i < 50; i++) { try { await fetch(A + '/embed/'); break; } catch { await new Promise(r => setTimeout(r, 100)); } }

let failed = 0;
const check = (name, ok, got) => { if (!ok) failed++; console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok || got === undefined ? '' : '  ' + JSON.stringify(got)}`); };

// A node with a contract of five tokens. Whoever holds them, and what one cost, is in what it says and must not reach the page.
const pad = n => '0x' + n.toString(16).padStart(64, '0'), OWNER = 'beefbeefbeefbeefbeefbeefbeefbeefbeefbeef', T0 = Math.floor(Date.now() / 1000) - 200 * 12, HEAD = 200;
const TRANSFER = '0xddf252ad1be2c89b69c2b068fc378daa952ba7f163c4a11628f55a4df523b3ef';
const log = (token, block, made) => ({ address: '0x' + 'ab'.repeat(20), topics: [TRANSFER, made ? pad(0) : '0x' + OWNER.padStart(64, '0'), '0x' + OWNER.padStart(64, '0'), pad(token)], blockNumber: '0x' + block.toString(16), blockHash: pad(block), logIndex: '0x0', transactionHash: pad(block + 0xf000) });
const chain = [log(11, 10, 1), log(12, 20, 1), log(13, 30, 1), log(14, 40, 1), log(12, 150)], methods = new Set();
const rpc = http((q, s) => {
  let body = '';
  s.setHeader('access-control-allow-origin', '*'); s.setHeader('access-control-allow-headers', '*');
  q.on('data', d => { body += d; }).on('end', () => {
    if (q.method !== 'POST') return s.end();
    const m = JSON.parse(body), p = m.params[0];
    methods.add(m.method);
    const result = { eth_chainId: () => '0x1', eth_blockNumber: () => '0x' + HEAD.toString(16), eth_getBlockByNumber: () => ({ timestamp: '0x' + (T0 + Number(p) * 12).toString(16), hash: pad(Number(p)) }),
      eth_getLogs: () => chain.filter(l => Number(l.blockNumber) >= Number(p.fromBlock) && Number(l.blockNumber) <= Number(p.toBlock)) }[m.method]();
    s.end(JSON.stringify({ jsonrpc: '2.0', id: m.id, result }));
  });
});
await new Promise(r => rpc.listen(0, '127.0.0.1', r));

const browser = await chromium.launch({ args: ['--use-gl=swiftshader', '--enable-unsafe-swiftshader'] }), errors = [];
async function open(query, more = {}) {
  const page = await (await browser.newContext({ viewport: { width: 1100, height: 1000 }, ...more })).newPage();
  page.on('pageerror', e => errors.push(e.message));
  await page.goto(`${A}/embed/chain.html${query}`);
  await page.waitForFunction(() => document.body.dataset.ready, null, { timeout: 10000 });
  page.done = () => page.waitForFunction(() => Object.values(chainDesks()).every(d => d.ready && d.done), null, { timeout: 30000, polling: 100 }).then(() => true, () => false);
  page.things = () => page.evaluate(async () => Object.fromEntries(await Promise.all(Object.entries(chainDesks()).map(async ([t, d]) => [t, JSON.parse(await d.desk.command('things')).things.map(o => o.name).sort()]))));
  page.shot = n => SHOTS ? page.screenshot({ path: `${SHOTS}/${n}.png`, fullPage: true }) : null;
  return page;
}
const text = p => p.evaluate(() => chainText()), step = (p, n = 1) => p.evaluate(k => { for (; k > 0; k--) document.querySelector('#on').click(); for (; k < 0; k++) document.querySelector('#back').click(); }, n);
const until = async (f, ms = 5000) => { for (const end = Date.now() + ms; Date.now() < end; await new Promise(r => setTimeout(r, 150))) if (await f()) return true; return false; };

try {
  // One page is walked to day 41, the other opened there, on a machine whose clock is years out.
  const one = await open('');
  check('the page says the log is invented', /INVENTED/.test(await text(one)) && await one.locator('#source').isVisible());
  check('four desks come up and show their signs', await one.done());
  await step(one, 4);
  check('day 10: the desks have caught up', await one.done());
  const ten = await one.things();
  check('when #3 moved, the other three leave a light on and #3 does not', ['1', '2', '7'].every(t => ten[t].includes('light for #3')) && !ten['3'].some(n => /light/.test(n)), ten);
  check('and #3 answers on their desks', ['1', '2', '7'].every(t => ten[t].includes('answer')), ten);
  await one.shot('day10');
  await step(one, 3);
  await one.done();
  check('a burned token leaves one light, with the nearest, and no answer', await until(async () => JSON.stringify(await one.things()) === JSON.stringify({ 1: [], 2: [], 3: ['light for #4'], 7: [] })), await one.things());
  await step(one, 3);
  const block = new URL(one.url()).searchParams.get('block');
  const two = await browser.newContext({ viewport: { width: 1100, height: 1000 } }).then(async c => { await c.addInitScript(() => { const real = Date.now; Date.now = () => real() - 4e11; }); return c.newPage(); });
  two.on('pageerror', e => errors.push(e.message));
  await two.goto(`${A}/embed/chain.html?block=${block}`);
  await two.waitForFunction(() => document.body.dataset.ready);
  const a = await text(one), b = await text(two);
  check('two pages at one block say the same, word for word', a === b && /Cup for #7/.test(a), [a, b]);
  check('and their desks show the same things', await one.done() && await two.waitForFunction(() => Object.values(chainDesks()).every(d => d.ready && d.done), null, { timeout: 30000 }).then(() => true, () => false)
    && await until(async () => JSON.stringify(await one.things()) === JSON.stringify(await two.evaluate(async () => Object.fromEntries(await Promise.all(Object.entries(chainDesks()).map(async ([t, d]) => [t, JSON.parse(await d.desk.command('things')).things.map(o => o.name).sort()]))))) ), await one.things());
  await one.shot('day41');
  await two.close();
  await step(one, -10);
  check('going back in time takes it all off again', await one.done() && await until(async () => Object.values(await one.things()).every(l => !l.length || l.every(n => n === 'answer'))), await one.things());
  check('an invented event has no link to a transaction', await one.locator('.signs a').count() === 0);
  await one.close();

  const real = await open(`?rpc=http://127.0.0.1:${rpc.address().port}&contract=0x${'ab'.repeat(20)}&from=1`), html = await real.evaluate(() => document.querySelector('main').outerHTML);
  check('live: reads to 12 blocks before the newest', /from block 1 to block 188\./.test(await text(real)), await text(real));
  check('live: #12 moved, #11 has a light and a link to the transaction', await real.locator('.signs a').first().getAttribute('href') === 'https://etherscan.io/tx/' + pad(150 + 0xf000));
  check('live: no holder and no contract address on the page', !html.includes(OWNER) && !html.includes('abababab'));
  check('live: the node is only asked to read', [...methods].sort().join() === 'eth_blockNumber,eth_chainId,eth_getBlockByNumber,eth_getLogs', [...methods]);
  check('live: and the light is on the desk of #11', await real.done() && await until(async () => (await real.things())['11'].includes('light for #12')), await real.things());
  await real.shot('live');
  await real.close();
  const bad = await open(`?rpc=http://example.com&contract=0x1&from=1`);
  check('an address that is not https is refused in plain words', /No log: rpc= is an https address/.test(await text(bad)), await text(bad));
  const slim = await open('?block=73000', { viewport: { width: 390, height: 800 } });
  check('nothing runs off the side of a phone', await slim.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
  await slim.shot('phone');
  check('no errors in the pages', !errors.length, errors);
} catch (e) { failed++; console.log('FAIL ' + e.message); }
await browser.close();
rpc.close(); rpc.closeAllConnections(); server.kill();
console.log(`${failed ? failed + ' failed' : 'all passed'} in ${Math.round((Date.now() - began) / 1000)} s`);
process.exit(failed ? 1 : 0);
