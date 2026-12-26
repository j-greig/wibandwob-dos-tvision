/* One desk's side of a room (docs/rooms-gap.md), for a page and for a terminal: it says who it is, answers what the ledger asks,
 * and comes back under the same name when the line breaks. What is shown of it is up to whoever made it.
 *
 *   new Visitor({ open: () => new WebSocket(url), run: (name, args) => desk.command(name, args), on: { view, cursor, ... } })
 *
 * open()    a new line (wire.js). run()   runs a command on the desk. ready()   false while the desk cannot answer yet.
 * name      what it would like to be called (a friends' room). pass   {name, key} from the last time; keep(pass) saves it.
 * on        you(name), view(m), here(names), cursor(m), bye(name), event(m), away(why). why: 'lost', 'full' or 'moved'.
 */
import { read } from './wire.js';

export class Visitor {
  constructor({ open, run, ready = () => true, name = '', pass = null, keep = () => {}, on = {} }) {
    Object.assign(this, { open, run, ready, wish: name, pass, keep, on });
    this.name = ''; this.friends = false; this.inside = false; this.over = false;
    this.joined = ''; this.tries = 0; this.asked = 0;
    this.#connect();
    // A desk in a room is asked something twice a second. One that never was says again that it is here (it was paused, or twelve
    // others were first); one that is asked no more is on a line that died without a word.
    this.watch = setInterval(() => { if (!this.inside || !this.ready()) return; if (!this.asked) this.hello(); else if (Date.now() - this.asked > 20000) this.#again(this.line); }, 5000);
  }

  tell(m) { if (this.line && this.line.readyState === 1) this.line.send(JSON.stringify(m)); }
  stop() { this.over = true; clearInterval(this.watch); clearTimeout(this.retry); if (this.line) this.line.close(); }

  // The room asks this desk things from here on. Under another name than before it starts afresh: what it had is written down again.
  async hello() {
    if (!this.inside || this.greeting || !this.ready()) return;
    this.greeting = true;
    try { if (this.joined && this.joined !== this.name) await this.run('gap_leave', {}); this.joined = this.name; this.tell({ t: 'hello', desk: 1 }); } catch { setTimeout(() => this.hello(), 2000); }
    this.greeting = false;
  }

  #say(what, ...more) { if (this.on[what]) this.on[what](...more); }
  #away(why) { this.inside = false; this.#say('away', why); }

  // Away and back again: after 1, 2, 4 ... 30 seconds, and not all visitors in the same moment.
  #again(old) {
    if (old !== this.line) return;
    this.line = null;
    old.onmessage = old.onclose = old.onerror = null;
    try { old.close(); } catch { /* it is closed */ }
    if (this.over) return;
    if (this.inside) this.#away('lost');
    clearTimeout(this.retry);
    this.retry = setTimeout(() => this.#connect(), Math.min(30000, 1000 * 2 ** this.tries++) * (0.75 + Math.random() / 2));
  }

  #connect() {
    const line = this.line = this.open();
    let back = !!this.pass, call = !!this.wish;
    this.asked = 0;
    line.onclose = () => this.#again(line);
    line.onerror = () => {};                                  // a close follows
    line.onmessage = async e => {
      const m = read(typeof e.data === 'string' ? e.data : String(e.data), 'room');
      if (!m) return;
      if (m.t === 'you') {                                    // the answer to back and to call is another one
        if (back) { back = false; this.tell({ t: 'back', name: this.pass.name, key: this.pass.key }); return; }
        if (call && m.friends && m.name !== this.wish) { call = false; this.tell({ t: 'call', name: this.wish }); return; }
        this.inside = true; this.name = m.name; this.friends = !!m.friends;
        this.keep(this.pass = { name: m.name, key: m.key });
        this.#say('you', m.name);
        setTimeout(() => { if (this.line === line) this.tries = 0; }, 10000);
        this.hello();
      } else if (m.t === 'full') this.#say('away', 'full');
      else if (m.t === 'moved') { this.over = true; this.#away('moved'); }
      else if (m.t === 'run') {
        let text = 'err no';                                  // only what the ledger asks of a desk: a room cannot run anything else here
        this.asked = Date.now();
        if (/^gap_[a-z]+$/.test(m.name)) try { text = await this.run(m.name, m.args || {}); } catch { text = ''; }
        if (this.line === line) this.tell({ t: 'answer', n: m.n, text: String(text) });
      } else if (!this.inside) return;                        // not yet under the right name
      else if (m.t === 'here') this.#say('here', m.who);
      else if (m.t === 'bye') this.#say('bye', m.who);
      else this.#say(m.t, m);
    };
  }
}
