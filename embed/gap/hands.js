/* Whose hand is where, for desks in terminals (docs/rooms-gap.md). A desk is told the hands that are over it (gap_hands) and answers
 * with its person's own: over itself, or, when the mouse is held at the edge of its screen, just inside the desk next door.
 *
 *   const hands = new Hands({ moved: m => room.tell({ t: 'cursor', ...m }) });
 *   hands.add('wib', run);   hands.put({ who, on, x, y });   setInterval(() => hands.step(), 100);
 */
const RESTS = 15000;                                          // a hand that has not moved for so long is taken away

export class Hands {
  constructor({ moved = () => {}, now = Date.now } = {}) { this.moved = moved; this.now = now; this.ports = new Map(); this.over = new Map(); }
  add(name, run) { this.ports.set(name, { name, run, own: '', busy: false }); return this; }
  remove(name) { this.ports.delete(name); this.over.delete(name); }
  put({ who, on, x, y }) { if (on) this.over.set(who, { on, x, y, at: this.now() }); else this.over.delete(who); }

  async step() {
    const now = this.now();
    for (const [who, h] of this.over) if (now - h.at > RESTS) this.over.delete(who);
    await Promise.all([...this.ports.values()].map(p => this.#ask(p)));
  }
  async #ask(p) {
    if (p.busy) return;
    p.busy = true;
    try {
      const here = [...this.over].filter(([who, h]) => h.on === p.name && who !== p.name);
      const a = JSON.parse(await p.run('gap_hands', { hands: here.map(([who, h]) => `${who}:${Math.round(h.x * 1000)}:${Math.round(h.y * 1000)}`).join(',') }));
      const own = JSON.stringify(a.hand || null);
      if (own !== p.own) {
        p.own = own;
        if (a.hand) { const m = { on: a.hand.on || p.name, x: a.hand.x / 1000, y: a.hand.y / 1000 }; this.put({ who: p.name, ...m }); this.moved(m); }
      }
    } catch { /* the desk is not running, or has no hands */ }
    p.busy = false;
  }
}
