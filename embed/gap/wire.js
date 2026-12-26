/* What desks say to each other: every message there is, how one is read, and how a room's address is written (docs/rooms-gap.md).
 *
 * One message is one JSON object with its name in `t`. The same messages go over a WebSocket (a server, a terminal on another
 * machine) and over a MessagePort (a desk in a frame of a page). Whoever receives one calls read(): what is not in MESSAGES, or
 * has a field that is missing or of another kind, is no message. Nothing else in the Gap checks the shape of one.
 */

const WORD = /^[\w.-]{1,24}$/;
const plain = v => typeof v === 'string' && !(v in {});                      // not constructor, __proto__ and so on
const KINDS = {
  word: v => plain(v) && WORD.test(v),                                       // a name: of a desk, a visitor, an event
  id: v => plain(v) && /^[\w.-]{1,32}$/.test(v),
  text: v => typeof v === 'string',
  part: v => typeof v === 'number' && v >= 0 && v <= 1,                      // of a width or a height
  number: v => typeof v === 'number' && Number.isFinite(v),
  flag: v => v === true || v === false || v === 1 || v === 0,
  list: v => Array.isArray(v),
  object: v => !!v && typeof v === 'object' && !Array.isArray(v)
};

// name: who sends it, its fields ('?' for one that may be left out), what it means.
export const MESSAGES = {
  hello:  { from: 'visitor', fields: { desk: 'flag' }, says: 'this visitor has a desk that can be asked things' },
  back:   { from: 'visitor', fields: { name: 'word', key: 'text' }, says: 'I was here under that name; answered with another you' },
  call:   { from: 'visitor', fields: { name: 'word' }, says: 'call me that, if nobody has it (a friends\' room only); answered with another you' },
  answer: { from: 'visitor', fields: { n: 'number', text: 'text' }, says: 'the answer to question n' },
  cursor: { from: 'both', fields: { x: 'part', y: 'part', on: 'word?', who: 'word?' }, says: 'a hand: over the desk `on`, or over the page. The room adds who' },
  claim:  { from: 'visitor', fields: { id: 'id' }, says: 'take a thing from the shelf to my desk' },
  you:    { from: 'room', fields: { name: 'word', key: 'text', friends: 'flag?' }, says: 'your name here, and the secret that gives it back later' },
  run:    { from: 'room', fields: { n: 'number', name: 'word', args: 'object?' }, says: 'question n: a gap_ command, and the desk refuses any other' },
  view:   { from: 'room', fields: { now: 'number', order: 'list', desks: 'object', things: 'list', receipts: 'list', values: 'object?' }, says: 'where everything is' },
  here:   { from: 'room', fields: { who: 'list' }, says: 'who is here' },
  bye:    { from: 'room', fields: { who: 'word' }, says: 'one of them has gone' },
  event:  { from: 'both', fields: { what: 'word', at: 'number', of: 'word?', to: 'word?', value: 'text?', n: 'number?' }, says: 'something that happened outside: a clock, a tape, a chain (docs/sources.md)' },
  full:   { from: 'room', fields: {}, says: 'there is no place left' },
  moved:  { from: 'room', fields: {}, says: 'the same visitor came in again elsewhere; this line is closed' }
};
export const MOST_CHARS = 32768;                                             // a message longer than this is not read

// The message in a text, with only the fields it is known to have; null when it is none. from: 'visitor' or 'room'.
export function read(text, from) {
  if (typeof text !== 'string' || text.length > MOST_CHARS && from === 'visitor') return null;
  let m;
  try { m = JSON.parse(text); } catch { return null; }
  const kind = m && typeof m === 'object' && plain(m.t) ? MESSAGES[m.t] : null;
  if (!kind || kind.from !== 'both' && kind.from !== from) return null;
  const out = { t: m.t };
  for (const f in kind.fields) {
    const want = kind.fields[f], may = want.endsWith('?');
    if (m[f] === undefined || m[f] === null) { if (may) continue; return null; }
    if (!KINDS[may ? want.slice(0, -1) : want](m[f])) return null;
    out[f] = m[f];
  }
  return out;
}

// ---- addresses: ws://HOST/parties/gap/NAME is a room, and the page link that opens it carries that in ?room= ----
const LOCAL = /^(localhost|127\.0\.0\.1|\[::1\])(:|$)/;
const random = n => [...globalThis.crypto.getRandomValues(new Uint8Array(n))].map(b => (b % 32).toString(32)).join('');

// A friends' room: its name cannot be guessed, so whoever has the link was given it. Only there may a desk send words, drawings
// and apps, and a visitor choose a name. The name says it, so nothing else has to be kept or checked.
export const newRoom = () => 'friends-' + random(20);
export const isFriends = name => /^friends-[0-9a-v]{20}$/.test(name);

// The address in whatever somebody was given: a page link, an address, or NAME@HOST. '' when there is none in it.
export function address(text) {
  const s = String(text || '').trim();
  const short = /^([\w.-]{1,40})@([\w.-]+(:\d+)?)$/.exec(s);
  if (short) return `${LOCAL.test(short[2]) ? 'ws' : 'wss'}://${short[2]}/parties/gap/${short[1]}`;
  let u;
  try { u = new URL(s); } catch { return ''; }
  if (/^https?:$/.test(u.protocol)) return u.searchParams.get('room') ? address(u.searchParams.get('room')) : '';
  return /^wss?:$/.test(u.protocol) ? u.href : '';
}
export const nameOf = room => decodeURIComponent(String(room).split(/[?#]/)[0].split('/').pop());
export function link(page, room) { const u = new URL(page); u.searchParams.set('room', room); return u.href; }

// ---- a line: send(text), close(), onmessage({data}), onclose(). A WebSocket is one already; this makes one of a MessagePort ----
export function overPort(port) {
  const line = { readyState: 1, onmessage: null, onclose: null,
    send: text => port.postMessage(text),
    close: () => { if (line.readyState === 3) return; line.readyState = 3; port.postMessage(null); port.close(); } };
  port.onmessage = e => {
    if (e.data === null) { line.readyState = 3; port.close(); if (line.onclose) line.onclose(); } else if (line.onmessage) line.onmessage(e);
  };
  return line;
}

// A page that is itself the room, for the desks in its frames (<iframe src="gap.html?room=parent">). Returns a function that stops it.
export function host(room, { from = location.origin, on = window } = {}) {
  let n = 0;
  const hear = e => {
    if (e.data !== 'wibwob-gap' || !e.ports[0] || e.origin !== from) return;
    const line = overPort(e.ports[0]), id = 'frame-' + ++n;
    line.onmessage = m => room.message(id, m.data);
    line.onclose = () => room.close(id);
    if (!room.connect(id, line.send, line.close)) line.close();
  };
  on.addEventListener('message', hear);
  const beat = setInterval(() => room.step(), 300);
  return () => { clearInterval(beat); on.removeEventListener('message', hear); };
}
export function toParent(to = location.origin) {
  const c = new MessageChannel();
  window.parent.postMessage('wibwob-gap', to, [c.port2]);
  return overPort(c.port1);
}
