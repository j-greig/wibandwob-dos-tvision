#!/usr/bin/env node
/* Links desks that run in terminals on this machine through one Gap (docs/crossings.md).
 *
 * usage: node tools/gap/hub.mjs wib=/tmp/wibwob_wib.sock wob=/tmp/wibwob_wob.sock [--ledger FILE] [--every MS] [--cross MS] [--patience MS] [--board 1]
 *
 * The desks stand in a row in the order given. The ledger is a file (default ~/.wwdos/GAP.JSON), so the hub and the desks may be
 * stopped and started in any order and there is still one of everything. Prints a line for each crossing. Ctrl+C stops it;
 * what is between two desks then waits in the ledger. --board 1 joins the desks' message boards as well (docs/board.md).
 */
import { connect } from 'node:net';
import { existsSync, mkdirSync, readFileSync, renameSync, writeFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { dirname, join } from 'node:path';
import { Gap, says } from '../../embed/gap/gap.js';
import { Board } from '../../embed/gap/board.js';

const args = process.argv.slice(2), desks = [], opts = { ledger: join(process.env.WWDOS_HOME || join(homedir(), '.wwdos'), 'GAP.JSON'), every: 200 };
for (let i = 0; i < args.length; i++) {
  if (args[i] === '--board' && !/^[01]$/.test(args[i + 1])) opts.board = 1;
  else if (args[i].startsWith('--')) opts[args[i].slice(2)] = args[++i];
  else if (args[i].includes('=')) desks.push(args[i].split(/=(.*)/s).slice(0, 2));
}
if (desks.length < 2) { console.error('usage: node tools/gap/hub.mjs name=/path/to/socket name=/path/to/socket ... [--ledger FILE]'); process.exit(2); }

const run = path => (name, kv) => new Promise((done, fail) => {
  const s = connect(path), got = [];
  s.setTimeout(3000, () => s.destroy(new Error('no answer')));
  s.on('connect', () => s.write([`cmd:${name}`, ...Object.entries(kv).map(([k, v]) => `${k}=${encodeURIComponent(v)}`)].join(' ') + '\n'));
  s.on('data', d => got.push(d)).on('end', () => done(Buffer.concat(got).toString().trim())).on('error', fail);
});
const save = state => { mkdirSync(dirname(opts.ledger), { recursive: true }); writeFileSync(opts.ledger + '.tmp', JSON.stringify(state)); renameSync(opts.ledger + '.tmp', opts.ledger); };

const times = {};
for (const k of ['cross', 'patience', 'away', 'lost']) if (opts[k]) times[k] = +opts[k];
const saved = existsSync(opts.ledger) ? JSON.parse(readFileSync(opts.ledger, 'utf8')) : undefined;
let told = saved && saved.receipts.length ? saved.receipts.at(-1).n : 0;
const gap = new Gap({ saved, save, times, changed: s => { for (const r of s.receipts) if (r.n > told) { told = r.n; console.log(says(r)); } } });
for (const [name, path] of desks) gap.add(name, run(path));
console.log(`the gap is open between ${desks.map(d => d[0]).join(', ')}`);

const beat = setInterval(() => gap.step(), +opts.every);
if (+opts.board) {
  const board = new Board();
  for (const [name, path] of desks) board.add(name, run(path));
  setInterval(() => board.step(), 1000);
}
for (const sig of ['SIGINT', 'SIGTERM']) process.on(sig, () => { clearInterval(beat); save(gap.ledger.state); process.exit(0); });
