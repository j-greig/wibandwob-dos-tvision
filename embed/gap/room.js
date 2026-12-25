/* A room on a server: desks and visitors in different browsers, one Gap (docs/rooms-gap.md). It knows no transport: whoever runs it
 * calls connect, message, close and step, and gives each connection a send(text) and a shut(). partykit/src/gap.ts does.
 *
 * To the room    {t:'hello', desk?}   this connection has a desk that can be asked things
 *                {t:'back', name, key}   it was here before under that name; the answer is another 'you'
 *                {t:'answer', n, text}   {t:'cursor', x, y}   x and y are 0..1 of the page   {t:'claim', id}
 * From the room  {t:'you', name, key}   {t:'run', n, name, args}   only gap_ commands (the page refuses any other)
 *                {t:'view', ...}   what is where   {t:'here', who:[name]}   {t:'cursor', who, x, y}   {t:'bye', who}
 *                {t:'full'}   {t:'moved'}   the same visitor came in again elsewhere; this connection is closed
 *
 * A visitor is a made-up name and a place on the page. Nothing else about them is asked for, kept or passed on.
 */
import { Gap } from './gap.js';

const WHO = ['moth', 'kettle', 'lighthouse', 'sprout', 'ladder', 'button', 'beetle', 'thimble', 'comet', 'puddle', 'lantern', 'biscuit'];
const MOST_DESKS = 12, MOST_VISITORS = 60, MOST_CHARS = 32768, PER_SECOND = 40, FLOOD = 400, CURSOR_MS = 60;
const MOST_SEATS = 24;        // desks the row remembers, those that went a moment ago too
const SHELF = 40;             // things on the shelf; past that the oldest goes, or strangers could fill the ledger for good
const HELD = 12;              // things one desk may have when it claims another
const ASK_MS = 4000;
export const BACK_MS = 60000; // how long a visitor who dropped out keeps their name, their place and what is on their desk

const secret = () => [...crypto.getRandomValues(new Uint8Array(16))].map(b => b.toString(16).padStart(2, '0')).join('');

export class Room {
  // saved: what save() was last given.
  constructor({ saved, save, now = Date.now, ...options } = {}) {
    this.now = now;
    this.people = new Map();                                  // connection id -> visitor
    this.seats = new Map(saved ? saved.seats : []);           // name of a desk -> the key that proves it is theirs
    this.count = saved ? saved.count : 0;                     // goes on after a restart: a name is never given twice
    this.gap = new Gap({ ...options, now, saved: saved && saved.ledger, save: save && (() => save(this.#pack())), changed: () => this.#all({ t: 'view', ...this.view() }) });
  }

  connect(id, send, shut = () => {}) {
    if (this.people.has(id)) return false;
    if (this.people.size >= MOST_VISITORS) { try { send(JSON.stringify({ t: 'full' })); } catch { /* it has gone */ } return false; }
    const p = { id, send, shut, who: `${WHO[this.count % WHO.length]}-${++this.count}`, key: secret(), desk: '', asks: new Map(), n: 0, second: 0, heard: 0, cursorAt: 0, cursor: null };
    this.people.set(id, p);
    this.#welcome(p);
    return true;
  }

  message(id, text) {
    const p = this.people.get(id), now = this.now();
    if (!p) return;
    if (now - p.second >= 1000) { p.second = now; p.heard = 0; }
    if (++p.heard > PER_SECOND) { if (p.heard > FLOOD) this.#out(p); return; }      // before it is read: reading is what costs
    if (typeof text !== 'string' || text.length > MOST_CHARS) return;
    let m;
    try { m = JSON.parse(text); } catch { return; }
    if (!m || typeof m !== 'object') return;
    if (m.t === 'answer') {                                    // one for each question asked, and that one is not counted
      const done = p.asks.get(m.n);
      if (done) { p.heard--; p.asks.delete(m.n); done(typeof m.text === 'string' ? m.text : ''); }
    } else if (m.t === 'cursor') {
      const on = v => typeof v === 'number' && v >= 0 && v <= 1;
      if (on(m.x) && on(m.y)) { p.cursor = { x: +m.x.toFixed(4), y: +m.y.toFixed(4) }; this.#cursor(p, now); }
    } else if (m.t === 'back') { if (!p.asked) { p.asked = true; this.#back(p, m); } }
    else if (m.t === 'hello' && m.desk && !p.desk && this.gap.ports.size < MOST_DESKS) this.#seat(p);
    else if (m.t === 'claim' && p.desk && typeof m.id === 'string') {
      const L = this.gap.ledger;
      if (L.open(p.desk) && Object.values(L.state.things).filter(t => t.where === p.desk || t.where === 'gap' && t.to === p.desk).length < HELD) L.claim(m.id, p.desk, now);
    }
  }

  // The desk keeps its place for BACK_MS: most who drop out come back.
  close(id) {
    const p = this.people.get(id);
    if (!p) return;
    this.people.delete(id);
    for (const done of p.asks.values()) done('');
    if (p.desk) { this.gap.remove(p.desk); if (!this.gap.ledger.state.desks[p.desk]) this.seats.delete(p.desk); }
    this.#all({ t: 'bye', who: p.who });
    this.#here();
  }

  async step() {
    const L = this.gap.ledger, now = this.now();
    for (const name of L.state.order.slice()) { const d = L.state.desks[name]; if (!d.here && now - d.since >= BACK_MS && !this.gap.ports.has(name)) this.#forget(name); }
    const shelf = L.on('shelf').sort((a, b) => a.since - b.since);
    for (const t of shelf.slice(0, Math.max(0, shelf.length - SHELF))) L.end(t.id, 'shelf', now);
    for (const p of this.people.values()) if (p.cursor) this.#cursor(p, now);        // where it came to rest
    await this.gap.step();
  }

  view() {
    const s = this.gap.ledger.state;
    return {
      now: this.now(), order: s.order, desks: s.desks, receipts: s.receipts.slice(-12), values: s.values,
      things: Object.values(s.things).map(({ id, kind, name, by, text, where, from, to, edge, at, since, hop, travelled }) => ({ id, kind, name, by, text, where, from, to, edge, at, since, hop, travelled }))
    };
  }

  #welcome(p) {
    this.#to(p, { t: 'you', name: p.who, key: p.key });
    this.#to(p, { t: 'view', ...this.view() });
    this.#here();
  }

  // Only the key gives a name back. Whoever still sits there under it is the same visitor on a line that died, or in another tab.
  #back(p, m) {
    if (!p.desk && typeof m.name === 'string' && typeof m.key === 'string' && this.seats.get(m.name) === m.key) {
      const old = [...this.people.values()].find(o => o.who === m.name);
      if (old && old !== p) { this.#to(old, { t: 'moved' }); this.#out(old); }
      this.#all({ t: 'bye', who: p.who }, p);
      p.who = m.name; p.key = m.key;
    }
    this.#welcome(p);
  }

  #seat(p) {
    const L = this.gap.ledger, order = L.state.order;
    if (!order.includes(p.who) && order.length >= MOST_SEATS) {
      const gone = order.filter(o => !this.gap.ports.has(o)).sort((a, b) => L.state.desks[a].since - L.state.desks[b].since)[0];
      this.#forget(gone);
    }
    p.desk = p.who;                                           // the room names it, so nobody can be somebody else
    this.seats.set(p.desk, p.key);
    this.gap.add(p.desk, (name, args) => this.#ask(p, name, args), { guest: true });
  }
  #forget(name) { this.gap.ledger.forget(name, this.now()); this.seats.delete(name); }

  #out(p) { this.close(p.id); try { p.shut(); } catch { /* it has gone */ } }

  // The more there are, the less often each is passed on: sixty hands at once would be thousands of messages a second.
  #cursor(p, now) {
    if (now - p.cursorAt < Math.max(CURSOR_MS, this.people.size * 10)) return;
    p.cursorAt = now;
    this.#all({ t: 'cursor', who: p.who, ...p.cursor }, p);
    p.cursor = null;
  }

  // What is kept fits one value of a Durable Object (128 KB): the ledger with a short memory of where each thing has been.
  #pack() {
    const s = this.gap.ledger.state, things = {};
    for (const id in s.things) things[id] = { ...s.things[id], log: s.things[id].log.slice(-2) };
    return { count: this.count, seats: [...this.seats], ledger: { ...s, things } };
  }

  #ask(p, name, args) {
    return new Promise((done, fail) => {
      if (this.people.get(p.id) !== p) { fail(new Error('it has gone')); return; }
      const n = ++p.n, late = setTimeout(() => { p.asks.delete(n); fail(new Error('no answer')); }, ASK_MS);
      p.asks.set(n, text => { clearTimeout(late); done(text); });
      this.#to(p, { t: 'run', n, name, args });
    });
  }
  #here() { this.#all({ t: 'here', who: [...this.people.values()].map(p => p.who) }); }
  #to(p, m) { try { p.send(JSON.stringify(m)); } catch { /* it has gone; close says so */ } }
  #all(m, but) { const text = JSON.stringify(m); for (const p of [...this.people.values()]) if (p !== but) try { p.send(text); } catch { /* the same */ } }
}
