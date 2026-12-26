/* The ledger of the Gap: where every thing is, for any number of WibWob-DOS desks (docs/crossings.md).
 *
 * Wob's rules, 25 December 2026. A thing is in exactly one place: a desk, the gap, or the lost property shelf. A desk lets go only
 * when the other side has signed. The same crossing sent twice lands once. When the other side is shut, the thing waits where it
 * can be seen, then walks home. It is never lost and never copied.
 *
 * Setting out raises the thing's hop by one, and every move is made only from the place and hop the ledger has, so a late or
 * repeated message changes nothing. No clock, network or page in here: `now` is passed in, and the whole state is one JSON value (`state`).
 */

export const TIMES = {
  cross: 7000,       // ms a thing is in the gap at least: slower than you expect
  patience: 45000,   // how long it waits at a shut door before it turns round
  away: 20000,       // how long a desk may be gone before Scramble gets up from it
  lost: 600000       // and before the things on it go to the shelf
};
const KINDS = ['seed', 'rain', 'note', 'drawing', 'beat', 'app'];
const BODY = 8000, BODIES = 12;                       // an app's text, and how many the ledger carries at a time
const GUEST_KINDS = ['seed', 'rain', 'beat'];        // a stranger's desk sends no words and no drawings of its own
const MOST = 200, LOG = 12, RECEIPTS = 60;
const GUEST_THINGS = 12, GUEST_VALUES = 8, GUEST_LEAP = 100;   // one stranger cannot fill the ledger, or count so high that nobody can answer
// A name a stranger may have written: a string, and not one that every object has already (constructor, __proto__).
const named = re => ({ test: s => typeof s === 'string' && re.test(s) && !(s in {}) });
const WORD = named(/^[\w.-]{1,24}$/), ID = named(/^[\w.-]{1,32}$/);

const line = (s, n) => [...String(s == null ? '' : s)].filter(c => c >= ' ' && c !== '\x7f').slice(0, n).join('');
const rows = s => String(s == null ? '' : s).split('\n').slice(0, 12).map(l => line(l, 40)).join('\n');
const colours = s => String(s == null ? '' : s).slice(0, 492).replace(/[^0-9a-fA-F.\n]/g, '.');      // a hex digit for each cell of a drawing
export const whole = (v, low, high, or) => Number.isFinite(+v) ? Math.max(low, Math.min(high, Math.round(+v))) : or;

export class Ledger {
  constructor(state, times) {
    this.times = { ...TIMES, ...times };
    this.state = state || { n: 0, things: {}, desks: {}, order: [], values: {}, receipts: [] };
  }

  // ---- desks, left to right in the order they came ----
  join(desk, now, guest = false) {
    if (!WORD.test(desk)) return 'a desk needs a short name';
    const s = this.state, was = s.desks[desk];
    s.desks[desk] = { ...was, here: true, guest: !!guest, open: was ? was.open : true, warmth: 0, since: now };
    if (!s.order.includes(desk)) s.order.push(desk);
    // There is one of her, and she starts where the first desk is.
    if (!s.things.scramble) s.things.scramble = { id: 'scramble', hop: 1, kind: 'cat', name: 'cat', by: 'scramble', text: '', fg: 15, home: desk, where: desk, since: now, travelled: 0, log: [] };
    s.n++;
    return '';
  }
  leave(desk, now) {
    const d = this.state.desks[desk];
    if (d && d.here) { d.here = false; d.since = now; this.state.n++; }
  }
  // Its place in the row goes too, for a visitor who will not come back. Whatever was on it goes to the shelf.
  forget(desk, now) {
    const s = this.state;
    for (const t of Object.values(s.things)) if (t.where === desk) this.#move(t, t.id === 'scramble' ? 'gap' : 'shelf', now, { from: desk, to: '' });
    delete s.desks[desk];
    s.order = s.order.filter(o => o !== desk);
    s.n++;
  }
  next(desk, edge) {
    const o = this.state.order, i = o.indexOf(desk);
    return i < 0 ? '' : o[i + (edge === 'left' ? -1 : 1)] || '';
  }
  open(desk) { const d = this.state.desks[desk]; return !!d && d.here && d.open; }

  // ---- things ----
  // A thing made on a desk, or changed there since. Returns '' or why it is not written down.
  adopt(desk, t, now) {
    const s = this.state, d = s.desks[desk];
    if (!d) return 'no desk ' + desk;
    if (!t || !ID.test(t.id) || t.id === 'scramble') return 'a thing needs an id';
    const old = s.things[t.id];
    if (old && (old.where !== desk || old.hop !== +t.hop)) return 'it is somewhere else';
    if (!(d.guest ? GUEST_KINDS : KINDS).includes(t.kind)) return d.guest ? 'a guest sends seeds, rain and beats' : 'no such kind';
    if (!old && Object.keys(s.things).length >= MOST) return 'the ledger is full';
    if (!old && t.kind === 'app' && Object.values(s.things).filter(o => o.body).length >= BODIES) return 'there are apps enough on their way';
    if (!old && d.guest && Object.values(s.things).filter(o => o.home === desk).length >= GUEST_THINGS) return 'a guest has enough out already';
    const now_ = { kind: t.kind, text: d.guest ? '' : rows(t.text), name: d.guest ? t.kind : line(t.name, 32) || t.kind, by: d.guest ? desk : line(t.by, 24),
      ...(t.kind === 'app' ? { body: String(t.body || '').replace(/[^\n -\uffff]/g, '').slice(0, BODY) } : {}),
      fg: whole(t.fg, 0, 15, 7), ink: d.guest ? '' : colours(t.ink), paper: d.guest ? '' : colours(t.paper), key: WORD.test(t.key) && WORD.test(t.value) ? t.key : '', value: WORD.test(t.key) && WORD.test(t.value) ? t.value : '' };
    if (old) Object.assign(old, now_);
    else s.things[t.id] = { id: t.id, hop: whole(t.hop, 0, 1e5, 0), ...now_, home: desk, where: desk, since: now, travelled: 0, log: [] };
    s.n++;
    return '';
  }
  // to: any desk of the row; without one, the desk next to that edge.
  depart(id, hop, desk, edge, at, now, to = '') {
    const t = this.state.things[id];
    if (!t || t.where !== desk || t.hop !== +hop) return false;
    this.#move(t, 'gap', now, { from: desk, to: WORD.test(to) && this.state.desks[to] ? to : this.next(desk, edge) || desk, edge: edge === 'left' ? 'left' : 'right', at: whole(at, 0, 1000, 500), turned: false });
    return true;
  }
  sign(id, hop, desk, now) {
    const t = this.state.things[id];
    if (!t || t.where !== 'gap' || t.hop !== +hop || t.to !== desk) return false;
    const from = t.from;
    t.travelled += from === desk ? 0 : 1;
    this.#move(t, desk, now, {});
    this.#receipt(now, t, from, desk);
    return true;
  }
  // Rain that has rained, or something put away where it lay.
  end(id, desk, now) {
    const t = this.state.things[id];
    if (!t || t.where !== desk || id === 'scramble') return false;
    this.#receipt(now, t, desk, '');
    delete this.state.things[id];
    this.state.n++;
    return true;
  }
  // From the shelf to a desk that takes it.
  claim(id, desk, now) {
    const t = this.state.things[id];
    if (!t || t.where !== 'shelf' || !this.state.desks[desk]) return false;
    this.#move(t, 'gap', now, { from: '', to: desk, edge: 'right', turned: false });
    return true;
  }
  // What may land now.
  due(now) { return Object.values(this.state.things).filter(t => t.where === 'gap' && t.to && now - t.since >= this.times.cross); }
  on(desk) { return Object.values(this.state.things).filter(t => t.where === desk); }

  // Time passes: whoever waited long enough at a shut door turns round, and what nobody takes goes to the shelf.
  tick(now) {
    const s = this.state, T = this.times;
    for (const t of Object.values(s.things)) {
      if (t.where === 'gap') {
        if (t.id === 'scramble' && !this.open(t.to)) {                  // she does not wait at doors: she picks another desk, or the bench
          const to = this.open(t.from) ? t.from : s.order.find(d => this.open(d)) || '';
          if (to && to !== t.to) this.#move(t, 'gap', now, { to, turned: true });
        } else if (now - t.since >= T.cross + T.patience && t.id !== 'scramble') {
          if (t.turned || !t.from || t.from === t.to) this.#move(t, 'shelf', now, {});
          else this.#move(t, 'gap', now, { from: t.to, to: t.from, edge: t.edge === 'left' ? 'right' : 'left', turned: true });
        }
        continue;
      }
      const d = s.desks[t.where];
      if (t.where === 'shelf' || !d || d.here) continue;
      if (t.id === 'scramble' && now - d.since >= T.away) this.#move(t, 'gap', now, { from: t.where, to: '', edge: 'right', at: 800, turned: true });
      else if (t.id !== 'scramble' && now - d.since >= T.lost) this.#move(t, 'shelf', now, { from: t.where, to: '' });
    }
  }

  // ---- values that desks share: the newest wins, and of two as new, the later name ----
  value(desk, v) {
    if (!v || !WORD.test(v.key) || !WORD.test(v.value)) return false;
    const old = this.state.values[v.key], d = this.state.desks[desk], guest = d && d.guest;
    const n = whole(v.n, 1, guest ? (old ? old.n : 0) + GUEST_LEAP : 1e9, 0);
    if (guest && old && old.by === desk && old.value === v.value) return false;
    if (!n || old && (n < old.n || n === old.n && (v.value === old.value || desk <= old.by))) return false;
    if (!old) {
      const all = this.state.values, keys = Object.keys(all);
      if (guest && keys.filter(k => all[k].by === desk).length >= GUEST_VALUES) return false;
      if (keys.length >= 32) {                                // the place of one whose author has left, if there is one
        const free = keys.find(k => !this.state.desks[all[k].by]);
        if (!free) return false;
        delete all[free];
      }
    }
    this.state.values[v.key] = { value: v.value, by: desk, n };
    this.state.n++;
    return true;
  }

  #move(t, where, now, more) {
    if (where !== t.to) t.hop++;                             // landing where it was going keeps the hop it travelled with
    t.log = [...t.log, [t.hop, where, now]].slice(-LOG);
    Object.assign(t, { from: '', to: '', edge: 'right', at: 500, turned: false }, where === 'gap' ? { from: t.from, edge: t.edge, at: t.at } : {}, more, { where, since: now });
    this.state.n++;
  }
  #receipt(now, t, from, to) {
    this.state.receipts = [...this.state.receipts, { n: this.state.n, at: now, id: t.id, hop: t.hop, name: t.name, by: t.by, from, to }].slice(-RECEIPTS);
  }
}

// A receipt as a sentence: every crossing is also a line of text.
export function says(r) {
  const who = r.id === 'scramble' ? 'Scramble' : `the ${r.name}${r.by ? ` (${r.by})` : ''}`;
  if (!r.to) return `${who} was used up on ${r.from}`;
  if (r.from === r.to) return `${who} came home to ${r.to}`;
  return `${r.to} signed for ${who}${r.from ? ' from ' + r.from : ''}`;
}
