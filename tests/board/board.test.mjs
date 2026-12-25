// Joined boards without a desktop (docs/board.md). usage: node --test tests/board/board.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import { Board } from '../../embed/gap/board.js';

let made = 0;
class FakeDesk {                                               // as app/board.cpp answers; loses some answers after acting on them
  constructor(random = () => 1, lose = 0) { this.random = random; this.lose = lose; this.reload(); }
  reload() { this.posts = []; this.board = 'b' + ++made; this.shut = false; }
  post(text) { const id = 'post' + String(++made).padStart(8, '0'); this.posts.push({ id, at: made, topic: 'general', by: 'x', source: 'visitor', desk: '', re: '', text }); return id; }
  run = async (name, a) => {
    let out;
    if (name === 'board_read') {
      const since = a.since > this.posts.length ? 0 : a.since, posts = this.posts.slice(since, since + 7);
      out = JSON.stringify({ ok: true, board: this.board, posts, next: since + posts.length, more: since + posts.length < this.posts.length });
    } else if (this.posts.some(p => p.id === a.id)) out = 'ok already';
    else if (this.shut) out = 'err shut';
    else { this.posts.push({ ...a, source: a.from }); out = 'ok taken'; }
    if (this.random() < this.lose) throw new Error('the line dropped');
    return out;
  };
  ids() { return this.posts.map(p => p.id).sort().join(); }
}
const steps = async (b, n) => { while (n--) await b.step(); };

test('four desks on a bad line, two of them reloaded: every board ends with every post once', async () => {
  let s = 7;
  const random = () => (s = s * 48271 % 2147483647) / 2147483647, names = ['a', 'b', 'c', 'd'];
  const desks = names.map(() => new FakeDesk(random, 0.3)), b = new Board(), all = new Set();
  names.forEach((n, i) => b.add(n, desks[i].run));
  for (let i = 0; i < 60; i++) {
    all.add(desks[i % 4].post('t' + i));
    if (i % 5 === 0) await b.step();
    if (i === 30) { await steps(b, 60); desks[1].reload(); }
  }
  await steps(b, 80);
  for (const d of desks) assert.equal(d.ids(), [...all].sort().join());
  assert.equal(desks[2].posts.find(p => p.text === 't0').desk, 'a');
});

test('a shut door is respected, and posts wait for it', async () => {
  const x = new FakeDesk(), y = new FakeDesk(), b = new Board().add('x', x.run).add('y', y.run);
  y.shut = true; x.post('one');
  await steps(b, 3);
  assert.equal(y.posts.length, 0);
  y.shut = false;
  await b.step();
  assert.equal(y.posts.length, 1);
});
