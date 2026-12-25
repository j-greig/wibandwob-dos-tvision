// The signs and answers of tokens on chain (embed/gap/chain.js, docs/chain-signs.md), without a desktop and without a network.
// usage: node --test tests/gap/chain.test.mjs        (under a second)
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { DAY, QUIET, TRANSFER, View, events, label, nearest, read, signs } from '../../embed/gap/chain.js';

const pad = n => '0x' + BigInt(n).toString(16).padStart(64, '0');
const log = (token, block, time, { from = 1, to = 2, index = 0, hash = 'h' + block, ...more } = {}) => ({ topics: [TRANSFER, pad(from), pad(to), pad(token)], blockNumber: '0x' + block.toString(16), blockHash: hash, logIndex: '0x' + index.toString(16), transactionHash: '0xt' + block, time, ...more });
const mint = (token, block, time, more) => log(token, block, time, { from: 0, ...more }), burn = (token, block, time, more) => log(token, block, time, { to: 0, ...more });
const short = list => list.map(s => s.kind + s.about), names = list => list.map(e => e.kind + e.token);

test('a block that was replaced takes its events with it', () => {
  const a = log(1, 20, 200, { hash: 'a' });
  assert.deepEqual(names(events([mint(1, 10, 100), a, { ...a, removed: true }])), ['woke1']);
  assert.deepEqual(names(events([mint(1, 10, 100), a, { ...a, removed: true }, a])), ['woke1', 'moved1'], 'and it can come back');
  assert.deepEqual(names(events([a, log(2, 20, 201, { hash: 'b', index: 3 })])), ['moved2'], 'another block at the same height puts out the first');
  assert.deepEqual(names(events([a, log(2, 20, 201, { hash: 'b' }), { ...a, removed: true }])), ['moved2'], 'a late notice does not touch the new block');
});

test('two events in one block keep their order, and the last one counts', () => {
  const list = events([log(3, 20, 200, { index: 2 }), mint(3, 20, 200, { index: 1 }), mint(1, 10, 100)]);
  assert.deepEqual(names(list), ['woke1', 'woke3', 'moved3']);
  assert.deepEqual(short(signs('1', list, 200)), ['light#3', 'hum#3']);
  const pair = events([mint(5, 10, 100, { index: 0 }), mint(6, 10, 100, { index: 1 })]);
  assert.deepEqual([short(signs('5', pair, 100)), short(signs('6', pair, 100))], [['hum#6', 'hum#6'], ['hum#5', 'hum#5']], 'two that woke together: one for waking, one back');
});

test('burned: one light stays with the nearest token, nothing else and no answer', () => {
  const list = events([mint(1, 10, 0), mint(2, 11, 100), mint(3, 12, 200), mint(9, 13, 300), log(3, 20, 5 * DAY), burn(3, 21, 5 * DAY + 60)]);
  assert.deepEqual(names(list).slice(-2), ['moved3', 'gone3']);
  for (const now of [5 * DAY + 60, 20 * DAY]) {
    assert.deepEqual(short(signs('2', list, now)), ['light#3']);
    assert.deepEqual(short(signs('1', list, now)), [], 'the light for its last move is out');
    assert.deepEqual(short(signs('3', list, now)), [], 'and its own desk shows nothing');
  }
  const late = new View(list, 200 * DAY), [stays] = late.signs('2').filter(s => s.token === '3');
  assert.deepEqual([stays.kind, stays.until, late.answer('2', stays)], ['light', 0, null]);
  assert.ok(!late.signs('2').some(s => s.kind === 'cup' && s.token === '3'), 'no cup for it');
  assert.ok(short(late.signs('2')).includes('cup#9'), 'and it is nobody\'s neighbour: the next one awake is');
  const more = events([mint(1, 10, 0), mint(2, 11, 100), mint(3, 12, 200), burn(3, 21, DAY), burn(2, 22, 2 * DAY)]);
  assert.deepEqual(short(signs('1', more, 3 * DAY)), ['light#2', 'light#3'], 'the light passes on when its keeper is burned too');
  assert.deepEqual(events([log(8, 5, 5, { from: 0, to: 0 })]), [], 'from nobody to nobody is nothing');
  const again = events([mint(1, 1, 1), mint(2, 2, 2), burn(2, 3, 3), mint(2, 4, 4)]);
  assert.deepEqual(short(signs('1', again, DAY)), [], 'made again: its light goes out');
});

test('token numbers longer than a double keep every digit', () => {
  const big = 2n ** 255n, list = events([mint(big, 1, 0), mint(big + 1n, 2, 10), mint(big + 5n, 3, 20)]);
  assert.equal(list[1].token, (big + 1n).toString());
  assert.equal(nearest(String(big + 5n), list.map(e => e.token)), String(big + 1n));
  const a = signs(String(big), list, 10)[0].about, b = label(String(big + 1n));
  assert.ok(a === b && a.length <= 32 && a !== label(String(big + 5n)), a);
});

test('the time is the block shown, never the clock: one behind sees less, not something else', () => {
  const list = events([mint(1, 10, 100), mint(2, 11, 100), log(2, 12, 100)]);
  assert.deepEqual(short(new View(list, { block: 11, time: 100 }).signs('1')).includes('light#2'), false, 'blocks that share a second are told apart');
  assert.deepEqual(signs('1', list, 50), [], 'before the first event there is nothing');
  assert.deepEqual(signs('77', list, 100), [], 'a token that is not in the log shows nothing');
  assert.deepEqual(new View([], { block: 1, time: 1 }).told('1'), []);
  assert.deepEqual(signs('1', events([mint(1, 1, 1)]), QUIET * 2), [], 'one alone has no neighbour');
});

test('answers come out of both histories, and two pages at one block agree', () => {
  const list = events([mint(1, 10, 0), mint(2, 14, 48), mint(9, 20, DAY), log(2, 30, 2 * DAY), log(1, 40, 2 * DAY + 60), log(2, 900, 40 * DAY), log(9, 901, 40 * DAY + 60)]);
  const says = (token, now, kind, about) => { const s = new View(list, now).told(token).find(o => o.kind === kind && o.about === about); return s && s.answer && s.answer.lines.join(' '); };
  assert.equal(says('1', 48, 'hum', '#2'), 'I am awake. you came 4 blocks before me.');
  assert.equal(says('2', 48, 'hum', '#1'), 'good morning. I have not moved yet.');
  assert.equal(says('9', 2 * DAY, 'light', '#2'), 'I have moved once. you have not moved.');
  assert.equal(says('1', 2 * DAY + 60, 'light', '#2'), 'you moved too. a light for a light.');
  assert.equal(says('2', 39 * DAY, 'cup', '#1'), null, 'a quiet one answers by moving');
  assert.equal(says('1', 40 * DAY, 'light', '#2'), 'I found the cup. thank you.');
  assert.equal(says('9', 40 * DAY, 'light', '#2'), 'I have moved twice. you have not moved.', 'only the one that put it there is thanked');
  const other = events([...list].reverse().map(e => log(e.token, e.block, e.time, { from: e.kind === 'woke' ? 0 : 7, to: 8, index: e.index })));
  const at = { block: 900, time: 40 * DAY };
  assert.equal(new View(list, at).sum(['1', '2', '9']), new View(other, at).sum(['1', '2', '9']), 'whoever held them, and in whatever order the log came');
  const earlier = list.filter(e => e.block <= 900);
  assert.equal(new View(earlier, at).sum(['1', '2', '9']), new View(list, at).sum(['1', '2', '9']), 'one that has read further shows the same for the same block');
  assert.notEqual(new View(list, { block: 901, time: 40 * DAY + 60 }).sum(['1', '2', '9']), new View(list, at).sum(['1', '2', '9']));
});

test('the view agrees with the rules worked out the slow way', () => {
  let x = 7; const r = n => (x = (Math.imul(x, 1103515245) + 12345) >>> 0, Math.floor(x / 2 ** 32 * n)), awake = new Set(), raw = [];
  for (let b = 1, t = 0; b < 400; b++) { t += r(4) ? r(9000) : 10; const k = 1 + r(40); if (!awake.has(k)) { raw.push(mint(k, b, t)); awake.add(k); } else if (r(5)) raw.push(log(k, b, t)); else { raw.push(burn(k, b, t)); awake.delete(k); } }
  const list = events(raw), end = list.at(-1).time;
  for (let i = 0; i < 60; i++) {
    const now = r(end + 40 * DAY), past = list.filter(e => e.time <= now), last = new Map(past.map(e => [e.token, e])), row = [...last].filter(([, e]) => e.kind !== 'gone').map(([k]) => k), v = new View(list, now);
    for (const me of row) {
      const want = [];
      for (const [k, e] of last) {
        if (e.kind === 'moved' && k !== me && now - e.time < DAY) want.push('light#' + k);
        if (e.kind === 'gone' && nearest(k, row) === me) want.push('light#' + k);
        if (e.kind !== 'gone' && now - e.time >= QUIET && k !== me && nearest(k, row) === me) want.push('cup#' + k);
      }
      assert.deepEqual(short(v.signs(me).filter(s => s.kind !== 'hum')).sort(), want.sort());
    }
  }
});

test('10,000 events take under 100 ms', () => {
  const spread = [], burst = [];
  for (let i = 0; i < 5000; i++) { spread.push(mint(i * 3, 100 + i, i * 600)); burst.push(mint(i, 100, 1000, { index: i })); }
  for (let i = 0; i < 5000; i++) { spread.push((i % 9 ? log : burn)(i * 3, 9000 + i, 3e6 + i * 600)); burst.push(log(i, 101, 1012, { index: i })); }
  for (const [name, raw, now] of [['spread out', spread, 6e6], ['all at once', burst, 1012]]) {
    const list = events(raw);
    let ms = Infinity;                                          // the best of five: other work on the machine is not measured
    for (let i = 0; i < 5; i++) {
      const from = performance.now(), v = new View(list, now);
      for (const t of ['3', '6', '9', '12']) v.told(t);
      ms = Math.min(ms, performance.now() - from);
    }
    assert.ok(ms < 100, `${name}: ${ms} ms`);
  }
});

// A node with a chain of its own: logs, limits and moods.
function node(logs, { head = 100, most = Infinity, busy = 0, fork = () => 'a' } = {}) {
  const n = { head, asked: [], fork };
  n.ask = async (url, { body }) => {
    const m = JSON.parse(body), p = m.params[0], answer = o => ({ status: 200, json: async () => o });
    n.asked.push(m);
    if (busy-- > 0) return { status: 429, json: async () => { throw new Error('not json'); } };
    if (m.method === 'eth_blockNumber') return answer({ result: '0x' + n.head.toString(16) });
    if (m.method === 'eth_getBlockByNumber') return answer({ result: Number(p) > n.head ? null : { timestamp: '0x' + (Number(p) * 12).toString(16), hash: n.fork(Number(p)) } });
    if (Number(p.toBlock) - Number(p.fromBlock) >= most) return answer({ error: { message: 'range too large' } });
    return answer({ result: logs.filter(l => Number(l.blockNumber) >= Number(p.fromBlock) && Number(l.blockNumber) <= Number(p.toBlock)).map(({ time, ...l }) => l) });
  };
  return n;
}

test('reading: a refused step is halved, a busy node is asked again, the newest blocks are left alone', async () => {
  const logs = [mint(1, 5), log(1, 50), log(1, 99)], n = node(logs, { most: 10, busy: 2 }), waits = [];
  const list = await read('http://node', '0xabc', 0, { ask: n.ask, wait: async ms => { waits.push(ms); } });
  assert.deepEqual(names(list), ['woke1', 'moved1']);
  assert.deepEqual([list.upto.block, list.upto.time, list[1].time], [88, 1056, 600]);
  assert.deepEqual(waits, [1000, 2000]);
  assert.ok(n.asked.length < 40, String(n.asked.length));
  assert.ok(n.asked.every(m => /^eth_(blockNumber|getLogs|getBlockByNumber)$/.test(m.method)), 'and it only ever asks');
  await assert.rejects(read('http://node', '0xabc', 0, { ask: node([], { most: 0 }).ask }), /range too large/);
  await assert.rejects(read('http://node', '0xabc', 0, { ask: node([], { busy: 99 }).ask, wait: async () => {} }), /busy/);
});

test('reading on: only what is new, and all of it again when the ground has moved', async () => {
  const logs = [mint(1, 5), log(1, 50), log(1, 99)], n = node(logs);
  const first = await read('http://node', '0xabc', 0, { ask: n.ask });
  n.head = 120; n.asked = [];
  const second = await read('http://node', '0xabc', 0, { ask: n.ask, past: first });
  assert.equal(Number(n.asked.find(m => m.method === 'eth_getLogs').params[0].fromBlock), 89);
  assert.deepEqual(names(second), ['woke1', 'moved1', 'moved1']);
  n.head = 60;
  assert.equal(await read('http://node', '0xabc', 0, { ask: n.ask, past: second }), second, 'a node that is behind takes nothing back');
  n.head = 130; n.fork = () => 'b'; logs.pop();
  assert.deepEqual(names(await read('http://node', '0xabc', 0, { ask: n.ask, past: second })), ['woke1', 'moved1']);
});

test('the recorded log says it is invented and shows every rule', () => {
  const r = JSON.parse(readFileSync(new URL('../../embed/gap/example/transfers.json', import.meta.url))), list = events(r.logs), kinds = new Set();
  assert.equal(r.invented, true);
  assert.ok(r.logs.every(l => !l.transactionHash), 'and has no transaction to link to');
  for (const m of r.moments) for (const t of r.tokens) for (const s of new View(list, m).told(t)) kinds.add(s.stays ? 'stays' : s.kind + (s.answer ? ' answered' : ''));
  assert.deepEqual([...kinds].sort(), ['cup', 'hum answered', 'light answered', 'stays']);
});
