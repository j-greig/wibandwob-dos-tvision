/* Headless test of <wibwob-desk> (embed/wibwob-embed.js) with the built film page, tfilm/base/film.html.
 *
 * usage: node tests/web/embed.mjs [SHOTS_DIR]     (needs the `playwright` package and its Chromium; about a minute)
 *
 * Serves the repository twice on free ports with python3 -m http.server (the second port is another origin, with no
 * CORS header, so a film page there can only be framed by its address) and stops both by pid. Opens embed/demo.html,
 * embed/mindmap.html and small pages made here. Screenshots at device scale 1 go to SHOTS_DIR when it is given. Exit 0 when every check passes.
 */
import { spawn } from 'node:child_process';
import { createServer } from 'node:net';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
const { chromium } = createRequire(import.meta.url)('playwright');

const ROOT = fileURLToPath(new URL('../..', import.meta.url)), SHOTS = process.argv[2];
const sleep = ms => new Promise(r => setTimeout(r, ms));
const freePort = () => new Promise(r => { const s = createServer().listen(0, '127.0.0.1', () => { const p = s.address().port; s.close(() => r(p)); }); });
const servers = [];
async function serve() {
  const port = await freePort();
  servers.push(spawn('python3', ['-m', 'http.server', String(port), '--bind', '127.0.0.1', '--directory', ROOT], { stdio: 'ignore' }));
  for (let i = 0; i < 50; i++) { try { await fetch(`http://127.0.0.1:${port}/embed/`); return `http://127.0.0.1:${port}`; } catch { await sleep(100); } }
  throw new Error('no server');
}

let failed = 0;
const check = (name, ok, got) => { if (!ok) failed++; console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok && got === undefined ? '' : '  ' + JSON.stringify(got)}`); };

const A = await serve(), B = await serve();
const browser = await chromium.launch();
const errors = [];
async function open(opts, body) {          // body: markup for a page of our own; without it the demo, null for the map
  const ctx = await browser.newContext({ viewport: { width: 1040, height: 760 }, deviceScaleFactor: 1, ...opts });
  const page = await ctx.newPage();
  page.on('pageerror', e => errors.push(e.message));
  page.films = 0;
  page.on('request', r => { if (/film\.html/.test(r.url())) page.films++; });
  // A page of our own is written over a served one (the folder's listing): Chrome does not let a page made by a route reach 127.0.0.1.
  await page.goto(`${A}/embed/${body === undefined ? 'demo.html' : body === null ? 'mindmap.html' : ''}`);
  if (body != null) await page.setContent(`<!doctype html><script src="wibwob-embed.js"></script><style>body{margin:0}</style>${body}`);
  page.until = (f, a, ms = 30000) => page.waitForFunction(f, a, { timeout: ms, polling: 50 }).then(() => true, () => false);
  page.shot = n => SHOTS ? page.screenshot({ path: `${SHOTS}/${n}.png` }) : null;
  return page;
}
const STAGE = 'stage="hello.stage.txt" cols="80" rows="32" cell="8"';

try {
  // ---- the demo page: a film, a desk that waits, twelve nodes ----
  let p = await open();
  await p.evaluate(() => {
    window.most = 0; window.keys = 0;
    (function watch() { most = Math.max(most, WibwobEmbed.live().length); requestAnimationFrame(watch); })();
    addEventListener('keydown', () => keys++);
  });
  check('the film in view gets ready', await p.until(() => film.state === 'playing'));
  check('nothing else has loaded', await p.evaluate(() => WibwobEmbed.live().length === 1 && desk.state === 'poster'));
  check('its clock runs', await p.until(() => film._t > 1));
  const f = await p.evaluate(async () => ({ rows: (await film.text()).split('\n').length, box: film._frame.style.cssText, w: film.clientWidth }));
  check('80 x 32 cells at one device pixel each, unscaled', f.rows === 32 && f.w === 640 && !/scale/.test(f.box), f);
  check('the light <pre> holds the screen as text', await p.evaluate(() => film.querySelector('pre').textContent.includes('the island')));
  check('run: a good line, a bad line', JSON.stringify(await p.evaluate(async () => [await film.run('open t 2 22 20 5 cyan |hello'), await film.run('nonsense')])) === '["","unknown command: nonsense"]');
  check('windows() lists the new window', await p.until(async () => (await film.windows()).some(w => w.name === 't')));
  await p.shot('film');
  check('it loops', await p.until(() => film._t > 8) && await p.until(() => film._t < 2));

  await p.mouse.move(300, 300);
  await p.mouse.wheel(0, 200);
  check('the wheel over a live desk scrolls the page', await p.until(() => scrollY > 100));
  await p.evaluate(() => desk.scrollIntoView({ block: 'center' }));
  await sleep(700);
  check('a poster in view loads nothing', await p.evaluate(() => desk.state === 'poster' && !desk._frame));
  await p.shot('poster');
  await p.click('#desk');
  check('a click starts the desk and enters it', await p.until(() => desk.entered));
  check('the desk has the keyboard', await p.evaluate(() => desk.shadowRoot.activeElement.tagName) === 'IFRAME');
  await p.keyboard.press('Alt+f');
  check('a key opens its File menu', await p.until(async () => (await desk.text()).includes('Play / Pause')));
  await p.shot('desk-entered');
  const y = await p.evaluate(() => scrollY);
  check('the page hears none of its keys', await p.evaluate(() => keys) === 0);
  await p.hover('#desk');
  await p.mouse.wheel(0, 120);
  check('the wheel over an entered desk still scrolls the page', await p.until(v => Math.abs(scrollY - v) > 60, y));
  await p.keyboard.press('Escape');
  check('Esc releases it', await p.until(() => !desk.entered && document.activeElement === desk));
  await p.keyboard.press('Tab');
  check('Tab then moves on in the page', await p.evaluate(() => keys > 0 && document.activeElement !== desk), await p.evaluate(() => document.activeElement.id));
  await p.evaluate(() => desk.shadowRoot.querySelector('button').focus({ preventScroll: true }));
  await p.keyboard.press('Enter');
  check('Enter on it enters again', await p.until(() => desk.entered));
  await p.mouse.click(5, 380);
  check('a click beside it releases it', await p.until(() => !desk.entered), y);

  await p.evaluate(() => map.scrollIntoView({ block: 'center' }));
  check('three nodes run', await p.until(() => [...map.children].filter(d => d.state === 'playing').length === 3));
  const ran = await p.evaluate(() => [...map.children].filter(d => d._frame).map(d => d.id));
  await p.click('#n12');
  await p.keyboard.press('Escape');
  check('a clicked node runs', await p.until(() => n12.state === 'playing'));
  await p.click('#n1');
  check('and another', await p.until(() => n1.state === 'playing' && n1.entered));
  await sleep(1500);
  const left = await p.evaluate(ids => ids.map(i => document.getElementById(i)).find(d => !d._frame && d.hasAttribute('data-still')).id, ran);
  check('a node that made room keeps its picture, its text and its time', await p.evaluate(i => { const d = document.getElementById(i);
    return d._pre.style.backgroundImage.startsWith('url("data:image/png') && d._pre.textContent.includes('the island') && d._t > 0; }, left), left);
  await p.shot('nodes');
  for (let i = 0; i < 6; i++) { await p.mouse.wheel(0, i % 2 ? 900 : -900); await sleep(300); }
  check('never more than three live', await p.evaluate(() => most) === 3, await p.evaluate(() => most));
  await p.evaluate(() => { WibwobEmbed.maxLive = 1; });
  check('a smaller budget holds at once', await p.until(() => WibwobEmbed.live().length === 1, null, 3000));
  check('the page fetched the engine once', p.films === 1, p.films);
  await p.context().close();

  // ---- lazy, off-screen, ended ----
  p = await open({}, `<wibwob-desk id="a" ${STAGE} label="A"></wibwob-desk><div style="height:3000px"></div><wibwob-desk id="b" ${STAGE} autoplay></wibwob-desk>`);
  await sleep(1500);
  check('no request before a click or a scroll', p.films === 0, p.films);
  await p.evaluate(() => { window.ended = 0; b.addEventListener('ended', () => ended++); b.scrollIntoView(); });
  check('scrolled into view it starts', await p.until(() => b.state === 'playing' && b._t > 2));
  await p.evaluate(() => scrollTo(0, 0));
  check('off-screen it pauses', await p.until(() => b.state === 'paused'));
  check('and is let go after a while', await p.until(() => !b._frame, null, 8000));
  const t = await p.evaluate(() => b._t);
  await p.evaluate(() => b.scrollIntoView());
  check('back in view it resumes where it was', await p.until(() => b.state === 'playing') && await p.evaluate(() => b._t) >= t - 0.2, t);
  check('it ends', await p.until(() => b.state === 'ended' && ended === 1));
  await p.evaluate(() => b.play());
  check('play() starts it over', await p.until(() => b.state === 'playing' && b._t < 2));
  await p.context().close();

  // ---- reduced motion, errors, zoom ----
  p = await open({ reducedMotion: 'reduce' }, `<wibwob-desk id="a" ${STAGE} autoplay></wibwob-desk>`);
  await sleep(1500);
  check('reduced motion: autoplay waits', p.films === 0);
  await p.click('#a');
  check('reduced motion: a click still plays', await p.until(() => a.state === 'playing'));
  await p.context().close();

  p = await open({}, `<wibwob-desk id="a" src="nope.html"></wibwob-desk>`);
  await p.evaluate(() => { a.addEventListener('error', e => { window.said = e.detail.message; }); a.play(); });
  check('a missing page is an error event', await p.until(() => a.state === 'error' && /404/.test(said)));
  await p.context().close();

  p = await open({}, `<div id="world" style="transform-origin:0 0;transform:scale(.25)"><wibwob-desk id="a" ${STAGE} min-cell="4" autoplay></wibwob-desk></div>`);
  await sleep(1500);
  check('zoomed out below min-cell it stays a poster', p.films === 0 && await p.evaluate(() => a.state) === 'poster');
  await p.evaluate(() => { world.style.transform = 'scale(1)'; });
  check('zoomed in it runs', await p.until(() => a.state === 'playing'));
  await p.evaluate(() => { world.style.transform = 'scale(.25)'; });
  check('zoomed out again it pauses', await p.until(() => a.state === 'paused'));
  await p.context().close();

  // ---- the map example: thirty nodes, none live from afar, four when near ----
  p = await open({}, null);
  await p.until(() => window.mapText);
  await sleep(1500);
  check('thirty nodes from afar: none runs, nothing loads', p.films === 0 && await p.evaluate(() => WibwobEmbed.all().length === 30 && WibwobEmbed.live().length === 0));
  await p.shot('map-far');
  await p.evaluate(() => { window.most = 0; (function watch() { most = Math.max(most, WibwobEmbed.live().length); requestAnimationFrame(watch); })(); });
  await p.mouse.move(300, 300);
  await p.mouse.wheel(0, -500);
  check('zoomed in, four run', await p.until(() => WibwobEmbed.live().filter(d => d.state === 'playing').length === 4));
  await sleep(700);
  await p.shot('map-near');
  check('the map reads as text', await p.evaluate(async () => { const t = await mapText(); return t.includes('the island') && t.includes('## Node 29 (poster)') && t.includes('a page can hold a desk'); }));
  await p.mouse.down(); await p.mouse.move(100, 200, { steps: 5 }); await p.mouse.up();
  check('dragging the map enters no node', await p.evaluate(() => WibwobEmbed.all().every(d => !d.entered)));
  for (let i = 0; i < 4; i++) { await p.mouse.wheel(0, i % 2 ? -400 : 500); await sleep(400); }
  check('never more than four', await p.evaluate(() => most) === 4, await p.evaluate(() => most));
  await p.context().close();

  // ---- a page with a screen and no stage: a stand-in for the browser desktop, as one of another make ----
  p = await open({}, '');
  await p.route('**/embed/standin.html', r => r.fulfill({ contentType: 'text/html', body: `<meta charset="utf-8"><title>x</title><body><script>
    window.wwdosTerm = { cols: 80, rows: 2, buffer: { active: { getLine: y => ({ translateToString: () => 'row ' + y }) } } };</script>` }));
  await p.evaluate(() => { document.body.innerHTML = '<wibwob-desk id="a" src="standin.html"></wibwob-desk>'; a.play(); });
  check('no stage (stand-in): ready, its text is read, run says why not', await p.until(() => a.state === 'playing') &&
    await p.evaluate(async () => await a.text() === 'row 0\nrow 1' && await a.run('open') === 'this page has no stage'));
  await p.context().close();

  // ---- the browser desktop (embed/desk): boot and command() ----
  p = await open({}, '');
  await p.evaluate(() => {
    const desk = (id, text) => WibwobEmbed.create({ id, label: id, src: 'desk/wwdos-webgl.html', cols: 80, rows: 25, cell: 6, muted: true,
      boot: { empty: true, files: { '/desk/HELLO.TXT': text }, commands: [['open_text', { path: '/desk/HELLO.TXT', x: 5, y: 3, w: 30, h: 8 }]] } });
    document.body.append(desk('a', 'the first </script> desk'), desk('b', 'the second desk'));
  });
  const say = () => p.evaluate(() => a.command('things').then(() => 'answered', e => e.message));
  check('command: a poster refuses', await say() === 'the desk is not live');
  await p.evaluate(() => { a.play(); });
  check('command: a desk that is still loading refuses', await p.until(() => a.state === 'loading') && await say() === 'the desk is not live');
  await p.evaluate(() => { b.play(); });
  check('boot: each desk opens its own file', await p.until(() => a.state === 'playing' && b.state === 'playing') &&
    await p.until(async () => (await a.text()).includes('the first </script> desk') && (await b.text()).includes('the second desk')), await p.evaluate(() => a.state + ' ' + b.state));
  check('boot: its own answers are not handed to anybody', await p.evaluate(async () => JSON.parse(await a.command('get_state')).windows.length) === 1);
  // A third frame claims to answer everything, all the time.
  await p.evaluate(() => new Promise(done => {
    const f = document.createElement('iframe');
    f.srcdoc = '<script>setInterval(() => { for (let n = 1; n < 200; n++) parent.postMessage({ wwdos: "answer", n, text: "forged" }, "*"); }, 5)</' + 'script>';
    window.forged = 0; addEventListener('message', e => { if (e.data.text === 'forged' && ++forged === 1) done(); });
    document.body.append(f);
  }));
  const got = await p.evaluate(async () => {
    const ask = (d, i) => d.command('nosuch_' + d.id + i).then(t => t.includes('nosuch_' + d.id + i) && !t.includes('nosuch_' + d.id + (i + 1)));
    return Promise.all(Array.from({ length: 60 }, (_, i) => ask(i % 2 ? a : b, i)));
  });
  check('command: sixty at once to two desks, each asker gets its own answer', got.length === 60 && got.every(Boolean), got.filter(x => !x).length);
  check('command: answers from another frame are ignored', await p.evaluate(() => forged > 199 && a._calls.size === 0), await p.evaluate(() => forged));
  const gone = await p.evaluate(async () => {
    window.slept = 0; let last = '';
    a.addEventListener('sleep', e => { slept++; e.detail.waitUntil(a.command('things').then(t => { last = t; })); });
    await a.stop();
    const from = performance.now(); b.play(); const asked = b.command('things'); b.remove();
    return { slept, last, state: a.state, why: await asked.catch(e => e.message), ms: performance.now() - from };
  });
  check('sleep: the page has a last word with the desk before it goes', gone.slept === 1 && /^\{"ok":true/.test(gone.last) && gone.state === 'poster', gone);
  check('command: whoever still waits hears at once that the desk has gone', gone.why === 'the desk went to sleep' && gone.ms < 500);
  await p.shot('desktops');
  await p.context().close();

  // ---- other device scales keep the grid; sound waits for the visitor ----
  for (const dpr of [1.5, 2]) {
    p = await open({ deviceScaleFactor: dpr }, `<wibwob-desk id="a" ${STAGE} autoplay></wibwob-desk>`);
    await p.until(() => a.state === 'playing');
    const g = await p.frames()[1].evaluate(() => { const c = document.getElementById('term'), r = c.getBoundingClientRect(); return [wwdosTerm.cols, wwdosTerm.rows, c.width / 640, r.width * devicePixelRatio / c.width]; });
    check(`device scale ${dpr}: 80 x 32, one canvas pixel per device pixel`, g[0] === 80 && g[1] === 32 && g[2] % 1 === 0 && Math.abs(g[3] - 1) < 1e-3, g);
    await p.context().close();
  }
  p = await open({}, `<wibwob-desk id="a" cols="80" rows="32" cell="8" autoplay></wibwob-desk><script>a.scene = {
    files: { 'stage.txt': 'clock 8\\nsize 80 30\\n@0 open w 5 5 20 6 cyan |sound\\n@1 gate\\n@9 end\\n' }, scene: 'size 80 30\\n', sfx: { open: { f: [440, 220], ms: 50 } } };</script>`);
  await p.until(() => a._t > 1);
  const audio = () => p.frames()[1].evaluate(() => (wwdosStage.audio() || { state: 'none' }).state);
  check('before a click there is no sound', (await audio()) !== 'running', await audio());
  await p.click('#a');
  await sleep(800);
  check('the entering click is enough to allow it', (await audio()) === 'running', await audio());
  const iso = await p.evaluate(() => { const f = a._frame; return [f.getAttribute('sandbox'), f.contentDocument === null]; });
  const inside = await p.frames()[1].evaluate(() => { const r = [origin]; try { r.push(parent.document.title); } catch { r.push('closed'); } try { r.push(document.cookie); } catch { r.push('closed'); } return r; });
  check('neither side can reach into the other', iso[0] === 'allow-scripts' && iso[1] && inside.join() === 'null,closed,closed', inside);
  await p.context().close();

  // ---- a film page of another origin, framed by its address ----
  p = await open({}, `<wibwob-desk id="a" src="${B}/tfilm/base/film.html" cols="80" rows="32" cell="8"></wibwob-desk>`);
  await p.evaluate(() => { a.addEventListener('ready', e => { window.how = e.detail; }); a.play(); });
  check('another origin: ready, without the hook', await p.until(() => window.how) && await p.evaluate(() => how.bridge && !how.hooked), await p.evaluate(() => how));
  check('another origin: run and text still work', await p.evaluate(async () => await a.run('open t 2 2 24 6 cyan |across') === '') && await p.until(async () => (await a.text()).includes('across')));
  await p.evaluate(() => a.shadowRoot.querySelector('button').focus());
  await p.keyboard.press('Enter');
  check('another origin: the keyboard cannot get caught in it', await p.evaluate(() => !a.entered));
  await p.click('#a');
  check('another origin: the mouse can enter', await p.evaluate(() => a.entered));
  await p.mouse.click(900, 700);
  check('another origin: a click beside it leaves', await p.until(() => !a.entered));
  await p.shot('other-origin');
  await p.context().close();

  check('no page errors', errors.length === 0, errors.length ? errors : undefined);
} finally {
  await browser.close();
  servers.forEach(s => s.kill());
}
console.log(failed ? `${failed} failed` : 'all passed');
process.exit(failed ? 1 : 0);
