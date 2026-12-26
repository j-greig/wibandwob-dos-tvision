// The room as a hostile visitor meets it: junk, floods, desks that lie or never answer, crowds, and a server that stops and starts.
// usage: node --test tests/gap/room.test.mjs        (a few seconds, no server and no browser: room_browsers.mjs has those)
import test from 'node:test';
import assert from 'node:assert/strict';
import { serialize } from 'node:v8';
import { Room, BACK_MS } from '../../embed/gap/room.js';
import { address, isFriends, link, MESSAGES, nameOf, newRoom, overPort, read } from '../../embed/gap/wire.js';
import { Visitor } from '../../embed/gap/visitor.js';
import { Hands } from '../../embed/gap/hands.js';

// An honest desk behind a socket, as page.js and app/crossing.cpp behave together.
class Desk {
  things = new Map(); shared = new Map(); joined = false; cat = false; catHop = 0; name = '';
  make(id, kind = 'seed') { this.things.set(id, { id, hop: 0, kind, text: 'o', name: kind, by: 'you', fg: 14, fresh: true, held: '' }); }
  send(id, to = '', edge = 'right') { Object.assign(this.things.get(id), { held: edge, to }); }
  has(id) { return this.things.has(id) && !this.things.get(id).held; }
  answer(name, a) {
    const all = [...this.things.values()], t = this.things.get(a.id);
    if (name === 'gap_leave') { this.joined = this.cat = false; all.forEach(o => { o.held = ''; }); return 'ok'; }
    if (name === 'gap_join') { if (!this.joined) { this.cat = false; this.catHop = 0; all.forEach(o => { o.fresh = true; }); } this.joined = true; this.name = a.desk; }
    if (name === 'gap_join' || name === 'gap_state') return JSON.stringify({ ok: true, joined: this.joined, door: 'open', warmth: 0, cat: this.cat, cols: 72, rows: 26,
      things: all.filter(o => !o.fresh), made: all.filter(o => o.fresh), spent: [], out: all.filter(o => o.held).map(o => ({ id: o.id, hop: o.hop, edge: o.held, to: o.to, at: 500 })), shared: [...this.shared].map(([key, v]) => ({ key, ...v })) });
    if (name === 'gap_known' && t) t.fresh = false;
    if (name === 'gap_take') {
      if (a.id === 'scramble') { this.cat = true; this.catHop = a.hop; return 'ok signed'; }
      if (t && a.hop <= t.hop) return t.held ? 'err an old crossing' : 'ok already';
      this.things.set(a.id, { ...a, fresh: false, held: '' });
      return 'ok signed';
    }
    if (name === 'gap_gone') {
      if (a.id === 'scramble') { this.cat = false; this.catHop = a.hop; return 'ok'; }
      if (t && a.back) t.held = ''; else if (t && a.hop < t.hop) return 'err an old crossing'; else this.things.delete(a.id);
    }
    if (name === 'gap_value') this.shared.set(a.key, { value: a.value, by: a.by, n: a.n });
    return 'ok';
  }
}

function hall(options = {}) {
  const h = { clock: { t: 1e9 }, saved: null, n: 0 };
  h.open = () => { h.room = new Room({ now: () => h.clock.t, saved: h.saved ? structuredClone(h.saved) : undefined, save: s => { h.saved = structuredClone(s); }, ...options }); };
  // answer(name, args): what this visitor says when it is asked; undefined says nothing at all.
  h.come = (answer, pass) => {
    const v = { id: 'c' + ++h.n, got: [], name: '', shut: false, say: m => h.room.message(v.id, typeof m === 'string' ? m : JSON.stringify(m)), of: t => v.got.filter(m => m.t === t), go: () => h.room.close(v.id) };
    v.in = h.room.connect(v.id, text => {
      const m = JSON.parse(text);
      v.got.push(m);
      if (m.t === 'you') { v.name = m.name; v.key = m.key; }
      if (m.t === 'run') { const a = answer && answer(m.name, m.args); if (a !== undefined) queueMicrotask(() => v.say({ t: 'answer', n: m.n, text: a })); }
    }, () => { v.shut = true; });
    if (pass) v.say({ t: 'back', ...pass });
    if (answer) v.say({ t: 'hello', desk: 1 });
    return v;
  };
  h.desk = (d = new Desk(), pass) => { const v = h.come((n, a) => d.answer(n, a), pass); v.desk = d; return v; };
  h.pass = async (ms, step = 500) => { for (const end = h.clock.t + ms; h.clock.t < end;) { h.clock.t += step; await h.room.step(); } };
  h.thing = id => h.room.gap.ledger.state.things[id];
  h.open();
  return h;
}
const says = more => JSON.stringify({ ok: true, joined: true, door: 'open', warmth: 0, cat: false, cols: 80, rows: 25, things: [], made: [], spent: [], out: [], shared: [], ...more });
const liar = more => (name, a) => name === 'gap_state' || name === 'gap_join' ? typeof more === 'string' ? more : says(typeof more === 'function' ? more(a) : more) : 'ok';

test('junk is dropped and nothing falls over', async () => {
  const h = hall(), a = h.desk(), b = h.desk();
  await h.pass(1000);
  for (const m of ['', 'x', 'null', '7', '[]', '{}', '{"t":{}}', '{"t":"answer"}', '{"t":"answer","n":1,"text":{"toString":1}}', '{"t":"claim","id":{"toString":1}}', '{"t":"claim","id":"__proto__"}', '{"t":"back"}',
    '{"t":"back","name":{"toString":1},"key":[]}', '{"t":"cursor","x":{"valueOf":1},"y":0}', '{"t":"cursor","x":[0.5],"y":true}', '{"t":"cursor","x":1e999,"y":0}', '{"t":"run","name":"exit"}', '[' .repeat(20000), JSON.stringify({ t: 'claim', id: 'x'.repeat(40000) })]) {
    h.clock.t += 1000;
    a.say(m);
  }
  h.room.message('a', undefined); h.room.message('nobody', '{}'); h.room.message(a.id, new ArrayBuffer(8)); h.room.close('nobody');
  assert.equal(b.of('cursor').length, 0);
  a.desk.make('s1');
  await h.pass(1000);
  assert.equal(h.thing('s1').where, a.name);
});

test('a flood is not read, is not passed on, and ends the connection', async () => {
  const h = hall(), a = h.come(), b = h.come();
  for (let i = 0; i < 300; i++) { h.clock.t += 1; a.say({ t: 'cursor', x: i / 300, y: 0.5 }); }
  assert.ok(b.of('cursor').length <= 5, `${b.of('cursor').length} passed on`);
  for (let i = 0; i < 300; i++) a.say({ t: 'answer', n: i, text: 'x'.repeat(1000) });
  assert.ok(a.shut && h.room.people.size === 1);
  assert.ok(!b.shut);
});

test('answers that are not what a desk says stall nobody', async () => {
  for (const more of ['{"ok":true}', '{"ok":true,"joined":true,"things":7,"made":{},"out":"x"}', 'null', '7', '', { things: [null, 7], made: [null, { id: null }, { id: ['a'] }], out: [null, {}], spent: [undefined], shared: [null, {}] },
    { made: [{ id: 'z', kind: 'seed', hop: { valueOf: 1, toString: 1 } }] }, { warmth: { valueOf: 1, toString: 1 } }]) {
    const h = hall(), bad = h.come(liar(more)), a = h.desk(), b = h.desk();
    await h.pass(1000);
    a.desk.make('s1');
    await h.pass(1000);
    a.desk.send('s1', b.name);
    await h.pass(9000);
    assert.ok(b.desk.has('s1'), JSON.stringify(more));
    assert.ok(bad.in);
  }
});

test('a desk that never answers, and one that answers late, keep only themselves waiting', async t => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const h = hall({ now: undefined }), asks = [];
  h.come(() => undefined);
  let late;
  late = h.come(name => { const n = late ? late.of('run').at(-1).n : 1; asks.push([n, name]); return undefined; });
  const a = h.desk(), b = h.desk();
  const round = async () => {
    const r = h.room.step();
    for (let i = 0; i < 40; i++) await Promise.resolve();      // the honest desks need no clock at all
    t.mock.timers.tick(1000);
    for (let i = 0; i < 10; i++) await Promise.resolve();
    await r;
  };
  h.room.now = h.room.gap.now = () => h.clock.t;
  a.desk.make('s1');
  for (let i = 0; i < 4; i++) { h.clock.t += 1000; await round(); }
  a.desk.send('s1', b.name);
  for (let i = 0; i < 12; i++) { h.clock.t += 1000; await round(); if (asks.length) { const [n, name] = asks.pop(); late.say({ t: 'answer', n, text: liar({ made: Array.from({ length: 60 }, (_, k) => ({ id: 'l' + k, kind: 'seed' })) })(name) }); } }
  assert.ok(b.desk.has('s1'), 'sixteen rounds of a second are enough');
  assert.equal(h.room.gap.ledger.open(h.room.people.get('c1').who), false);
  t.mock.timers.reset();
});

test('a desk cannot take what is elsewhere, send it on, use it up or bring the cat', async () => {
  const h = hall(), a = h.desk();
  a.desk.make('mine');
  await h.pass(1500);
  assert.ok(a.desk.cat, 'the first desk has her');
  const all = ['mine', 'scramble', 'dream'].map(id => ({ id, kind: 'seed', hop: 0, edge: 'left', to: '' }));
  const told = [], bad = h.come((n, x) => { told.push([n, x.id]); return liar({ cat: true, made: all, out: all, spent: all.slice(0, 2), things: all })(n, x); });
  await h.pass(15000);
  assert.deepEqual([h.thing('mine').where, h.thing('scramble').where], [a.name, a.name]);
  assert.ok(a.desk.has('mine') && a.desk.cat);
  assert.ok(told.some(([n, id]) => n === 'gap_gone' && id === 'mine') && told.some(([n, id]) => n === 'gap_gone' && id === 'scramble'), 'and it is told so');
  assert.ok(!['mine', 'scramble'].some(id => h.thing(id).where === bad.name));
});

test('no words, no names and no pictures from a stranger; a hop, a size and a warmth are numbers in bounds', async () => {
  const h = hall(), a = h.desk(), rude = 'visit evil.example';
  const bad = h.come(liar({ warmth: 1e300, cols: rude.repeat(900), rows: { a: rude }, door: rude,
    made: [{ id: 'n1', kind: 'note', text: rude }, { id: 'd1', kind: 'drawing', text: rude }, { id: 'h1', kind: 'seed', hop: 1e300, text: rude, name: rude, by: a.name, key: ['tempo'], value: [[rude]] }, { id: ['o1'], kind: 'seed' }, { id: rude, kind: 'seed' }, { id: 'k1', kind: ['seed'] }],
    shared: [{ key: ['tempo'], value: ['1'], n: 1 }, { key: 'tempo', value: rude, n: 1 }] }));
  await h.pass(2000);
  const view = JSON.stringify(h.room.view()), t = h.thing('h1');
  assert.ok(!view.includes('evil') && !JSON.stringify(h.saved).includes('evil'), 'nothing of it is passed on or kept');
  assert.deepEqual([t.by, t.name, t.text, t.key, t.value], [bad.name, 'seed', '', '', '']);
  assert.ok(t.hop <= 1e5);
  assert.deepEqual(Object.keys(h.room.gap.ledger.state.things).sort(), ['h1', 'scramble']);
  assert.deepEqual(h.room.gap.ledger.state.values, {});
  const d = h.room.gap.ledger.state.desks[bad.name];
  assert.deepEqual([d.warmth, d.cols, d.rows, d.open], [100, 80, 25, false]);
  assert.ok(a.of('run').every(m => /^gap_[a-z]+$/.test(m.name)));
});

test('__proto__ and constructor are not names of anything', async () => {
  const h = hall(), a = h.desk(), odd = ['__proto__', 'constructor', 'toString', 'hasOwnProperty'];
  a.desk.make('s1');
  h.come(liar({ made: odd.map(id => ({ id, kind: 'beat', key: id, value: '1' })), out: odd.map(id => ({ id, hop: 0, edge: 'left', to: id })), spent: odd.map(id => ({ id })),
    shared: odd.map(key => ({ key, value: '1', n: 3 })).concat({ key: 'tempo', value: '__proto__', n: 1 }) }));
  await h.pass(1000);
  a.desk.send('s1', 'constructor');
  await h.pass(1000);
  const s = h.room.gap.ledger.state;
  assert.equal({}.kind, undefined);
  assert.deepEqual([Object.getPrototypeOf(s.things), Object.getPrototypeOf(s.values)], [Object.prototype, Object.prototype]);
  assert.deepEqual([Object.keys(s.things).sort(), Object.keys(s.values)], [['s1', 'scramble'], []]);
  assert.ok(s.desks[s.things.s1.to] && Object.hasOwn(s.desks, s.things.s1.to), 'it goes to a desk that is there');
});

test('nobody can be somebody else: the room gives the names, and only the key gives one back', async () => {
  const h = hall(), a = h.desk();
  await h.pass(1000);
  const b = h.come(null, { name: a.name, key: 'x' }), c = h.come(null, { name: '__proto__', key: '' }), d = h.come(null, { name: a.name });
  b.say({ t: 'hello', desk: a.name, name: a.name });
  assert.equal(new Set([a.name, b.name, c.name, d.name]).size, 4);
  assert.ok(!a.shut);
  for (const v of [b, c, d]) assert.ok(!JSON.stringify(v.got).includes(a.key), 'a key is told to nobody else');
  assert.ok(!h.room.connect(a.id, () => {}), 'and a connection id is used once');
});

test('a claim: the first of many gets it, and one desk cannot sweep the shelf', async () => {
  const h = hall(), a = h.desk(), more = Array.from({ length: 5 }, () => h.desk());
  for (let i = 0; i < 12; i++) a.desk.make('s' + i);
  await h.pass(1000);
  a.go();
  await h.pass(BACK_MS + 1000);
  assert.equal(h.thing('s0').where, 'shelf');
  for (const v of more) v.say({ t: 'claim', id: 's0' });
  h.come().say({ t: 'claim', id: 's1' });                         // a visitor with no desk has nowhere to put it
  assert.deepEqual([h.thing('s0').to, h.thing('s1').where], [more[0].name, 'shelf']);
  await h.pass(9000);
  assert.deepEqual(more.map(v => v.desk.has('s0')), [true, false, false, false, false]);
  for (let i = 1; i < 12; i++) more[1].say({ t: 'claim', id: 's' + i });
  for (const id of ['x1', 'x2', 'x3']) more[0].desk.make(id);
  await h.pass(2000);
  more[0].go();
  await h.pass(BACK_MS + 1000);
  for (const id of ['x1', 'x2', 'x3']) more[1].say({ t: 'claim', id });
  assert.equal(['x1', 'x2', 'x3'].filter(id => h.thing(id).where === 'shelf').length, 2);
});

test('leaving in mid-crossing: it lands if the other is there, and goes to the shelf if nobody is', async () => {
  const h = hall(), a = h.desk(), b = h.desk(), c = h.desk();
  a.desk.make('s1'); a.desk.make('s2');
  await h.pass(1000);
  a.desk.send('s1', b.name); a.desk.send('s2', c.name);
  await h.pass(1000);
  assert.deepEqual([h.thing('s1').where, h.thing('s2').where], ['gap', 'gap']);
  a.go(); c.go();
  await h.pass(9000);
  assert.ok(b.desk.has('s1'));
  await h.pass(120000);
  assert.equal(h.thing('s2').where, 'shelf');
  assert.deepEqual(h.room.gap.ledger.state.order, [b.name]);
  assert.ok(b.desk.cat, 'and she is with whoever is left');
  assert.equal(h.room.seats.size, 1);
});

test('twelve desks and sixty visitors', async () => {
  const h = hall(), desks = Array.from({ length: 12 }, () => h.desk()), rest = Array.from({ length: 48 }, () => h.desk()), full = h.come();
  assert.equal(full.in, false);
  assert.deepEqual(full.got, [{ t: 'full' }]);
  await h.pass(1000);
  assert.equal(h.room.gap.ledger.state.order.length, 12, 'the others watch');
  desks.forEach((v, i) => v.desk.make('s' + i));
  await h.pass(1000);
  desks.forEach((v, i) => v.desk.send('s' + i, desks[(i + 5) % 12].name));
  const start = performance.now();
  await h.pass(9000);
  desks.forEach((v, i) => assert.ok(desks[(i + 5) % 12].desk.has('s' + i) && !v.desk.has('s' + i)));
  assert.equal(desks.filter(v => v.desk.cat).length, 1);
  assert.ok((performance.now() - start) / 18 < 50, 'a round is quick');
  const before = rest[0].of('cursor').length;
  for (let ms = 0; ms < 1000; ms += 80) { h.clock.t += 80; for (const v of desks.concat(rest)) v.say({ t: 'cursor', x: ms / 1000, y: 0.5 }); }
  assert.ok(rest[0].of('cursor').length - before <= 59 * 2, `${rest[0].of('cursor').length - before} cursor messages in a second`);
  await h.pass(1000);
  assert.equal(rest[0].of('cursor').at(-1).x, 0.96, 'but where each came to rest is told');
  assert.equal(rest[0].of('here').at(-1).who.length, 60);
});

test('strangers cannot fill the ledger for good, and what is kept fits one stored value', async () => {
  const h = hall();
  let id = 0, n = 0;
  for (let wave = 0; wave < 12; wave++) {
    const bad = Array.from({ length: 12 }, () => h.come(liar(() => ({ made: Array.from({ length: 60 }, () => ({ id: `${'x'.repeat(24)}${++id}`, kind: 'beat', hop: 99999, key: 'k'.repeat(24), value: 'v'.repeat(24) })),
      shared: Array.from({ length: 60 }, () => ({ key: `${'k'.repeat(18)}${++n}`, value: 'v'.repeat(24), n: 1e9 })) }))));
    await h.pass(1500);
    bad.forEach(v => v.go());
    if (wave % 3 === 2) await h.pass(BACK_MS + 1000);
  }
  const s = h.room.gap.ledger.state, size = Math.max(JSON.stringify(h.saved).length, serialize(h.saved).length);
  assert.ok(Object.keys(s.things).length <= 200 && Object.keys(s.values).length <= 32 && s.receipts.length <= 60 && h.room.seats.size <= 24 && s.order.length <= 24);
  const a = h.desk();
  a.desk.make('s1');
  a.desk.shared.set('tempo', { value: '96', by: 'x', n: 1 });
  await h.pass(BACK_MS + 1000);
  assert.ok(h.thing('s1') && h.thing('s1').where === a.name, 'there is room for an honest desk after them');
  assert.equal(h.room.gap.ledger.state.values.tempo.value, '96');
  assert.ok(size < 100000, `${size} bytes`);
  // The worst the bounds allow: every place taken, every log full.
  const L = h.room.gap.ledger, long = 'lighthouse-1234567';
  for (let i = 0; Object.keys(L.state.things).length < 200; i++) L.state.things['w'.repeat(28) + i] = { ...h.thing('s1'), id: 'w'.repeat(28) + i, by: long, home: long, where: 'gap', from: long, to: long, key: 'k'.repeat(24), value: 'v'.repeat(24), log: Array.from({ length: 12 }, () => [99999, long, 1766650000000]) };
  L.state.n++;
  await h.pass(500);
  const worst = Math.max(JSON.stringify(h.saved).length, serialize(h.saved).length);
  assert.ok(Object.keys(h.saved.ledger.things).length === 200 && worst < 128 * 1024, `${worst} bytes`);
});

test('a value counted sky high does not lock the others out', async () => {
  const h = hall(), bad = h.come(liar({ shared: [{ key: 'tempo', value: '1', n: 1e9 }] })), a = h.desk();
  await h.pass(1000);
  assert.equal(a.desk.shared.get('tempo').value, '1');
  bad.go();
  a.desk.shared.set('tempo', { value: '120', by: a.name, n: a.desk.shared.get('tempo').n + 1 });
  await h.pass(1000);
  assert.equal(h.room.gap.ledger.state.values.tempo.value, '120');
});

test('a visitor who drops out comes back to the same place with the same things, once each', async () => {
  const h = hall(), a = h.desk(), b = h.desk();
  a.desk.make('s1'); a.desk.make('s2');
  await h.pass(1000);
  a.desk.send('s2', b.name);
  await h.pass(1000);
  a.go();
  await h.pass(20000);
  assert.ok(b.desk.has('s2'));
  const again = h.desk(a.desk, { name: a.name, key: a.key });
  await h.pass(2000);
  assert.equal(again.name, a.name);
  assert.deepEqual(h.room.gap.ledger.state.order, [a.name, b.name]);
  assert.deepEqual([a.desk.has('s1'), a.desk.things.has('s2'), b.desk.has('s2')], [true, false, true]);
  const fresh = h.desk(new Desk(), { name: a.name, key: a.key });       // the page was loaded again, and the old line is still open
  await h.pass(2000);
  assert.ok(again.shut && again.of('moved').length === 1 && fresh.name === a.name);
  assert.ok(fresh.desk.has('s1'));
  fresh.go();
  await h.pass(BACK_MS + 1000);
  const late = h.desk(new Desk(), { name: a.name, key: a.key });
  await h.pass(1000);
  assert.notEqual(late.name, a.name, 'after a while the name is gone');
  assert.equal(h.thing('s1').where, 'shelf');
});

for (const away of [5000, 700000]) test(`the server stops and starts again after ${away / 1000} s: the desks come back, nothing is lost, nothing is there twice`, async () => {
  const h = hall(), all = [h.desk(), h.desk(), h.desk()], ds = all.map(v => v.desk);
  ds[0].make('s1'); ds[0].make('s2'); ds[0].make('s3');
  await h.pass(1000);
  ds[0].send('s1', all[1].name);
  await h.pass(9000);
  ds[0].send('s2', all[2].name);
  await h.pass(2000);
  h.clock.t += away;
  h.open();                                                      // no close was heard: the process ended
  const newcomer = h.desk();
  assert.ok(!all.some(v => v.name === newcomer.name), 'a name is not given twice');
  await h.pass(1000);
  const back = all.map((v, i) => h.desk(ds[i], { name: v.name, key: v.key }));
  await h.pass(10000);
  assert.deepEqual(back.map(v => v.name), all.map(v => v.name));
  // What had waited longer than its patience in the gap has walked home.
  assert.deepEqual(['s1', 's2', 's3'].map(id => ds.concat(newcomer.desk).map(d => d.has(id) ? 1 : 0).join('')), ['0100', away > 50000 ? '1000' : '0010', '1000']);
  assert.equal(ds.concat(newcomer.desk).filter(d => d.cat).length, 1);
});

test('the server starts with nothing: what the desks have is written down again, also what has travelled', async () => {
  const h = hall(), a = h.desk(), b = h.desk();
  a.desk.make('s1');
  await h.pass(1000);
  a.desk.send('s1', b.name);
  await h.pass(9000);
  h.saved = null; h.open();
  for (const v of [a, b]) v.desk.answer('gap_leave', {});        // page.js does this when it is given another name
  const [a2, b2] = [h.desk(a.desk, a), h.desk(b.desk, b)];
  await h.pass(1000);
  assert.ok(b2.desk.has('s1'));
  assert.equal(h.thing('s1').where, b2.name);
  b2.desk.send('s1', a2.name, 'left');
  await h.pass(9000);
  assert.ok(a2.desk.has('s1') && !b2.desk.things.has('s1'));
});

test('a message is one of those that are written down, with fields of the right kind and no others', () => {
  assert.deepEqual(read('{"t":"cursor","x":0.5,"y":1,"on":"wib","rm":"-rf"}', 'visitor'), { t: 'cursor', x: 0.5, y: 1, on: 'wib' });
  for (const bad of ['{"t":"cursor","x":2,"y":0}', '{"t":"cursor","y":0}', '{"t":"toString"}', '{"t":"view"}', '{"t":"call","name":"constructor"}', '{"t":"cursor","x":0,"y":0,"on":"a b"}']) assert.equal(read(bad, 'visitor'), null, bad);
  assert.equal(read('{"t":"hello","desk":1}', 'room'), null);        // what only a visitor says does not come from a room
  for (const [t, m] of Object.entries(MESSAGES)) assert.ok(m.says && ['visitor', 'room', 'both'].includes(m.from), t);
});

test('the address of a room, however it was given', () => {
  const name = newRoom(), at = `wss://rooms.example/parties/gap/${name}`;
  assert.ok(isFriends(name) && newRoom() !== name && !isFriends('friends-of-mine') && !isFriends('lobby'));
  const page = link('https://desk.example/embed/gap.html?desks=1', at);
  for (const given of [at, `${name}@rooms.example`, page, ` ${page}\n`]) assert.equal(address(given), at);
  assert.equal(address('lobby@127.0.0.1:1999'), 'ws://127.0.0.1:1999/parties/gap/lobby');
  for (const none of ['', 'lobby', 'https://desk.example/', 'javascript:alert(1)', 'ftp://a/b', null]) assert.equal(address(none), '');
  assert.equal(nameOf(at), name);
});

test('among friends a desk may send words and apps, and has the name it asked for', async () => {
  const f = hall({ friends: true }), a = f.desk(), b = f.desk();
  assert.equal(a.of('you')[0].friends, 1);
  const c = f.come((n, x) => new Desk().answer(n, x));
  c.go();
  const d = f.come(null);
  d.say({ t: 'call', name: 'niff' });
  assert.equal(d.name, 'niff');
  const e = f.come(null);
  e.say({ t: 'call', name: 'niff' });
  assert.notEqual(e.name, 'niff');                             // there is one of each name
  await f.pass(1000);
  Object.assign(a.desk.things, {}); a.desk.make('app1', 'app'); a.desk.things.get('app1').body = 'app Tea\ntext hello\u0007';
  a.desk.make('n1', 'note'); a.desk.things.get('n1').text = 'come over';
  await f.pass(1000);
  a.desk.send('app1', b.name); a.desk.send('n1', b.name);
  await f.pass(12000);
  assert.ok(b.desk.has('app1') && b.desk.has('n1'));
  assert.equal(b.desk.things.get('app1').body, 'app Tea\ntext hello');
  assert.equal(b.desk.things.get('n1').text, 'come over');
  const s = hall(), x = s.desk();                              // a stranger's app is not written down
  x.desk.make('app2', 'app'); x.desk.things.get('app2').body = 'app Tea';
  await s.pass(2000);
  assert.equal(s.thing('app2'), undefined);
});

test('a page is the room for its own frames: the same messages over a MessagePort, and hands over desks', async () => {
  const h = hall({ friends: true, now: Date.now }), desks = [new Desk(), new Desk()], got = [], lines = [];
  const all = desks.map((d, i) => {
    const log = [];
    got.push(log);
    return new Visitor({ name: ['wib', 'wob'][i], run: async (n, a) => d.answer(n, a), on: { cursor: m => log.push(m), away: w => log.push(w) },
      open: () => { const c = new MessageChannel(), line = overPort(c.port1), id = 'f' + lines.length; lines.push(line); line.onmessage = m => h.room.message(id, m.data); line.onclose = () => h.room.close(id); h.room.connect(id, line.send, line.close); return overPort(c.port2); } });
  });
  const until = async (what, ask) => { for (let i = 0; i < 100; i++) { await h.room.step(); if (ask()) return; await new Promise(r => setTimeout(r, 20)); } assert.fail(what); };
  await until('both desks are in the row', () => h.room.view().order.length === 2);
  assert.deepEqual(all.map(v => v.name), ['wib', 'wob']);
  all[0].tell({ t: 'cursor', on: 'wob', x: 0, y: 0.5 });
  await until('the hand is seen', () => got[1].length);
  assert.deepEqual(got[1][0], { t: 'cursor', who: 'wib', x: 0, y: 0.5, on: 'wob' });
  lines[0].close();                                            // the line breaks: it comes back under its own name
  await until('it notices', () => got[0].includes('lost'));
  await new Promise(r => setTimeout(r, 1400));
  await until('it is back', () => all[0].inside && all[0].name === 'wib');
  all.forEach(v => v.stop());
  await new Promise(r => setTimeout(r, 50));
  assert.equal(h.room.people.size, 0);
});

test('hands: a desk is told of those over it, and its own goes to the others', async () => {
  const told = { wib: [], wob: [] }, out = [], at = { t: 0 }, hands = new Hands({ moved: m => out.push(m), now: () => at.t });
  let mine = null;
  hands.add('wib', async (n, a) => { told.wib.push(a.hands); return JSON.stringify({ ok: true, hand: mine }); });
  hands.add('wob', async (n, a) => { told.wob.push(a.hands); return 'err unknown command'; });
  mine = { x: 0, y: 250, on: 'wob' };                          // held at the edge of its screen
  await hands.step(); await hands.step();
  assert.equal(told.wob.at(-1), 'wib:0:250');
  assert.equal(told.wib.at(-1), '');
  assert.equal(out.length, 1);
  at.t = 16000; await hands.step();
  assert.equal(told.wob.at(-1), '');                           // it has not moved for a while
});
