/* The Gap: links WibWob-DOS desks through one ledger (docs/crossings.md).
 *
 *   const gap = new Gap({ saved, save });
 *   gap.add('wib', (command, args) => wibDesk.command(command, args));   // any way to run a command and get its answer
 *   gap.add('wob', ...);
 *   setInterval(() => gap.step(), 300);
 *
 * A desk is asked what it has (gap_state) and told what the ledger says; it is never asked to run anything that came from another
 * desk. Each step puts right whatever differs, so a desk that was reloaded gets its things back, and a thing that is somewhere
 * else according to the ledger is taken off. The same class runs in a page, in a room on a server and beside native desks.
 */
import { Ledger, says, whole } from './ledger.js';
export { Ledger, says };

const ok = a => typeof a === 'string' && a.startsWith('ok');
const LATE = 1000;          // ms a round waits for the slowest desk
// A desk's answer, whatever it sent: five lists of objects, none longer than a desk can hold.
function state(text) {
  const st = JSON.parse(text);
  if (!st || !st.ok) return null;
  for (const k of ['things', 'made', 'spent', 'out', 'shared']) st[k] = (Array.isArray(st[k]) ? st[k] : []).filter(t => t && typeof t === 'object').slice(0, 64);
  return st;
}

export class Gap {
  constructor({ saved, save, times, now = Date.now, changed } = {}) {
    this.ledger = new Ledger(saved, times);
    this.now = now; this.save = save; this.changed = changed;
    this.ports = new Map();
    for (const d of Object.values(this.ledger.state.desks)) if (d.here) Object.assign(d, { here: false, since: now() });   // until each says it is here again
    this.seen = this.ledger.state.n;
  }

  // wake: called when something is due at a desk that is asleep (a map runs only a few desks at a time).
  add(name, run, { guest = false, wake = null } = {}) { this.ports.set(name, { name, run, guest, wake, up: false, row: '' }); return this; }
  remove(name) { this.ports.delete(name); this.ledger.leave(name, this.now()); this.#tell(); }

  // One round. Every desk has a lane of its own and never two at once, so a slow or silent one keeps only itself waiting.
  async step() {
    this.ledger.tick(this.now());
    const lanes = [...this.ports.values()].map(p => p.lane = p.lane || this.#lane(p).catch(() => {}).then(() => { p.lane = null; }));
    let late;
    await Promise.race([Promise.all(lanes), new Promise(r => { late = setTimeout(r, LATE); })]);
    clearTimeout(late);
    this.#tell();
  }
  async #lane(p) {
    const st = (await this.#ask(p))[1];
    if (st) await this.#settle(p, st);
    for (const t of this.ledger.due(this.now())) if (t.to === p.name) await this.#deliver(t);
    if (st) await this.#row(p);
  }

  async #ask(p) {
    let st = null;
    try { st = state(await p.run(p.up ? 'gap_state' : 'gap_join', p.up ? {} : { desk: p.name })); } catch { /* it is not running */ }
    if (this.ports.get(p.name) !== p) return [p, null];
    if (st && !st.joined && p.up) { p.up = false; return this.#ask(p); }          // it was reloaded between two rounds
    if (!st) { if (p.up) this.ledger.leave(p.name, this.now()); p.up = false; return [p, null]; }
    if (!p.up) {
      this.ledger.join(p.name, this.now(), p.guest); p.up = true; p.row = '';
      const seat = [...this.ports.keys()], at = n => seat.includes(n) ? seat.indexOf(n) : seat.length;
      if (!p.guest) this.ledger.state.order.sort((a, b) => at(a) - at(b));                      // the row is as it was laid out, whoever wakes first
    }
    const d = this.ledger.state.desks[p.name], open = st.door === 'open', warmth = whole(st.warmth, 0, 100, 0);
    if (d.open !== open) this.ledger.state.n++;
    Object.assign(d, { open, warmth, cols: whole(st.cols, 0, 999, 80), rows: whole(st.rows, 0, 999, 25) });
    return [p, st];
  }

  async #settle(p, st) {
    const L = this.ledger, S = L.state, now = this.now(), gone = (id, hop) => p.run('gap_gone', { id, hop });
    const has = new Set([...st.things, ...st.out, ...st.spent].map(t => t.id));
    if (st.cat) has.add('scramble');
    try {
      for (const t of st.made) {
        const rec = S.things[t.id];
        if (rec && rec.where !== p.name) { await gone(t.id, rec.hop); continue; }   // the ledger knows better
        if (!L.adopt(p.name, t, now)) await p.run('gap_known', { id: t.id });   // what is refused stays on its own desk
        has.add(t.id);
      }
      for (const o of st.out) {
        const rec = S.things[o.id];
        if (rec && rec.where === 'gap' && rec.from === p.name || L.depart(o.id, o.hop, p.name, o.edge, o.at, now, o.to)) continue;   // on its way
        if (rec && rec.where === 'gap' && rec.to === p.name) continue;                                  // on its way home
        if (rec) await gone(o.id, rec.hop);                                                             // signed for elsewhere
        else await p.run('gap_gone', { id: o.id, back: 1 });                                            // not one the ledger takes
      }
      for (const t of st.spent) { L.end(t.id, p.name, now); await gone(t.id, t.hop); }
      const held = new Set(st.out.map(o => o.id));
      for (const t of st.things) {
        const rec = S.things[t.id];
        if (held.has(t.id)) continue;
        if (!rec || rec.where !== p.name) await gone(t.id, rec ? rec.hop : 1e6);
      }
      if (st.cat && S.things.scramble.where !== p.name) await gone('scramble', S.things.scramble.hop);
      for (const t of L.on(p.name)) if (!has.has(t.id)) await p.run('gap_take', { ...parcel(t), lies: 1 });   // it was here before
      for (const v of st.shared) L.value(p.name, v);
      for (const key in S.values) {
        const v = S.values[key], mine = st.shared.find(o => o.key === key);
        if (!mine || mine.n < v.n || mine.n === v.n && mine.value !== v.value) await p.run('gap_value', { key, ...v });
      }
    } catch { /* it went away halfway: the next round puts it right */ }
  }

  async #deliver(t) {
    const p = this.ports.get(t.to);
    if (!p) return;
    if (!p.up) { if (p.wake) p.wake(); return; }
    let a = '';
    try { a = await p.run('gap_take', { ...parcel(t), travelled: t.travelled + (t.from === t.to ? 0 : 1), ...(t.home === t.to || t.turned ? { home: 1 } : {}) }); } catch { return; }
    if (!ok(a)) return;                                       // shut or full: it waits
    const from = t.from;
    if (this.ledger.sign(t.id, t.hop, t.to, this.now()) && from !== t.where) {
      const back = this.ports.get(from);
      if (back && back.up) back.run('gap_gone', { id: t.id, hop: t.hop }).catch(() => {});
    }
  }

  // Every desk knows the whole row, so a thing can be sent to any of them and the cat can go to the warmest.
  async #row(p) {
    const S = this.ledger.state, row = S.order.map(n => `${n}:${this.ledger.open(n) ? 1 : 0}:${S.desks[n].here ? Math.round(S.desks[n].warmth / 5) * 5 : 0}`).join(',');
    if (p.row === row) return;
    try { if (ok(await p.run('gap_row', { desks: row }))) p.row = row; } catch { /* the next round */ }
  }

  // A sign on one desk for something that happened to a neighbour (chain.js).
  sign(desk, args) { const p = this.ports.get(desk); return p && p.up ? p.run('gap_sign', args) : Promise.resolve('err not here'); }

  #tell() {
    if (this.seen === this.ledger.state.n) return;
    this.seen = this.ledger.state.n;
    if (this.save) this.save(this.ledger.state);
    if (this.changed) this.changed(this.ledger.state);
  }
}

// What a desk is given of a thing: the place it goes to is the other side of the edge it left by.
const parcel = t => ({ id: t.id, hop: t.hop, kind: t.kind, text: t.text, name: t.name, by: t.by, fg: t.fg, ink: t.ink || '', paper: t.paper || '', key: t.key, value: t.value, ...(t.body ? { body: t.body } : {}),
  travelled: t.travelled, edge: t.edge === 'left' ? 'right' : 'left', at: t.at == null ? 500 : t.at });
