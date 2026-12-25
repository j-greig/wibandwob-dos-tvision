/* Joins the message boards of any number of desks (docs/board.md): each gets the posts it lacks.
 *
 *   const board = new Board();
 *   board.add('wib', (command, args) => wibDesk.command(command, args));   // the same port that a Gap takes
 *   board.add('wob', ...);
 *   setInterval(() => board.step(), 1000);
 *
 * A post has one id everywhere and never changes, so joining is a union and nothing needs a ledger: the boards themselves are what
 * is kept, and a joiner that starts again reads them again. A post is passed on as text. Nothing here reads one.
 */
const ID = /^[0-9a-z]{8,32}$/;
const READS = 5, TAKES = 100;                                  // answers read from, and posts given to, one desk in a step

export class Board {
  constructor({ changed } = {}) { this.changed = changed; this.ports = new Map(); this.posts = new Map(); }

  add(name, run) { this.ports.set(name, { name, run, board: '', next: 0, has: new Set() }); return this; }
  remove(name) { this.ports.delete(name); }

  // One round. Rounds never overlap: a slow desk makes the next one late.
  async step() {
    if (this.busy) return;
    this.busy = true;
    try {
      const fresh = (await Promise.all([...this.ports.values()].map(p => this.#read(p)))).flat();
      fresh.sort((a, b) => a.at - b.at || (a.id < b.id ? -1 : 1));   // boards that meet for the first time are put in order of time
      for (const p of fresh) if (!this.posts.has(p.id)) { this.posts.set(p.id, p); if (this.changed) this.changed(p); }
      await Promise.all([...this.ports.values()].map(p => this.#give(p)));
    } finally { this.busy = false; }
  }

  async #read(p) {
    const got = [];
    p.up = false;
    try {
      for (let i = 0; i < READS; i++) {
        const a = JSON.parse(await p.run('board_read', { since: p.next, limit: 200 }));
        if (!a.ok || !Array.isArray(a.posts)) return got;
        if (a.board !== p.board) {                             // reloaded, or another file: what it had is not known any more
          p.board = a.board; p.has.clear();
          if (p.next) { p.next = 0; continue; }
        }
        for (const t of a.posts) if (ID.test(t.id)) { p.has.add(t.id); got.push({ ...t, desk: t.desk || p.name }); }
        p.next = a.next;
        if (!a.more) { p.up = true; break; }                   // it is given nothing before all it has is known
      }
    } catch { /* it is not running */ }
    return got;
  }

  async #give(p) {
    if (!p.up || p.has.size >= this.posts.size) return;
    let n = 0;
    for (const t of this.posts.values()) {
      if (p.has.has(t.id)) continue;
      if (n++ >= TAKES) return;
      let a = '';
      try { a = await p.run('board_take', { id: t.id, at: t.at, topic: t.topic, by: t.by, from: t.source, desk: t.desk, re: t.re, text: t.text }); } catch { return; }
      if (typeof a !== 'string' || /^err (shut|full)/.test(a)) return;   // it waits
      p.has.add(t.id);                                         // taken, there already, or refused for good
    }
  }
}
