#!/usr/bin/env node
/* Takes the desk in this terminal to a room, where desks in browsers and in other terminals are (docs/rooms-gap.md).
 *
 * usage: node tools/gap/join.mjs LINK [--desk SOCKET] [--name NAME] [--board]
 *        node tools/gap/join.mjs new HOST [--page URL]        prints the link of a new room for friends, and goes in
 *
 * LINK is what a friend sent: the link of a page, ws://HOST/parties/gap/ROOM, or ROOM@HOST. SOCKET is the desk's
 * (default WWDOS_SOCKET, else /tmp/wibwob_1.sock). Things go over the edge to the others; hands show whose mouse is over this desk.
 * It comes back under the same name for a minute after a break. Ctrl+C leaves; what others had here goes to the lost property shelf.
 */
import { Visitor } from '../../embed/gap/visitor.js';
import { Hands } from '../../embed/gap/hands.js';
import { address, link, newRoom } from '../../embed/gap/wire.js';
import { says } from '../../embed/gap/ledger.js';
import { port } from './desk_port.mjs';

const args = process.argv.slice(2), words = [], opts = { desk: process.env.WWDOS_SOCKET || '/tmp/wibwob_1.sock', name: '', page: '' };
for (let i = 0; i < args.length; i++) if (args[i].startsWith('--')) opts[args[i].slice(2)] = args[++i]; else words.push(args[i]);
const room = words[0] === 'new' ? address(`${newRoom()}@${words[1] || '127.0.0.1:1999'}`) : address(words[0]);
if (!room) { console.error('usage: node tools/gap/join.mjs LINK | new HOST   [--desk SOCKET] [--name NAME] [--page URL]'); process.exit(2); }
if (words[0] === 'new') console.log(`a friend comes in with: ${opts.page ? link(opts.page, room) : room}`);

const run = port(opts.desk), WHY = { lost: 'the room is out of reach; trying again', full: 'the room is full; trying again', moved: 'this desk went in from somewhere else' };
let told = -1, others = '', me = '';
const hands = new Hands({ moved: m => visitor.tell({ t: 'cursor', ...m }) });
const visitor = new Visitor({
  open: () => new WebSocket(room), run, name: opts.name,
  on: {
    you(name) { if (name === me) return; hands.remove(me); hands.add(me = name, run); console.log(`you are ${name}`); },
    here(names) { const s = names.filter(n => n !== me).join(', '); if (s !== others) console.log(s ? `here: ${others = s}` : `nobody else is here${others = ''}`); },
    view(v) {
      const last = v.receipts.length ? v.receipts.at(-1).n : 0;
      if (told >= 0) for (const r of v.receipts) if (r.n > told) console.log(says(r));
      told = Math.max(told, last);
    },
    cursor: m => hands.put(m), bye: who => hands.put({ who }),
    event: m => console.log([m.what, m.of, m.to, m.value].filter(Boolean).join(' ')),
    away(why) { console.log(WHY[why]); if (why === 'moved') leave(1); }
  }
});
const beat = setInterval(() => hands.step(), 100);
async function leave(code) { clearInterval(beat); visitor.stop(); try { await run('gap_leave'); await run('gap_hands', { hands: '' }); } catch { /* it has gone */ } process.exit(code); }
for (const sig of ['SIGINT', 'SIGTERM']) process.on(sig, () => leave(0));
