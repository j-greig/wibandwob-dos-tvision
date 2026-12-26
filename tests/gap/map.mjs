/* The Gap on a map (embed/gap-map.html) in a headless browser, with real browser desks.
 *
 * usage: node tests/gap/map.mjs [SHOTS_DIR]     (needs `playwright` and its Chromium; about a minute)
 *        node tests/gap/map.mjs --posters       writes embed/gap/example/map-posters.json: each desk's first screen, as text
 */
import { writeFileSync } from 'node:fs';
import { check, done, launch, ROOT, sleep } from './browser.mjs';

const { open, shut } = await launch(), arg = process.argv[2], SHOTS = arg && !arg.startsWith('--') ? arg : '';
const MAP = '/embed/gap-map.html?fresh&lives=0' + (process.env.WWDOS_PAGE ? '&page=' + process.env.WWDOS_PAGE : '');      // WWDOS_PAGE=../dist-web/wwdos-webgl.html tries another build
const ready = p => p.until(() => document.body.dataset.ready && window.gap);
const awake = (p, n) => p.until(n => gap.ledger.state.desks[n].here && document.getElementById('node-' + n).state === 'playing', n);
const cmd = (p, n, c, a) => p.evaluate(([n, c, a]) => document.getElementById('node-' + n).command(c, a), [n, c, a]);
const make = async (p, n, more = {}) => {        // lying on its desk, and in the ledger
  const id = JSON.parse(await cmd(p, n, 'thing_make', { kind: 'seed', by: 'you', x: 2, y: 18, ...more })).id;
  await p.until(async ([n, id]) => { const t = JSON.parse(await document.getElementById('node-' + n).command('things')).things.find(t => t.id === id); return t && t.mode === 'lying' && gap.ledger.state.things[id]; }, [n, id]);
  return id;
};
const rec = (p, id) => p.evaluate(id => { const t = gap.ledger.state.things[id]; return t && { where: t.where, from: t.from, to: t.to, hop: t.hop, since: t.since }; }, id);
const where = (p, id, at, ms) => p.until(([id, at]) => (gap.ledger.state.things[id] || {}).where === at, [id, at], ms);
const wake = (p, n) => p.evaluate(n => document.querySelector(`#node-${n}`).shadowRoot.querySelector('button').click(), n);
const shot = (p, n) => SHOTS && p.screenshot({ path: `${SHOTS}/${n}.png` });

async function posters() {
  const p = await open(MAP + '&live=6'), out = {};
  await ready(p);
  for (const n of await p.evaluate(() => gap.ledger.state.order)) { await awake(p, n); await sleep(1500); out[n] = await p.evaluate(n => document.getElementById('node-' + n).text(), n); }
  writeFileSync(ROOT + 'embed/gap/example/map-posters.json', JSON.stringify(out, null, 1) + '\n');
}

async function lines() {
  const p = await open(MAP);
  await p.addInitScript(() => { window.most = 0; setInterval(() => { most = Math.max(most, window.WibwobEmbed ? WibwobEmbed.live().length : 0); }, 20); });
  await p.reload(); await ready(p);
  await shot(p, 'map');
  check('six desks, a film and a note', await p.evaluate(() => WibwobEmbed.all().length === 7 && document.querySelectorAll('.node').length === 8));
  await awake(p, 'wib'); await awake(p, 'wob');
  check('a desk can send only along a line', /^err/.test(await cmd(p, 'wib', 'thing_send', { id: await make(p, 'wib'), to: 'drum' })));

  // Niff's garden sleeps when Gary is woken; what lay in it is there when it wakes again.
  await awake(p, 'niff');
  const kept = [await make(p, 'niff'), await make(p, 'niff', { kind: 'note', text: 'keep me', x: 8 })];
  await cmd(p, 'niff', 'gap_door', { open: 0 });
  const last = JSON.parse(await p.evaluate(() => { window.woke = document.getElementById('node-niff').command('thing_make', { kind: 'seed', by: 'you', x: 20, y: 2 }); document.getElementById('node-gary').shadowRoot.querySelector('button').click(); return woke; })).id;
  check('the budget puts the garden to sleep', await p.until(() => !document.getElementById('node-niff')._frame));
  await awake(p, 'gary');
  check('what it had is in the ledger, and so is what was made as it fell asleep', await p.evaluate(ids => ids.every(i => (gap.ledger.state.things[i] || {}).where === 'niff'), [...kept, last]));
  check('its words say what lies there', await p.until(() => /asleep, door shut, here: .*seed.*note/.test(document.querySelector('#node-niff + .state').textContent)), await p.evaluate(() => document.querySelector('#node-niff + .state').textContent));
  await shot(p, 'map-asleep');
  await wake(p, 'niff'); await awake(p, 'niff');
  const back = async () => JSON.parse(await cmd(p, 'niff', 'things')).things.map(t => t.id).sort().join();
  check('awake again it has the same things, each once', await p.until(async want => JSON.parse(await document.getElementById('node-niff').command('things')).things.map(t => t.id).sort().join() === want, [...kept, last].sort().join(), 8000), await back());
  check('and its door is still shut', JSON.parse(await cmd(p, 'niff', 'gap_state')).door === 'shut');
  await cmd(p, 'niff', 'gap_door', { open: 1 });

  // A thing for a desk that sleeps: it walks the line, and the desk is up before it comes.
  await p.evaluate(() => document.getElementById('node-niff').release(true));
  await wake(p, 'gary'); await awake(p, 'gary');
  await p.evaluate(() => document.getElementById('node-gary').release(true));
  check('the drawing board sleeps', await p.evaluate(() => !gap.ledger.state.desks.board.here));
  await awake(p, 'wob');
  const id = await make(p, 'wob');
  await p.evaluate(() => { window.trail = []; new MutationObserver(() => { const t = document.querySelector('.thing'); if (t && t.dataset.cell && t.dataset.cell !== trail.at(-1)) trail.push(t.dataset.cell); }).observe(document.body, { subtree: true, childList: true, attributes: true, attributeFilter: ['data-cell'] }); });
  await cmd(p, 'wob', 'thing_send', { id, to: 'board' });
  await where(p, id, 'gap');
  const set = (await rec(p, id)).since;
  check('it is signed for on the board', await where(p, id, 'board', 40000));
  const took = await p.evaluate(id => gap.ledger.state.things[id].since, id) - set;
  check('the board was up when it came (9 s on the line)', took < 11500, took);
  const trail = (await p.evaluate(() => trail)).map(c => c.split(',').map(Number));
  // The place is a function of the time, so a page that draws late may leave out one cell.
  check('one cell at a time, from the one desk to the other', trail.length > 40 && trail.filter(([x, y], i) => i && Math.abs(x - trail[i - 1][0]) + Math.abs(y - trail[i - 1][1]) > 2).length === 0 && trail[0][0] === 83 && trail.at(-1)[1] > 64, { n: trail.length, first: trail[0], last: trail.at(-1) });
  check('never more than three run', await p.evaluate(() => most) === 3, await p.evaluate(() => most));
  check('the map reads as text', /wib -- wob[\s\S]*board signed for the seed[\s\S]*## Niff's garden \(asleep/.test(await p.evaluate(() => mapText())));
  await p.context().close();
}

async function waits() {
  // Too small to run: it waits at the end of the line, longer than a shut door would let it, and goes in when the map comes near.
  const p = await open(MAP);
  await ready(p); await awake(p, 'wib'); await awake(p, 'wob');
  await p.until(() => gap.ledger.state.desks.wib.cols);
  const id = await make(p, 'wib');
  await cmd(p, 'wib', 'thing_send', { id, to: 'gary' });
  await where(p, id, 'gap');
  await p.evaluate(id => { for (let i = 0; i < 20; i++) document.getElementById('map').dispatchEvent(new WheelEvent('wheel', { deltaY: 400, clientX: 500, clientY: 300 })); gap.ledger.state.things[id].since -= 60000; }, id);
  await sleep(5500);                                
  const t = await rec(p, id);
  check('from afar no desk is woken, and it waits for Gary with its patience whole', t.where === 'gap' && t.to === 'gary' && t.hop === 1 && await p.evaluate(() => !document.getElementById('node-gary')._frame), t);
  check('the words say so', await p.evaluate(() => document.querySelector('#node-gary + .state').textContent) === 'asleep, waiting outside: seed', await p.evaluate(() => document.querySelector('#node-gary + .state').textContent));
  await shot(p, 'map-far');
  await p.keyboard.press('Tab'); await p.keyboard.press('0');
  check('near again, Gary wakes and has it', await where(p, id, 'gary'), await rec(p, id));
  // A desk that stops answering, as a crashed one does, is started again and has its things.
  const wib = await make(p, 'wib', { kind: 'note', text: 'still here' });
  await p.evaluate(() => { const d = document.getElementById('node-wib'); window.was = d._frame; d.command = function (...a) { return this._frame === was ? new Promise((_, no) => setTimeout(no, 1000)) : WibwobEmbed.all()[1].constructor.prototype.command.apply(this, a); }; });
  check('a crashed desk is started again', await p.until(() => { const d = document.getElementById('node-wib'); return d._frame && d._frame !== was && d.state === 'playing' && gap.ledger.state.desks.wib.here; }));
  check('and has what it had', await p.until(async id => JSON.parse(await document.getElementById('node-wib').command('things')).things.filter(t => t.id === id).length === 1, wib, 8000));
  await p.context().close();

  const r = await open('/embed/gap-map.html?lives=0');
  await ready(r); await awake(r, 'wib');
  const x = await make(r, 'wib');
  await cmd(r, 'wib', 'thing_send', { id: x, to: 'wob' });
  await where(r, x, 'gap');
  await sleep(2000); await r.reload(); await ready(r);
  check('a reload in mid-line: still on its way', (await rec(r, x)).where === 'gap', await rec(r, x));
  check('and it lands once', await where(r, x, 'wob') && await r.until(async x => { const has = async n => JSON.parse(await document.getElementById('node-' + n).command('things')).things.filter(t => t.id === x).length; return await has('wib') === 0 && await has('wob') === 1; }, x, 8000));

  // The keyboard and the bar.
  await r.focus('#map'); await r.keyboard.press('0');
  const cam = () => r.evaluate(() => document.getElementById('world').style.transform), was = await cam();
  await r.keyboard.press('ArrowRight'); await r.keyboard.press('+');
  check('arrows and plus move the map', await cam() !== was);
  await r.keyboard.press('Tab');
  check('Tab goes to a desk and chooses it', await r.evaluate(() => document.activeElement.id === 'node-wib' && document.getElementById('from').value === 'wib'));
  await r.keyboard.press('Enter');
  check('Enter goes in', await r.until(() => document.getElementById('node-wib').entered));
  await r.keyboard.press('Escape');
  check('Esc comes out', await r.until(() => !document.getElementById('node-wib').entered));
  await r.selectOption('#from', 'gary');
  check('the bar offers the ends of its lines only', await r.evaluate(() => [...document.getElementById('to').options].map(o => o.value).join()) === 'wib');
  await r.click('[data-send=beat]');
  check('a desk that sleeps is woken to send', await r.until(() => Object.values(gap.ledger.state.things).some(t => t.kind === 'beat' && t.where === 'wib')));
  await r.context().close();
}

async function phone() {
  const p = await open(MAP.replace('&lives=0', ''), { viewport: { width: 390, height: 780 }, hasTouch: true, isMobile: true });
  await ready(p); await awake(p, 'wib'); await awake(p, 'wob');
  check('phone: Wib and Wob are both in view and up, nothing sticks out', await p.evaluate(() => document.documentElement.scrollWidth <= 390));
  const cdp = await p.context().newCDPSession(p), touch = (type, ...pts) => cdp.send('Input.dispatchTouchEvent', { type, touchPoints: pts.map(([x, y], id) => ({ x, y, id })) });
  const cam = () => p.evaluate(() => new DOMMatrix(document.getElementById('world').style.transform)).then(m => [m.a, m.e, m.f].map(v => +v.toFixed(2)));
  check('Wib sends by rule, and Wob is the first to get it or a neighbour', await p.until(() => Object.values(gap.ledger.state.things).some(t => t.by === 'wib' && t.where === 'gap')));
  await sleep(2500); await shot(p, 'map-phone');
  const a = await cam();
  await touch('touchStart', [200, 200]); await touch('touchMove', [150, 260]); await touch('touchMove', [140, 280]); await touch('touchEnd');
  const b = await cam();
  check('phone: a finger moves the map and enters nothing', b[1] === a[1] - 60 && b[2] === a[2] + 80 && await p.evaluate(() => WibwobEmbed.all().every(d => !d.entered)), [a, b]);
  await touch('touchStart', [150, 300], [250, 300]); await touch('touchMove', [100, 300], [300, 300]); await touch('touchEnd');
  check('phone: two fingers zoom', (await cam())[0] > b[0] * 1.8, await cam());
  await p.tap('#all'); await sleep(300);
  await shot(p, 'map-phone-all');
  await p.context().close();

  const c = await open(MAP.replace('&lives=0', ''), { reducedMotion: 'reduce' });
  await ready(c); await awake(c, 'wib'); await awake(c, 'wob');
  const id = await make(c, 'wib');
  await cmd(c, 'wib', 'thing_send', { id, to: 'wob' });
  await where(c, id, 'gap');
  const cells = new Set();
  for (let i = 0; i < 8; i++) { cells.add(await c.evaluate(() => (document.querySelector('.thing') || { dataset: {} }).dataset.cell)); await sleep(400); }
  check('reduced motion: it does not walk, and nobody sends by rule', cells.size <= 2 && await c.evaluate(() => Object.values(gap.ledger.state.things).every(t => t.by !== 'wib')), [...cells]);
  await c.context().close();
}

try {
  if (arg === '--posters') await posters();
  else await Promise.all([lines(), waits(), phone()]);
} finally { await shut(); }
done();
