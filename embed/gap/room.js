/* A room on a server: desks and visitors in different browsers, one Gap (docs/crossings.md). It knows no transport: whoever runs it
 * calls connect, message and close, and gives each connection a send(text). partykit/src/gap.ts and tools/gap/hub.mjs do.
 *
 * To the room    {t:'hello', desk?}   this connection has a desk that can be asked things
 *                {t:'answer', n, text}   {t:'cursor', x, y}   x and y are 0..1 of the page   {t:'claim', id}
 * From the room  {t:'you', name}   {t:'run', n, name, args}   only gap_ commands (client.js refuses any other)
 *                {t:'view', ...}   what is where   {t:'cursor', who, x, y}   {t:'bye', who}
 *
 * A visitor is a made-up name and a place on the page. Nothing else about them is asked for, kept or passed on.
 */
import { Gap } from './gap.js';

const WHO = ['moth', 'kettle', 'lighthouse', 'sprout', 'ladder', 'button', 'beetle', 'thimble', 'comet', 'puddle', 'lantern', 'biscuit'];
const MOST_DESKS = 12, MOST_VISITORS = 60, MOST_BYTES = 32768, PER_SECOND = 40, CURSOR_MS = 60;

export class Room {
  constructor(options = {}) {
    this.now = options.now || Date.now;
    this.people = new Map();
    this.gap = new Gap({ ...options, changed: () => this.#all({ t: 'view', ...this.view() }) });
    this.count = 0;
  }

  connect(id, send) {
    if (this.people.size >= MOST_VISITORS) { send(JSON.stringify({ t: 'full' })); return false; }
    const who = `${WHO[this.count % WHO.length]}-${++this.count}`;
    const p = { id, send, who, desk: '', asks: new Map(), n: 0, second: 0, heard: 0, cursorAt: 0 };
    this.people.set(id, p);
    this.#to(p, { t: 'you', name: who });
    this.#to(p, { t: 'view', ...this.view() });
    return true;
  }

  message(id, text) {
    const p = this.people.get(id), now = this.now();
    if (!p || typeof text !== 'string' || text.length > MOST_BYTES) return;
    if (now - p.second >= 1000) { p.second = now; p.heard = 0; }
    let m;
    try { m = JSON.parse(text); } catch { return; }
    if (!m || typeof m !== 'object') return;
    if (m.t === 'answer') { const done = p.asks.get(m.n); if (done) { p.asks.delete(m.n); done(String(m.text)); } return; }   // one for each question asked
    if (++p.heard > PER_SECOND) return;
    if (m.t === 'cursor' && now - p.cursorAt >= CURSOR_MS && m.x >= 0 && m.x <= 1 && m.y >= 0 && m.y <= 1) {
      p.cursorAt = now;
      this.#all({ t: 'cursor', who: p.who, x: +(+m.x).toFixed(4), y: +(+m.y).toFixed(4) }, p);
    } else if (m.t === 'hello' && m.desk && !p.desk && this.gap.ports.size < MOST_DESKS) {
      p.desk = p.who;                                         // the room names it, so nobody can be somebody else
      this.gap.add(p.desk, (name, args) => this.#ask(p, name, args), { guest: true });
    } else if (m.t === 'claim' && p.desk) this.gap.ledger.claim(String(m.id), p.desk, now);
  }

  close(id) {
    const p = this.people.get(id);
    if (!p) return;
    this.people.delete(id);
    for (const done of p.asks.values()) done('');
    if (p.desk) { this.gap.remove(p.desk); this.gap.ledger.forget(p.desk, this.now()); }
    this.#all({ t: 'bye', who: p.who });
  }

  step() { return this.gap.step(); }

  view() {
    const s = this.gap.ledger.state;
    return {
      now: this.now(), order: s.order, desks: s.desks, receipts: s.receipts.slice(-12), values: s.values,
      things: Object.values(s.things).map(({ id, kind, name, by, text, where, from, to, edge, at, since, hop, travelled }) => ({ id, kind, name, by, text, where, from, to, edge, at, since, hop, travelled }))
    };
  }

  #ask(p, name, args) {
    return new Promise((done, fail) => {
      const n = ++p.n, late = setTimeout(() => { p.asks.delete(n); fail(new Error('no answer')); }, 4000);
      p.asks.set(n, text => { clearTimeout(late); done(text); });
      this.#to(p, { t: 'run', n, name, args });
    });
  }
  #to(p, m) { try { p.send(JSON.stringify(m)); } catch { /* it has gone; close says so */ } }
  #all(m, but) { for (const p of this.people.values()) if (p !== but) this.#to(p, m); }
}
