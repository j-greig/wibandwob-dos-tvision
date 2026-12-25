/* The example page of the Gap (embed/gap.html) in a headless browser, with real browser desks.
 *
 * usage: node tests/gap/page.mjs [SHOTS_DIR]     (needs `playwright` and its Chromium, and ffmpeg for the video; about a minute)
 */
import { spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { check, done, launch, ROOT, sleep } from './browser.mjs';

const { open, shut } = await launch(), SHOTS = process.argv[2];
const shot = (p, n, more) => SHOTS && p.screenshot({ path: `${SHOTS}/${n}.png`, ...more });
const cmd = (p, n, c, a) => p.evaluate(([n, c, a]) => document.getElementById('desk-' + n).command(c, a), [n, c, a]);
const up = async (p, n) => {       // before the page's script has run, window.gap is the element with that id
  const ok = await p.until(n => window.gap && gap.ledger && gap.ledger.state.order.filter(o => gap.ledger.state.desks[o].here).length >= n, n);
  if (!ok) console.log('     not up:', JSON.stringify(await p.evaluate(() => [document.body.dataset.ready, document.hidden, window.WibwobEmbed && WibwobEmbed.all().map(d => [d.id, d.state, d._seen, d._hears, d._hint.textContent])])));
  return ok;
};
const rec = (p, id) => p.evaluate(id => gap.ledger.state.things[id], id);
const where = (p, id, at, ms) => p.until(([id, at]) => (gap.ledger.state.things[id] || {}).where === at, [id, at], ms);
const lies = (p, n, id) => p.until(async ([n, id]) => JSON.parse(await document.getElementById('desk-' + n).command('things')).things.some(t => t.id === id && t.mode === 'lying'), [n, id], 15000);
const holds = (p, id) => p.evaluate(async id => {
  const out = [];
  for (const n of gap.ledger.state.order) if (JSON.parse(await document.getElementById('desk-' + n).command('things')).things.some(t => t.id === id && t.mode !== 'held')) out.push(n);
  return out.join();
}, id);
async function make(p, n) { const id = JSON.parse(await cmd(p, n, 'thing_make', { kind: 'seed', by: 'you', x: 60, y: 20 })).id; await lies(p, n, id); return id; }

async function four() {
  const p = await open('/embed/gap.html?desks=4&lives=0&fresh', { viewport: { width: 1500, height: 1300 } });
  check('?desks=4: four desks are up, in the order they are laid out', await up(p, 4) && await p.evaluate(() => gap.ledger.state.order.join()) === 'wib,wob,niff,gary');
  // A shut door: it waits, turns round, and comes home.
  await p.evaluate(() => { gap.ledger.times.cross = 2500; gap.ledger.times.patience = 9000; });
  await cmd(p, 'niff', 'gap_door', { open: 0 });
  check('the words under it say the door is shut', await p.until(() => /^door shut/.test(document.querySelector('#desk-niff ~ .state').textContent), null, 5000));
  const id = await make(p, 'gary');
  await cmd(p, 'gary', 'thing_send', { id, to: 'niff' });
  check('a shut door: it is in the gap', await where(p, id, 'gap'));
  check('and waits on the bench', await p.until(() => document.querySelectorAll('#bench .thing').length === 1, null, 12000), await rec(p, id));
  await shot(p, 'page-four');
  check('it comes home, and is only there', await where(p, id, 'gary', 20000) && await holds(p, id) === 'gary', await holds(p, id));
  await p.context().close();
}

async function files() {
  const p = await open('/embed/gap.html?desks=gap/example/desks.json&lives=0&fresh', { viewport: { width: 1500, height: 1300 } });
  check('?desks=FILE: three desks are up', await up(p, 3));
  const types = async n => JSON.parse(await cmd(p, n, 'get_state')).windows.map(w => w.type);
  check('the picture is a window of type ascii_image', (await types('wib')).includes('ascii_image'), await types('wib'));
  const ball = async () => (await p.evaluate(() => document.getElementById('desk-wob').text())).split('\n').find(l => l.includes('(d)')) || '';
  const seen = new Set();
  for (let i = 0; i < 12; i++) { seen.add((await ball()).indexOf('(d)')); await sleep(250); }
  check('the film in frames plays', seen.size > 2, [...seen]);
  check('the film page beside them starts at a click', await p.evaluate(() => { const d = [...document.querySelectorAll('wibwob-desk')].at(-1); d.play(); window.beside = d; return !d.id; }) && await p.until(() => beside.state === 'playing'));
  check('and no desk went to sleep for it', await p.evaluate(() => gap.ledger.state.order.every(o => gap.ledger.state.desks[o].here)), await p.evaluate(() => WibwobEmbed.live().length));
  await shot(p, 'page-files', { fullPage: true });
  await p.context().close();
}

async function beside() {
  const dir = mkdtempSync(join(tmpdir(), 'gap-page-'));
  try {
    const made = spawnSync('ffmpeg', ['-v', 'error', '-f', 'lavfi', '-i', 'testsrc=size=160x90:rate=5:duration=1', '-c:v', 'libvpx-vp9', join(dir, 'a.mp4')]);
    const film = !made.error && made.status === 0;
    writeFileSync(join(dir, 'list.json'), JSON.stringify([{ name: 'one' }, ...(film ? [{ beside: 'a.mp4', label: 'a video' }] : []), { beside: 'p.png', label: 'a picture' }]));
    writeFileSync(join(dir, 'p.png'), readFileSync(ROOT + 'embed/gap/example/picture.png'));
    const type = f => f.endsWith('json') ? 'application/json' : f.endsWith('mp4') ? 'video/mp4' : 'image/png';
    const p = await open('/embed/gap.html?desks=tmp-page/list.json&lives=0&fresh', {}, page => page.route('**/tmp-page/*', r => { const f = r.request().url().split('/').pop(); return r.fulfill({ contentType: type(f), body: readFileSync(join(dir, f)) }); }));
    check('beside: the desk is up alone', await up(p, 1) && await p.evaluate(() => gap.ledger.state.order.join()) === 'one');
    if (film) check('an mp4 is a video with controls, and can play', await p.until(() => { const v = document.querySelector('video'); return v && v.controls && v.readyState >= 1 && v.videoWidth === 160; }, null, 10000), await p.evaluate(() => { const v = document.querySelector('video'); return v && [v.readyState, v.error && v.error.message]; }));
    else console.log('skip an mp4: no ffmpeg with libvpx-vp9');
    check('a png is a picture with its label', await p.until(() => { const i = document.querySelector('img.plain'); return i && i.naturalWidth > 0 && i.alt === 'a picture'; }, null, 5000));
    await shot(p, 'page-beside', { fullPage: true });
    await p.context().close();
  } finally { rmSync(dir, { recursive: true }); }
}

async function reload() {
  const p = await open('/embed/gap.html?desks=2&lives=0', { viewport: { width: 1500, height: 900 } });
  await up(p, 2);
  const [stays, goes, held] = [await make(p, 'wob'), await make(p, 'wib'), await make(p, 'wib')];
  // The desk hears of the row a round after the page does.
  for (let i = 0, a = ''; i < 20 && !a.startsWith('{'); i++) { a = await cmd(p, 'wib', 'thing_send', { id: goes, to: 'wob' }); if (i) console.log('     sent again after:', a.slice(0, 70)); if (!a.startsWith('{')) await sleep(200); }
  await where(p, goes, 'gap');
  await cmd(p, 'wib', 'thing_send', { id: held, to: 'wob' });     // and one that has only just set out
  await sleep(300); await cmd(p, 'wib', 'gap_door', { open: 0 }); await p.until(() => /"open":false/.test(localStorage['wibwob-gap:wib,wob']));
  await p.reload(); await up(p, 2);
  check('a door that was shut is shut after a reload', JSON.parse(await cmd(p, 'wib', 'gap_state')).door === 'shut');
  check('a reload in mid-crossing: it is still in the gap', (await rec(p, goes)).where === 'gap', await rec(p, goes));
  check('and lands', await where(p, goes, 'wob'));
  await sleep(1500);
  const at = {};
  for (const [k, id] of Object.entries({ stays, goes, held })) at[k] = `${(await rec(p, id)).where} / ${await holds(p, id)}`;
  check('nothing is lost or doubled', at.stays === 'wob / wob' && at.goes === 'wob / wob' && /^(wib \/ wib|gap \/ |wob \/ wob)$/.test(at.held), at);
  await p.context().close();
}

async function phone() {
  const p = await open('/embed/gap.html?desks=3&fresh', { viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true });
  check('phone width: the desks come up', await up(p, 1));
  await sleep(3000);
  const wide = await p.evaluate(() => [document.documentElement.scrollWidth, ...[...document.querySelectorAll('wibwob-desk')].map(d => Math.round(d.getBoundingClientRect().right))]);
  check('phone width: nothing sticks out', wide.every(w => w <= 390), wide);
  const small = await p.evaluate(() => [...document.querySelectorAll('button, select')].filter(b => { const r = b.getBoundingClientRect(); return r.height && r.height < 32; }).length);
  check('phone width: buttons are 32 px high or more', small === 0, small);
  await shot(p, 'page-phone');
  await p.evaluate(() => scrollTo(0, 1e6)); await sleep(800);
  await shot(p, 'page-phone-end');
  await p.context().close();
}

try { await Promise.all([four(), files().then(beside), reload().then(phone)]); } finally { await shut(); }
done();
