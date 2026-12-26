// Tells desks what happens outside them (docs/sources.md). It reads, and it tells; it cannot sign or spend.
// usage: node tools/gap/source.mjs [--clock 60] [--tape FILE [--speed 2]] [--house invented [--start SECONDS] [--each SECONDS]]
//          [--house RPC CONTRACT [FROM_BLOCK]] [--every SECONDS] [--once] SOCKET...
import { readFileSync } from 'node:fs';
import { port } from './desk_port.mjs';
import { Follow, chain, clock, node, tape } from '../../embed/gap/sources.js';
import * as house from '../../embed/gap/house.js';

const args = process.argv.slice(2), sources = {}, sockets = [], opt = { start: 0, each: 3600, every: 5, speed: 1 };
const num = s => { if (!Number.isFinite(+s)) throw new Error(`${s} is not a number`); return +s; };
let where = null, played = '';
while (args.length) {
  const a = args.shift();
  if (a === '--clock') sources.clock = clock({ every: num(args.shift()) });
  else if (a === '--tape') played = args.shift();
  else if (a === '--house') where = args[0] === 'invented' ? args.splice(0, 1) : args.splice(0, /^\d+$/.test(args[2] || '') ? 3 : 2);
  else if (a === '--once') opt.once = true;
  else if (['--start', '--each', '--every', '--speed'].includes(a)) opt[a.slice(2)] = num(args.shift());
  else if (a.startsWith('--')) { console.error(`no ${a} here`); process.exit(2); }
  else sockets.push(a);
}
if (played) sources.tape = tape(readFileSync(played, 'utf8'), { speed: opt.speed });
if (where) sources.house = where[0] === 'invented'
  ? chain({ contract: 'invented', ask: node(house.invented({ start: opt.start || Math.floor(Date.now() / 1000) - 60, each: opt.each })), depth: 0, topics: house.topics, means: house.means })
  : chain({ rpc: where[0], contract: where[1], from: +(where[2] || 0), topics: house.topics, means: house.means });
if (!sockets.length || !Object.keys(sources).length) { console.error('usage: node tools/gap/source.mjs --house invented SOCKET...   (more in docs/sources.md)'); process.exit(2); }

const follow = new Follow(sources, { trouble: (name, e) => console.error(`${name}: ${e.message}`) });
for (const s of sockets) follow.add(port(s));
await follow.step();
if (opt.once) process.exit(0);
setInterval(() => follow.step(), opt.every * 1000);
