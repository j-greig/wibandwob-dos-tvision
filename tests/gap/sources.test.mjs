// State from outside: sources, and the telling of it to desks. usage: node --test tests/gap/sources.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { Follow, chain, clock, event, neighbours, node, tape } from '../../embed/gap/sources.js';
import * as house from '../../embed/gap/house.js';
import { read } from '../../embed/gap/wire.js';

const logs = house.invented({ start: 1000, each: 100 });
const desk = () => { const d = { heard: [], up: true, run: async (name, a) => { if (!d.up) throw new Error('gone'); assert.equal(name, 'outside'); d.heard.push(a); return 'ok'; } }; return d; };

test('an invented house is told as it happens, each thing once', async () => {
  let now = 1000;
  const d = desk(), f = new Follow({ house: chain({ contract: 'x', ask: node(logs, { now: () => now }), depth: 0, ...house, wait: 0 }) }).add(d.run);
  await f.step();
  assert.deepEqual(d.heard, [{ what: 'woke', of: '1', at: 1000, n: 1, from: 'house' }]);
  now = 1150; await f.step(); await f.step();
  assert.deepEqual(d.heard.map(e => e.what + e.of), ['woke1', 'room1', 'woke2', 'room2'].slice(0, d.heard.length));
  now = 1e6; await f.step();
  assert.equal(d.heard.filter(e => e.what === 'woke').length, 12);
  assert.deepEqual(d.heard.map(e => e.n), d.heard.map((_, i) => i + 1));
});

test('a desk that was away, and one that comes late, are told the rest', async () => {
  let k = 0;
  const f = new Follow({ x: async () => [event('did', { value: ++k, at: k, n: k })] }), a = desk(), b = desk();
  f.add(a.run); await f.step();
  a.up = false; await f.step(); a.up = true; f.add(b.run); await f.step();
  assert.deepEqual(a.heard.map(e => e.n), [1, 2, 3]);
  assert.deepEqual(b.heard.map(e => e.n), [1, 2, 3]);
});

test('a source in trouble does not stop the others', async () => {
  const d = desk(), said = [];
  await new Follow({ bad: async () => { throw new Error('no'); }, good: async () => [event('x', { at: 1, n: 1 })] }, { trouble: n => said.push(n) }).add(d.run).step();
  assert.equal(d.heard.length, 1); assert.deepEqual(said, ['bad']);
});

test('a block that was replaced is taken back', async () => {
  let list = logs.slice(0, 3);
  const all = () => node(list, { now: () => 1e6 }), d = desk();
  const f = new Follow({ house: chain({ contract: 'x', ask: (...a) => all()(...a), depth: 0, ...house, wait: 0 }) }).add(d.run);
  await f.step();
  const before = d.heard.length;
  list = [...logs.slice(0, 2), { ...house.set(1, '01000000'), blockNumber: logs[2].blockNumber, blockHash: '0xother', logIndex: '0x0', blockTimestamp: logs[2].blockTimestamp }];
  await f.step();
  const after = d.heard.slice(before);
  if (after.length) { assert.equal(after[0].what, 'again'); assert.equal(after.at(-1).value, '01000000'); }
  assert.ok(after.length, 'the change was noticed');
});

test('a clock, a tape and the neighbours say things the same way', async () => {
  let now = 59;
  const c = clock({ every: 60, now: () => now });
  assert.deepEqual(await c(), []);
  now = 61; assert.deepEqual(await c(), [{ t: 'event', what: 'tick', value: '00:01', at: 60, n: 1 }]);
  now = 0;
  const t = tape('{"version":2}\n[1,"m","a mark"]\n[2,"o","x"]\n[3,"c",{"by":"wib","name":"open_verse"}]\nbroken', { now: () => now });
  now = 2; assert.deepEqual((await t()).map(e => [e.what, e.value, e.n]), [['mark', 'a mark', 1]]);
  now = 9; assert.deepEqual((await t()).map(e => [e.what, e.of, e.value]), [['did', 'wib', 'open_verse']]);
  const gap = { state: { receipts: [] } }, n = neighbours(gap);
  gap.state.receipts.push({ n: 4, from: 'a', to: 'b', name: 'egg', at: 5000 });
  assert.deepEqual(await n(), [{ t: 'event', what: 'crossed', of: 'a', to: 'b', value: 'egg', at: 5, n: 4 }]);
  assert.deepEqual(await n(), []);
});

test('an event is a message that desks may send each other', () => {
  const m = event('room', { of: 3, value: '02050300', at: 1766714400, n: 7 });
  assert.deepEqual(read(JSON.stringify(m)), m);
});

test('nothing in a source can sign or send', () => {
  for (const f of ['chain', 'sources', 'house']) assert.doesNotMatch(readFileSync(new URL(`../../embed/gap/${f}.js`, import.meta.url), 'utf8'), /eth_send|personal_|privateKey|eth_sign/);
});
