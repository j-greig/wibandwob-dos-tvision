// The Gap without a desktop: the ledger, the linking of desks, the room and the signs from a chain.
// usage: node --test tests/gap/        (about a second; tests/gap/live.mjs does the same with real desktops)
import test from 'node:test';
import assert from 'node:assert/strict';
import { Gap, Ledger } from '../../embed/gap/gap.js';
import { Room } from '../../embed/gap/room.js';
import { DAY, QUIET, TRANSFER, events, nearest, read, signs } from '../../embed/gap/chain.js';

// A desk as app/crossing.cpp behaves, without a screen. lose(p) drops answers after the desk has acted on the question.
class FakeDesk {
  constructor(random = () => 1, lose = 0) { this.random = random; this.lose = lose; this.reload(); this.door = true; this.up = true; }
  reload() { this.joined = false; this.things = new Map(); this.shared = new Map(); this.cat = false; this.catHop = 0; this.catOut = null; }
  make(id, more = {}) { this.things.set(id, { id, hop: 0, kind: 'seed', text: 'o', name: 'seed', by: 'wib', fg: 14, key: '', value: '', fresh: true, held: null, ...more }); }
  send(id, edge, to = '') { const t = this.things.get(id); if (t && !t.held) Object.assign(t, { held: edge, to }); }
  shows(id) { return id === 'scramble' ? this.cat : this.things.has(id) && !this.things.get(id).held; }
  run = async (name, a) => {
    if (!this.up) throw new Error('not running');
    const out = this.act(name, a);
    if (this.random() < this.lose) throw new Error('the line dropped');
    return out;
  };
  act(name, a) {
    const all = [...this.things.values()];
    if (name === 'gap_join') { if (!this.joined) { this.joined = true; this.cat = false; this.catOut = null; this.catHop = 0; all.forEach(t => { t.fresh = true; }); } name = 'gap_state'; }
    if (name === 'gap_state') return JSON.stringify({
      ok: true, joined: this.joined, door: this.door ? 'open' : 'shut', warmth: this.warmth || 0, cat: this.cat, cols: 80, rows: 25,
      things: all.filter(t => !t.fresh && !t.spent), made: all.filter(t => t.fresh), spent: all.filter(t => !t.fresh && t.spent),
      out: [...all.filter(t => t.held).map(t => ({ id: t.id, hop: t.hop, edge: t.held, to: t.to, at: 500 })), ...(this.catOut ? [{ id: 'scramble', hop: this.catHop, edge: this.catOut, at: 800 }] : [])],
      shared: [...this.shared].map(([key, v]) => ({ key, ...v }))
    });
    const t = this.things.get(a.id);
    if (name === 'gap_known') { if (t) t.fresh = false; return 'ok'; }
    if (name === 'gap_take') {
      if (a.id === 'scramble') {
        if (a.hop <= this.catHop && this.cat) return 'ok already';
        if (!a.lies && !this.door && !a.home) return 'err shut';
        Object.assign(this, { cat: true, catHop: a.hop, catOut: null });
        return 'ok signed';
      }
      if (t && a.hop <= t.hop) return t.held ? 'err an old crossing' : 'ok already';
      if (!t && !a.lies && !this.door && !a.home) return 'err shut';
      this.things.set(a.id, { ...a, fresh: false, held: null });
      return 'ok signed';
    }
    if (name === 'gap_gone') {
      if (a.id === 'scramble') { if (a.hop >= this.catHop) { this.cat = false; this.catOut = null; this.catHop = a.hop; } return 'ok'; }
      if (t && a.back) { t.held = null; return 'ok'; }
      if (t && a.hop < t.hop) return 'err an old crossing';
      this.things.delete(a.id);
      return 'ok';
    }
    if (name === 'gap_value') { const v = this.shared.get(a.key); if (v && a.n < v.n) return 'err an older value'; this.shared.set(a.key, { value: a.value, by: a.by, n: a.n }); }
    return 'ok';
  }
}

function two(opts = {}, lose = 0, random, more = []) {
  const clock = { t: 1e6 }, wib = new FakeDesk(random, lose), wob = new FakeDesk(random, lose), others = more.map(n => [n, new FakeDesk(random, lose)]);
  let saved;
  const open = () => new Gap({ saved: saved && JSON.parse(saved), save: s => { saved = JSON.stringify(s); }, now: () => clock.t, ...opts }).add('wib', wib.run).add('wob', wob.run);
  const all = [['wib', wib], ['wob', wob], ...others], every = () => { const g = open(); for (const [n, d] of others) g.add(n, d.run); return g; };
  const w = { clock, wib, wob, all, gap: every(), at: id => w.gap.ledger.state.things[id] && w.gap.ledger.state.things[id].where };
  w.reopen = () => { w.gap = every(); };
  w.pass = async (ms, every = 500) => { for (const end = clock.t + ms; clock.t < end;) { clock.t += every; await w.gap.step(); } };
  return w;
}

test('a seed goes from one desk to the other and is in the gap between', async () => {
  const w = two();
  await w.pass(1000);
  w.wib.make('a1');
  await w.pass(1000);
  w.wib.send('a1', 'right');
  await w.pass(1000);
  assert.equal(w.at('a1'), 'gap');
  assert.ok(w.wib.things.has('a1') && !w.wib.shows('a1') && !w.wob.shows('a1'), 'held by the sender, out of sight, until it is signed for');
  await w.pass(8000);
  assert.equal(w.at('a1'), 'wob');
  assert.ok(w.wob.shows('a1') && !w.wib.things.has('a1'));
  const r = w.gap.ledger.state.receipts.at(-1);
  assert.deepEqual([r.id, r.from, r.to], ['a1', 'wib', 'wob']);
});

test('both desks and the ledger reloaded in mid-crossing: there is still one of it', async () => {
  const w = two();
  w.wib.make('a1');
  await w.pass(1000);
  w.wib.send('a1', 'right');
  await w.pass(1500);
  w.wib.reload(); w.wob.reload(); w.reopen();
  await w.pass(10000);
  assert.equal(w.at('a1'), 'wob');
  assert.equal([w.wib, w.wob].filter(d => d.things.has('a1')).length, 1);
  w.wob.reload();
  await w.pass(1000);
  assert.ok(w.wob.shows('a1'), 'and a desk that is reloaded later gets its things back');
});

test('five desks: a thing can be sent to any of them, or go along the row one at a time', async () => {
  const clock = { t: 1e6 }, names = ['wib', 'wob', 'niff', 'gary', 'moth'], desks = names.map(() => new FakeDesk()), gap = new Gap({ now: () => clock.t });
  names.forEach((n, i) => gap.add(n, desks[i].run));
  const pass = async ms => { for (const end = clock.t + ms; clock.t < end;) { clock.t += 500; await gap.step(); } };
  desks[0].make('far'); desks[0].make('walk');
  await pass(1000);
  desks[0].send('far', 'right', 'moth');
  for (let i = 0; i < 4; i++) {
    desks[i].send('walk', 'right');
    await pass(9000);
    assert.deepEqual(desks.map(d => d.shows('walk')), names.map((n, k) => k === i + 1));
  }
  assert.ok(desks[4].shows('far'));
  assert.deepEqual([gap.ledger.state.things.far.travelled, gap.ledger.state.things.walk.travelled], [1, 4]);
  desks[4].send('walk', 'right');                    // there is nothing to the right of the last
  await pass(9000);
  assert.ok(desks[4].shows('walk'));
  assert.equal(desks.filter(d => d.cat).length, 1);
  gap.remove('niff');                                // one in the middle goes: the row goes on without it once it is forgotten
  gap.ledger.forget('niff', clock.t);
  desks[1].make('over');
  await pass(1000);
  desks[1].send('over', 'right');
  await pass(9000);
  assert.ok(desks[3].shows('over'));
});

test('the same crossing sent twice lands once', async () => {
  const w = two();
  w.wib.make('a1');
  await w.pass(1000);
  w.wib.send('a1', 'right');
  await w.pass(9000);
  const t = w.wob.things.get('a1'), before = JSON.stringify(t);
  assert.equal(w.wob.act('gap_take', { ...t }), 'ok already');
  assert.equal(JSON.stringify(w.wob.things.get('a1')), before);
  assert.equal(w.gap.ledger.sign('a1', t.hop, 'wob', w.clock.t), false);
  assert.equal(w.gap.ledger.depart('a1', 0, 'wib', 'right', 0, w.clock.t), false);
});

test('a shut door is respected: the thing waits, then walks home, even to a door that has shut behind it', async () => {
  const w = two();
  w.wob.door = false;
  w.wib.make('a1');
  await w.pass(1000);
  w.wib.send('a1', 'right');
  await w.pass(30000);
  assert.equal(w.at('a1'), 'gap');
  assert.equal(w.wob.things.size, 0);
  w.wib.door = false;
  await w.pass(35000);
  assert.equal(w.at('a1'), 'wib');
  assert.ok(w.wib.shows('a1'));
});

test('with nobody at either side it goes to the lost property shelf, and can be claimed', async () => {
  const w = two({ times: { cross: 1000, patience: 2000 } });
  w.wib.make('a1');
  await w.pass(1000);
  w.wib.send('a1', 'right');
  await w.pass(500);
  w.wib.up = w.wob.up = false;
  await w.pass(10000);
  assert.equal(w.at('a1'), 'shelf');
  w.wob.up = true;
  await w.pass(500);
  assert.ok(w.gap.ledger.claim('a1', 'wob', w.clock.t));
  await w.pass(3000);
  assert.ok(w.wob.shows('a1'));
});

test('there is one Scramble, she starts on the first desk, and leaves one that is gone', async () => {
  const w = two({ times: { away: 3000 } });
  await w.pass(1000);
  assert.deepEqual([w.wib.cat, w.wob.cat], [true, false]);
  Object.assign(w.wib, { cat: false, catOut: 'right' });
  await w.pass(1000);
  assert.equal(w.at('scramble'), 'gap');
  await w.pass(8000);
  assert.deepEqual([w.wib.cat, w.wob.cat], [false, true]);
  w.wob.up = false;
  await w.pass(15000);
  assert.ok(w.wib.cat);
  w.wob.up = true;                                 // it comes back and thinks it still has her
  await w.pass(1000);
  assert.deepEqual([w.wib.cat, w.wob.cat], [true, false]);
});

test('desks share a value: the newest wins, everywhere', async () => {
  const w = two();
  w.wib.shared.set('tempo', { value: '128', by: 'wib', n: 1 });
  await w.pass(1000);
  assert.equal(w.wob.shared.get('tempo').value, '128');
  w.wob.shared.set('tempo', { value: '90', by: 'wob', n: 2 });
  w.wib.shared.set('tempo', { value: '100', by: 'wib', n: 2 });   // both at once
  await w.pass(1500);
  assert.equal(w.wib.shared.get('tempo').value, w.wob.shared.get('tempo').value);
});

test('four desks, four thousand rounds of reloads, shut doors and dropped lines: never lost, never two', async () => {
  let x = 20261225;
  const random = () => { x = (Math.imul(x, 1103515245) + 12345) >>> 0; return x / 2 ** 32; };
  const w = two({ times: { cross: 1000, patience: 4000, away: 3000, lost: 9000 } }, 0.08, random, ['niff', 'gary']), desks = w.all.map(o => o[1]), ids = [];
  let quiet = 0;
  for (let i = 0; i < 4000; i++) {
    const r = random(), d = desks[Math.floor(random() * desks.length)];
    if (ids.length < 12 && r < 0.02) { ids.push('t' + ids.length); d.make(ids.at(-1)); quiet = 3; }
    if (quiet) quiet--;                              // a new thing is the ledger's once it has been written down
    else if (r < 0.03) d.reload();
    else if (r < 0.04) d.door = !d.door;
    else if (r < 0.05) d.up = !d.up;
    else if (r < 0.055) w.reopen();
    else if (r < 0.25 && ids.length) d.send(ids[Math.floor(random() * ids.length)], random() < 0.5 ? 'left' : 'right', random() < 0.5 ? w.all[Math.floor(random() * desks.length)][0] : '');
    else if (r < 0.27 && d.cat) Object.assign(d, { cat: false, catOut: random() < 0.5 ? 'right' : 'left' });
    else if (r < 0.28) for (const id of ids) if (w.at(id) === 'shelf') w.gap.ledger.claim(id, 'wib', w.clock.t);
    for (const o of desks) { o.up = o.up || quiet > 0; o.lose = quiet ? 0 : 0.08; }
    await w.pass(500);
    for (const id of [...ids, 'scramble']) {
      if (quiet && !w.at(id)) continue;
      assert.ok(w.at(id), `${id} is lost at round ${i}`);
      const shown = desks.filter(o => o.up && o.joined && o.shows(id)).length;
      assert.ok(shown <= 1, `${id} is on two desks at round ${i}`);
    }
  }
  for (const o of desks) Object.assign(o, { up: true, door: true, lose: 0 });
  await w.pass(20000);
  assert.equal(ids.length, 12);
  for (const id of [...ids, 'scramble']) {
    const at = w.at(id);
    assert.deepEqual(desks.map(o => o.shows(id)), w.all.map(o => at === o[0]), `${id} is ${at} in the ledger`);
  }
});

test('what arrives is cut to a small drawing, and a stranger sends no words', () => {
  const L = new Ledger();
  L.join('wib', 0); L.join('moth', 0, true);
  assert.equal(L.adopt('wib', { id: 'd', hop: 0, kind: 'drawing', text: ('x'.repeat(99) + '\x1b[2J\n').repeat(40), name: 'n\nn', fg: 99, key: 'tempo', value: 'a b;c' }, 0), '');
  const t = L.state.things.d;
  assert.ok(t.text.split('\n').length === 12 && t.text.split('\n').every(l => l.length <= 40 && !l.includes('\x1b')));
  assert.deepEqual([t.name, t.fg, t.key], ['nn', 15, '']);
  assert.notEqual(L.adopt('moth', { id: 'e', hop: 0, kind: 'note', text: 'hello' }, 0), '');
  assert.equal(L.adopt('moth', { id: 'f', hop: 0, kind: 'seed', text: 'rude', name: 'rude', by: 'rude' }, 0), '');
  assert.deepEqual([L.state.things.f.text, L.state.things.f.name, L.state.things.f.by], ['', 'seed', 'moth']);
});

test('a room: two visitors with a desk each, cursors, a guest who leaves', async () => {
  const clock = { t: 1e6 }, room = new Room({ now: () => clock.t }), got = { a: [], b: [] }, desks = { a: new FakeDesk(), b: new FakeDesk() };
  for (const id of ['a', 'b']) room.connect(id, text => {
    const m = JSON.parse(text);
    got[id].push(m);
    if (m.t === 'run') { assert.match(m.name, /^gap_/); desks[id].run(m.name, m.args).then(a => room.message(id, JSON.stringify({ t: 'answer', n: m.n, text: a }))); }
  });
  for (const id of ['a', 'b']) room.message(id, JSON.stringify({ t: 'hello', desk: 1 }));
  const pass = async ms => { for (const end = clock.t + ms; clock.t < end;) { clock.t += 500; await room.step(); } };
  await pass(1000);
  desks.a.make('a1', { text: 'words', by: 'someone' });
  await pass(1000);
  desks.a.send('a1', 'right');
  await pass(9000);
  assert.ok(desks.b.shows('a1'));
  assert.equal(desks.b.things.get('a1').text, '', 'a guest sends no words');
  room.message('a', JSON.stringify({ t: 'cursor', x: 0.5, y: 0.25 }));
  room.message('a', JSON.stringify({ t: 'cursor', x: 0.6, y: 0.25 }));      // too soon after the last
  room.message('a', JSON.stringify({ t: 'cursor', x: 7, y: 'x' }));
  room.message('a', 'not json');
  assert.equal(got.b.filter(m => m.t === 'cursor').length, 1);
  assert.equal(got.a.filter(m => m.t === 'cursor').length, 0);
  room.close('b');
  await pass(61000);                                  // it might have come back (room.test.mjs)
  assert.equal(room.gap.ledger.state.things.a1.where, 'shelf');
  assert.ok(got.a.some(m => m.t === 'bye'));
});

const log = (token, block, time, from = '0x' + '1'.padStart(64, '0')) => ({ topics: [TRANSFER, from, '0x' + '2'.padStart(64, '0'), '0x' + token.toString(16).padStart(64, '0')], blockNumber: '0x' + block.toString(16), logIndex: '0x0', transactionHash: '0xt' + block, time });
const ZERO = '0x' + '0'.repeat(64);

test('tokens read the same log and come to the same signs', () => {
  const list = events([log(3, 30, 3 * DAY), log(1, 10, 0, ZERO), log(3, 12, 200, ZERO), log(2, 11, 100, ZERO), log(2, 11, 100, ZERO)]);
  assert.deepEqual(list.map(e => e.kind + e.token), ['woke1', 'woke2', 'woke3', 'moved3']);
  assert.ok(!JSON.stringify(list).includes('from'), 'who it went between is not kept');
  assert.equal(nearest('2', ['1', '2', '3']), '1');
  const at = 3 * DAY + 60;
  assert.deepEqual(signs('1', list, at).map(s => s.kind + s.about), ['light#3']);
  assert.deepEqual(signs('3', list, at), [], 'it leaves no light on for itself');
  assert.deepEqual(signs('1', list, 3 * DAY + DAY), [], 'the light is for a day');
  assert.deepEqual(signs('1', list, 110).map(s => s.kind + s.about), ['hum#2']);
  assert.deepEqual(signs('2', list, 110).map(s => s.kind + s.about), ['hum#1'], 'and it hums back');
  assert.deepEqual(signs('2', list, 100 + QUIET).map(s => s.kind + s.about), ['cup#1']);
  assert.deepEqual(signs('9', list, at), [], 'a token that is not there does nothing');
});

test('reading a contract asks a node for logs and times and nothing else', async () => {
  const asked = [];
  const ask = async (url, { body }) => {
    const m = JSON.parse(body);
    asked.push(m.method);
    const result = { eth_blockNumber: '0x20', eth_getLogs: (m.params[0] || {}).fromBlock === '0x0' ? [log(1, 10, undefined, ZERO)] : [], eth_getBlockByNumber: { timestamp: '0x64' } }[m.method];
    return { json: async () => ({ result }) };
  };
  const list = await read('http://node', '0xabc', 0, { step: 20, ask });
  assert.deepEqual([list.length, list[0].time], [1, 100]);
  assert.deepEqual([...new Set(asked)].sort(), ['eth_blockNumber', 'eth_getBlockByNumber', 'eth_getLogs']);
});
