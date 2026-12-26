#!/usr/bin/env node
// Desk pictures for an explainer page: type each request into the nano desk page, let the model write its
// program, let the desk run it, and save a picture of the desk.
//
//   node tools/explainer/shoot.js docs/explainers/nano/shots.json [--page dist-web/nano-desk.html] [--only ID]
//   node tools/explainer/shoot.js docs/explainers/nano/shots.json --fragment   (rewrite examples.md only, after editing notes)
//
// shots.json:
//   { "page": "dist-web/nano-desk.html",          optional; read from the repo root
//     "models": [0, 1],                            default models for every shot (index in the page's model menu)
//     "shots": [ { "id": "plan", "request": "open a text editor titled Plan ...",
//                  "models": [0],                  optional, overrides the default
//                  "setup": ["open a cube window"],  optional requests run first (not shown on the page)
//                  "note": "one line shown under the example" } ] }
//
// Writes beside shots.json: <id>-m<k>.png (the desk alone), shots.out.json (program and time per model) and
// examples.md, a fragment for {{include examples.md}} in page.md. The desk is reloaded for every picture, so
// each one starts from an empty desk.
//
// Needs Playwright (require('playwright') or NODE_PATH=$(npm root -g)) and the page from
// tools/local_agent/nano/web/build_demo.py (one file, works offline).
const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');

const ROOT = path.resolve(__dirname, '..', '..');
const args = process.argv.slice(2);
const opt = (name, dflt) => { const i = args.indexOf(name); if (i < 0) return dflt; const v = args[i + 1]; args.splice(i, 2); return v; };
const pageArg = opt('--page', null);
const only = opt('--only', null);
const fragOnly = args.includes('--fragment') ? (args.splice(args.indexOf('--fragment'), 1), true) : false;
const spec = args[0];
if (!spec) { console.error('usage: node tools/explainer/shoot.js SHOTS.json [--page PAGE.html] [--only ID]'); process.exit(2); }

const conf = JSON.parse(fs.readFileSync(spec, 'utf8'));
const outDir = path.dirname(path.resolve(spec));
const page = path.resolve(ROOT, pageArg || conf.page || 'dist-web/nano-desk.html');
if (fragOnly) {
  const out = JSON.parse(fs.readFileSync(path.join(outDir, 'shots.out.json'), 'utf8'));
  for (const s of conf.shots) if (out[s.id]) out[s.id].note = s.note || '';
  fs.writeFileSync(path.join(outDir, 'examples.md'), fragment(conf, out));
  console.log('wrote examples.md'); process.exit(0);
}
if (!fs.existsSync(page)) { console.error(`no page at ${page}: build it with tools/local_agent/nano/web/build_demo.py or pass --page`); process.exit(1); }

async function fresh(browser) {
  const pg = await browser.newPage({ viewport: { width: 1500, height: 820 }, deviceScaleFactor: 1 });
  pg.on('pageerror', e => console.error('page error:', e.message));
  await pg.goto('file://' + page);
  await pg.waitForFunction(() => window.wwdosTerm && window.wwdosTerm.buffer.active.getLine(0).translateToString().length > 0,
    null, { timeout: 60000 });
  await pg.waitForTimeout(1200);
  return pg;
}

async function ask(pg, request) {
  const before = await pg.$$eval('#dlog .prog', n => n.length).catch(() => 0);
  await pg.fill('#din', request);
  await pg.click('#dgo');
  await pg.waitForFunction(() => !document.getElementById('dgo').disabled, null, { timeout: 60000 });
  await pg.waitForTimeout(900);   // animated windows draw a few frames
  const log = await pg.$eval('#dlog', d => d.innerText);
  const last = log.trim().split('\n').filter(l => l.trim()).pop() || '';
  const m = last.match(/^(.*?)\s*\((\d+) ms\)\s*$/);
  return { program: (m ? m[1] : last).trim(), ms: m ? +m[2] : null, newLines: before };
}

(async () => {
  const browser = await chromium.launch();
  const outFile = path.join(outDir, 'shots.out.json');
  const out = fs.existsSync(outFile) ? JSON.parse(fs.readFileSync(outFile, 'utf8')) : {};
  let pg = await fresh(browser);
  const modelNames = await pg.$$eval('#dmodel option', o => o.map(x => x.textContent.trim()));
  for (const shot of conf.shots) {
    if (only && shot.id !== only) continue;
    const res = { request: shot.request, note: shot.note || '', models: {} };
    for (const k of shot.models || conf.models || [0]) {
      await pg.close(); pg = await fresh(browser);
      await pg.selectOption('#dmodel', { index: k });
      for (const s of shot.setup || []) await ask(pg, s);
      const r = await ask(pg, shot.request);
      const box = await pg.$eval('canvas#term', c => { const b = c.getBoundingClientRect(); return { x: b.x, y: b.y, width: b.width, height: b.height }; });
      const png = `${shot.id}-m${k}.png`;
      await pg.screenshot({ path: path.join(outDir, png), clip: box });
      res.models[k] = { name: modelNames[k], program: r.program, ms: r.ms, png };
      console.log(`${shot.id} [${modelNames[k]}] ${r.ms} ms\n  ${r.program}`);
    }
    // One picture is enough when every model wrote the same program.
    const ms = Object.values(res.models);
    if (ms.length > 1 && ms.every(m => m.program === ms[0].program))
      for (const m of ms.slice(1)) { fs.rmSync(path.join(outDir, m.png), { force: true }); m.png = ms[0].png; }
    out[shot.id] = res;
  }
  await browser.close();
  fs.writeFileSync(outFile, JSON.stringify(out, null, 2) + '\n');
  fs.writeFileSync(path.join(outDir, 'examples.md'), fragment(conf, out));
  console.log(`wrote ${outFile} and examples.md`);
})().catch(e => { console.error(e); process.exit(1); });

// The examples section as markdown. The first heading is dropped by {{include}}; the page gives its own.
function fragment(conf, out) {
  const lines = ['# Examples', ''];
  for (const shot of conf.shots) {
    const r = out[shot.id];
    if (!r) continue;
    const ms = Object.values(r.models);
    const same = ms.length > 1 && ms.every(m => m.program === ms[0].program);
    lines.push(`**You type:** "${r.request}"`, '');
    if (same) {
      lines.push(`Both models write the same program (${ms.map(m => `${m.name.replace(/^nano(-big)? \(|\)$/g, '')} in ${m.ms} ms`).join(', ')}):`, '',
        '```', spaced(ms[0].program), '```', '',
        `![the desk after the program ran](${ms[0].png} "${short(r.request)}")`, '');
    } else {
      for (const m of ms) lines.push(`${m.name} (${m.ms} ms):`, '', '```', spaced(m.program), '```', '');
      lines.push(ms.map(m => `![the desk after ${m.name}'s program ran](${m.png} "${m.name}")`).join(' '), '');
    }
    if (r.note) lines.push(r.note, '');
  }
  return lines.join('\n');
}
// One statement per line: a program reads better as a column than as one long line.
function spaced(p) { return p.split(/\s;\s/).map(s => s.trim()).join('\n'); }
function short(s) { return s.length > 60 ? s.slice(0, 57) + '...' : s; }
