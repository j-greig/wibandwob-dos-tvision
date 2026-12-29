// Generative Lab and Contour Studio in a page: every land and every preset draws, and draws what the terminal's build draws.
// usage: node tests/web/studios.mjs [dist-web/wwdos-webgl.html] [picture.png]     about 15 s; run kernel/build-web.sh first
import { createRequire } from 'node:module';
import { execFileSync } from 'node:child_process';
import { mkdtempSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { pathToFileURL } from 'node:url';
import { resolve } from 'node:path';

const { chromium } = createRequire(import.meta.url)('playwright');
const root = new URL('../../', import.meta.url).pathname;
const page = resolve(process.argv[2] || `${root}dist-web/wwdos-webgl.html`);
const frames = `${mkdtempSync(`${tmpdir()}/studios-`)}/frames`;
execFileSync('c++', ['-std=c++14', '-O2', '-o', frames, `${root}tests/studios/frames.cpp`, `${root}app/contour_drawing.cpp`, `${root}app/growth_drawing.cpp`]);
const here = (...args) => execFileSync(frames, args.map(String), { encoding: 'utf8', maxBuffer: 1 << 28 }).split('\x1e').slice(0, -1);
const LANDS = ['archipelago', 'saddle pass', 'ridge valley', 'caldera', 'lone peak', 'meadow', 'twin peaks'];
const PRESETS = ['game-of-life', 'corners-bleed', 'eno-bloom', 'coral-reef', 'mycelium', 'crystal', 'tidal', 'erosion', 'aurora', 'spiral-life', 'random'];

let bad = 0;
const check = (ok, what, more = '') => { bad += !ok; console.log(`${ok ? 'ok   ' : 'WRONG'} ${what}${ok || !more ? '' : `\n${String(more).slice(0, 900)}`}`); };
const browser = await chromium.launch({ executablePath: process.env.CHROME || undefined });
try {
  const p = await browser.newPage({ viewport: { width: 1300, height: 800 } });
  await p.addInitScript(() => { window.heard = []; window.wwdosOpts = { empty: true, answer: (n, t) => window.heard.push(t) }; });
  await p.goto(pathToFileURL(page).href);
  await p.waitForFunction(() => window.wwdosModule?.wwdosCommands, null, { timeout: 30000 });
  const run = (name, args = {}) => p.evaluate(async ([name, args]) => {
    const n = window.heard.length, m = window.wwdosModule;
    m.wwdosCommands.push([name, args]); if (m.wwdosWake) m.wwdosWake();
    for (let i = 0; i < 500 && window.heard.length === n; ++i) await new Promise(r => setTimeout(r, 10));
    return window.heard[n] || '';
  }, [name, args]);
  const text = async id => JSON.parse(await run('window_text', { id })).lines;
  const body = frame => frame.split('\n').slice(1, -1).map(l => l.trimEnd());
  const same = (a, b) => a.length > 5 && a.map(l => l.trimEnd()).join('\n').trimEnd() === b.join('\n').trimEnd();
  let wide = 0, tall = 0;                       // what the lab is asked for in this box; a map is asked for one more each way than it shows
  const box = { x: '1', y: '1', w: '70', h: '24' };

  for (let i = 0; i < LANDS.length; ++i) {
    const a = JSON.parse(await run('open_contour_map', { terrain: LANDS[i], seed: '5', ...box }));
    await p.waitForTimeout(150);
    const got = await text(a.id), want = body(here('contour', got[0].length + 1, got.length + 1, 5, i, 5, 0, 0, 0)[0]);
    wide = got[0].length + 1; tall = got.length;
    check(same(got, want), `${LANDS[i]} is the terminal's`, `${got.join('\n')}\n--\n${want.join('\n')}`);
    await run('close_window', { id: a.id });
  }
  for (const preset of PRESETS) {
    const a = JSON.parse(await run('open_generative_lab', { preset, seed: '5', ...box }));
    await p.waitForTimeout(600);
    await run('gen_lab', { id: a.id, action: 'pause' });
    const info = JSON.parse(await run('gen_lab', { id: a.id, action: 'get_info' })), tick = +(/tick:(\d+)/.exec(info.status) || [])[1];
    const got = await text(a.id), want = tick ? body(here('growth', wide, tall, 5, preset, tick, 0).at(-1)) : ['nothing'];
    check(tick > 1 && same(got, want), `${preset} is the terminal's at tick ${tick}`, `${got.join('\n')}\n--\n${want.join('\n')}`);
    await run('close_window', { id: a.id });
  }
  await run('open_contour_map', { terrain: 'caldera', seed: '5', grow: '1', x: '1', y: '1', w: '72', h: '30' });
  await run('open_generative_lab', { preset: 'coral-reef', seed: '5', x: '75', y: '1', w: '72', h: '30' });
  await p.waitForTimeout(2500);
  if (process.argv[3]) await p.screenshot({ path: process.argv[3] });
} finally { await browser.close(); }
console.log(bad ? `${bad} wrong` : 'all pass');
process.exit(bad ? 1 : 0);
