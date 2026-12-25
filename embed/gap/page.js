/* The example page of the Gap (embed/gap.html): several live desks, and the dark between them where things are on their way. */
import { Gap, says } from './gap.js';
import { LIVES } from './lives.js';
import { Board } from './board.js';

const $ = s => document.querySelector(s), q = new URLSearchParams(location.search);
const calm = matchMedia('(prefers-reduced-motion: reduce)');
const CAT = '/ᐠ｡ﻌ｡ᐟ\\';
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };

// ---- which desks, and what each shows: ?desks=N of the four below, or ?desks=FILE.json with a list in the same form ----
const note = (path, title, x, y, w, h, text) => ({ files: { [path]: text }, commands: [['open_text', { path, x, y, w, h }]] });
const HOUSE = [
  { name: 'wib', label: "Wib's desk", boot: note('/desk/THINGS TO SEND.TXT', '', 26, 8, 32, 9, 'a seed\nrain\nhalf a drawing\nmore rain\n') },
  { name: 'wob', label: "Wob's desk", boot: note('/desk/RECEIPTS.TXT', '', 6, 11, 34, 8, 'one of each.\nnone lost.\nnone twice.\n') },
  { name: 'niff', label: "Niff's garden", boot: { files: {}, commands: [['open_garden', { x: 14, y: 6, w: 38, h: 13 }]] } },
  { name: 'gary', label: "Gary's desk", boot: note('/desk/TUESDAY.TXT', '', 16, 9, 30, 7, 'it is coming.\n') }
];
async function which() {
  const d = q.get('desks') || '3';
  if (/\.json$/.test(d)) listAt = new URL(d, document.baseURI).href;
  const list = /\.json$/.test(d) ? await (await fetch(listAt)).json() : HOUSE.slice(0, Math.max(1, Math.min(HOUSE.length, +d || 3)));
  const names = new Set();
  return list.filter(o => o.beside || /^[\w.-]{1,24}$/.test(o.name) && !names.has(o.name) && names.add(o.name));
}

// What a desk shows, as a list of files: a picture (png, jpg) drawn in cells, or a text or a frame film (.txt, frames between
// lines of ----). {file, title, x, y, w, h}; one with no place gets the next one down and right.
async function boot(o) {
  const files = { ...(o.boot || {}).files }, commands = [];
  let n = 0;
  for (const it of o.show || []) {
    const at = 'x' in it ? {} : { x: 3 + 5 * n, y: 1 + 3 * n, w: 44, h: 16 }, path = '/desk/' + (n++) + '-' + it.file.split('/').pop();
    const r = await fetch(new URL(it.file, listAt)), args = { ...at, ...it, path, title: it.title || it.file.split('/').pop() };
    delete args.file;
    if (!r.ok) { console.warn(`gap: no ${it.file}`); continue; }
    if (/\.(png|jpe?g)$/i.test(it.file)) {
      let bin = '';
      for (const b of new Uint8Array(await r.arrayBuffer())) bin += String.fromCharCode(b);
      files[path] = 'base64:' + btoa(bin); commands.push(['open_ascii_image', args]);
    } else { files[path] = (await r.text()).replace(/\u00a0/g, ' '); commands.push(['open_primer', args]); }
  }
  return { empty: true, files, commands: [['set_theme_variant', { variant: 'ega' }], ...((o.boot || {}).commands || []), ...commands] };
}

// Beside the desks, and not in the row: a built film page, a video file (with a poster) or a picture as it is.
function beside(o) {
  const box = el('section', 'desk'), kind = /\.(mp4|webm)$/i.test(o.beside) ? 'video' : /\.(png|jpe?g|gif|webp)$/i.test(o.beside) ? 'img' : '';
  const at = new URL(o.beside, listAt).href;
  box.append(el('h2', '', o.label || o.beside.split('/').pop()));
  if (!kind) box.append(WibwobEmbed.create({ label: o.label || 'a film', cols: o.cols || 80, rows: o.rows || 32, cell: 8, src: at }));
  else { const m = el(kind, 'plain'); m.src = at; if (kind === 'video') { if (o.poster) m.poster = new URL(o.poster, listAt).href; m.preload = 'metadata'; m.controls = true; m.playsInline = true; } else m.alt = o.label || ''; box.append(m); }
  $('#desks').append(box);
}

const nodes = new Map();             // name -> {box, desk, foot}
let desks = [], listAt = document.baseURI, view = null, me = '', gap = null, socket = null, claim = () => {};

function button(text, act, title) { const b = el('button', '', text); b.type = 'button'; b.title = title || ''; b.onclick = act; return b; }

function place(o, live) {
  const box = el('section', 'desk'), head = el('h2', '', o.label || o.name);
  box.append(head);
  const n = { box, desk: null, state: el('p', 'state', '') };
  if (live) {
    n.desk = WibwobEmbed.create({ id: 'desk-' + o.name, label: o.label || o.name, cols: o.cols || 72, rows: o.rows || 26, cell: 8, autoplay: true, muted: true, src: q.get('page') || document.body.dataset.desktop,
      boot: o.ready });
    if (calm.matches) n.desk.play();
    box.append(n.desk);
    const to = el('select'), bar = el('div', 'bar');
    to.setAttribute('aria-label', 'send it to');
    n.to = to; n.sends = [];
    const send = kind => async () => {
      const run = (c, a) => n.desk.command(c, a);
      try {
        const made = JSON.parse(await run('thing_make', { kind, by: 'you', x: 30, y: 2 }));
        for (let i = 0; i < 40 && to.value; i++) {                    // it lies here first, so it is seen to go
          await new Promise(r => setTimeout(r, 300));
          const t = JSON.parse(await run('things')).things.find(x => x.id === made.id);
          if (!t) return;
          if (t.mode === 'lying' && (await run('thing_send', { id: t.id, to: to.value })).startsWith('{')) return;
        }
      } catch { /* the desk is not running */ }
    };
    bar.append(button('seed', send('seed')), button('rain', send('rain')), button('beat', send('beat'))); n.sends.push(...bar.children);
    for (const b of n.sends) { b.disabled = true; b.title = 'no other desk is here yet'; }
    bar.append(el('span', '', 'to'), to,
      button('door', () => n.desk.command('gap_door', { toggle: 1 }).catch(() => {}), 'open or shut this desk to things from outside'));
    box.append(bar);
  }
  box.append(n.state);
  $('#desks').append(box);
  nodes.set(o.name, n);
  return n;
}

// ---- the dark between ----
const flying = new Map();
function edgeOf(name, edge, at) {
  const n = nodes.get(name), home = $('#gap').getBoundingClientRect();
  if (!n) return null;
  const b = (n.desk || n.box).getBoundingClientRect();
  return [(edge === 'left' ? b.left : b.right) - home.left, b.top - home.top + b.height * at / 1000];
}
function middle(name) { const n = nodes.get(name), b = (n.desk || n.box).getBoundingClientRect(); return b.left + b.width / 2; }

function fly() {
  if (!view) return;
  const now = Date.now() + (view.skew || 0), cross = 7000, waiting = [];
  for (const t of view.things) {
    if (t.where !== 'gap') { if (flying.has(t.id)) { flying.get(t.id).remove(); flying.delete(t.id); } continue; }
    let e = flying.get(t.id);
    const text = t.id === 'scramble' ? CAT : t.kind === 'seed' ? 'o' : t.kind === 'rain' ? "' ' '" : t.kind === 'beat' ? '(d)' : t.text || t.name;
    if (!e) { e = el('pre', 'thing', text); $('#gap').append(e); flying.set(t.id, e); }
    const u = calm.matches ? 0.5 : Math.max(0, Math.min(1, (now - t.since) / cross));
    const right = nodes.has(t.from) && nodes.has(t.to) ? middle(t.to) >= middle(t.from) : t.edge !== 'left';
    const a = edgeOf(t.from, right ? 'right' : 'left', t.at), b = edgeOf(t.to, right ? 'left' : 'right', t.at);
    const late = !t.to || now - t.since > cross + 1500 || !a || !b;
    e.classList.toggle('waits', late);
    if (late) { waiting.push(t); if (e.parentNode !== $('#bench')) $('#bench').append(e); e.style.transform = ''; continue; }
    if (e.parentNode !== $('#gap')) $('#gap').append(e);
    // One cell at a time, on the page's own grid of 8 x 16.
    const x = Math.round((a[0] + (b[0] - a[0]) * u) / 8) * 8, y = Math.round((a[1] + (b[1] - a[1]) * u) / 16) * 16;
    e.style.transform = `translate(${x}px, ${y}px)`;
  }
  for (const [id, e] of flying) if (!view.things.some(t => t.id === id)) { e.remove(); flying.delete(id); }
  $('#bench').classList.toggle('empty', !waiting.length);
}

let told = 0;
function show(v) {
  view = v;
  const shelf = $('#shelf'), left = v.things.filter(t => t.where === 'shelf');
  shelf.replaceChildren(...left.map(t => button(t.name, () => claim(t.id), 'take it to a desk')));
  shelf.classList.toggle('empty', !left.length);
  for (const [name, n] of nodes) {
    const d = v.desks[name], here = v.things.filter(t => t.where === name);
    n.state.textContent = d && d.here ? `door ${d.open ? 'open' : 'shut'}, ${here.length} ${here.length === 1 ? 'thing' : 'things'}${here.some(t => t.id === 'scramble') ? ', and the cat is here' : ''}` : 'not here yet';
    if (n.to) {
      const others = v.order.filter(o => o !== name && v.desks[o]), was = n.to.value;
      if (others.join() !== n.names) { n.names = others.join(); n.to.replaceChildren(...others.map(o => new Option(o))); if (others.includes(was)) n.to.value = was; for (const b of n.sends) { b.disabled = !others.length; b.title = others.length ? '' : 'no other desk is here yet'; } }
    }
  }
  for (const r of v.receipts) if (r.n > told) {
    told = r.n;
    const p = el('li', '', says(r));
    $('#log').prepend(p);
    while ($('#log').children.length > 5) $('#log').lastChild.remove();
  }
}
window.gapText = () => view ? [`desks: ${view.order.join(', ')}`, ...view.things.map(t => `${t.name} (${t.by || 'nobody'}): ${t.where === 'gap' ? `in the gap, ${t.from} to ${t.to}` : t.where === 'shelf' ? 'on the lost property shelf' : 'on ' + t.where}`), ...view.receipts.map(says)].join('\n') : '';

// ---- a page of its own: every desk is here, and so is the ledger ----
function alone() {
  const KEY = 'wibwob-gap:' + desks.map(d => d.name).join();
  let saved;
  try { saved = JSON.parse(localStorage.getItem(KEY)) || undefined; } catch { /* a first visit, or no storage */ }
  if (q.has('fresh')) saved = undefined;
  if (saved) told = Math.max(0, ...saved.receipts.map(r => r.n));
  const flat = s => ({ order: s.order, desks: s.desks, receipts: s.receipts, things: Object.values(s.things) });
  gap = window.gap = new Gap({ saved, save: s => { try { localStorage.setItem(KEY, JSON.stringify(s)); } catch { /* it lives as long as the page */ } }, changed: s => show(flat(s)) });
  for (const o of desks) { const d = nodes.get(o.name).desk; gap.add(o.name, async (c, a) => {
    const was = gap.ledger.state.desks[o.name];
    if (c === 'gap_join' && was && !was.open) await d.command('gap_door', { open: 0 });     // it was shut when it fell asleep
    return d.command(c, a);
  }, { wake: () => d.play() }); }
  claim = id => { const to = gap.ledger.state.order.find(o => gap.ledger.open(o)); if (to) gap.ledger.claim(id, to, Date.now()); };
  setInterval(() => gap.step(), 300);
  if (q.has('board') && q.get('board') !== '0') {                     // the desks' message boards are one (docs/board.md)
    const board = window.board = new Board();
    for (const o of desks) { const d = nodes.get(o.name).desk; board.add(o.name, (c, a) => d.command(c, a)); }
    setInterval(() => board.step(), 1000);
  }
  if (q.get('lives') !== '0') for (const o of desks) {
    if (!LIVES[o.life || o.name]) continue;
    const life = LIVES[o.life || o.name](), d = nodes.get(o.name).desk;
    let busy = false;
    setInterval(async () => {
      if (busy || !gap.ports.get(o.name).up || d.entered) return;     // while you use a desk, it is yours
      busy = true;
      try { await life((c, a) => d.command(c, a), JSON.parse(await d.command('things')).things, gap.ledger.state.order.filter(n => n !== o.name && gap.ledger.open(n)), gap.ledger.state.receipts); } catch { /* next time */ }
      busy = false;
    }, 2500);
  }
}

// ---- in a room: your desk is here, the others are in other people's browsers (docs/rooms-gap.md) ----
function together(url) {
  const mine = desks[0], KEY = 'wibwob-room:' + url, cursors = new Map();
  let pass = null, seat = mine.name, joined = '', inside = false, tries = 0, asked = 0, over = false, retry = 0;
  try { pass = JSON.parse(sessionStorage.getItem(KEY)); } catch { /* a first visit, or no storage */ }
  mine.label = 'your desk';
  const n = place(mine, true), who = el('p', 'here', '');
  who.setAttribute('role', 'status');
  who.style.padding = '0 32px';
  $('#gap').prepend(who);
  const tell = m => { if (socket && socket.readyState === 1) socket.send(JSON.stringify(m)); };
  claim = id => tell({ t: 'claim', id });

  // The room asks this desk things from here on. Under another name than before it starts afresh: what it had is written down again.
  let greeting = false;
  async function hello() {
    if (!inside || greeting || n.desk.state !== 'playing') return;
    greeting = true;
    try { if (joined && joined !== me) await n.desk.command('gap_leave'); joined = me; tell({ t: 'hello', desk: 1 }); } catch { setTimeout(hello, 2000); }
    greeting = false;
  }
  n.desk.addEventListener('ready', hello);

  // Who is here, as text. A screen reader hears of people who come and go, at most once in ten seconds, and never of a move.
  let names = [], spoken = '', saying = 0;
  function here() {
    if (saying) return;
    const others = names.filter(o => o !== me), text = others.length ? `${others.length} other${others.length === 1 ? '' : 's'} here: ${others.slice(0, 12).join(', ')}${others.length > 12 ? ' and more' : ''}` : 'nobody else is here';
    if (text === spoken) return;
    who.textContent = spoken = text;
    saying = setTimeout(() => { saying = 0; if (inside) here(); }, 10000);
  }
  function news(text) { clearTimeout(saying); saying = 0; who.textContent = spoken = text; }

  function away(text) {
    inside = false;
    for (const c of cursors.values()) c.remove();
    cursors.clear();
    news(text);
  }
  // Away and back again: after 1, 2, 4 ... 30 seconds, and not all visitors in the same moment.
  function again(old) {
    if (old !== socket) return;
    socket = null;
    old.onmessage = old.onclose = null;
    old.close();
    if (over) return;
    const ms = Math.min(30000, 1000 * 2 ** tries++) * (0.75 + Math.random() / 2);
    if (inside) away('the room is out of reach; your desk goes on, and comes back by itself');
    clearTimeout(retry);
    retry = setTimeout(open, ms);
  }

  function open() {
    const s = socket = new WebSocket(url);
    let known = !pass;
    asked = 0;
    s.onclose = () => again(s);
    s.onmessage = async e => {
      const m = JSON.parse(e.data);
      if (m.t === 'you') {
        if (!known) { known = true; tell({ t: 'back', ...pass }); return; }   // the answer is another 'you'
        inside = true; me = m.name; pass = { name: m.name, key: m.key };
        try { sessionStorage.setItem(KEY, JSON.stringify(pass)); } catch { /* it comes back as somebody new after a reload */ }
        nodes.delete(seat); nodes.set(seat = me, n);
        n.box.querySelector('h2').textContent = `your desk (${me})`;
        setTimeout(() => { if (socket === s) tries = 0; }, 10000);
        hello();
      } else if (m.t === 'full') news('the room is full; trying again in a while');
      else if (m.t === 'moved') { over = true; away('you are in this room in another tab; reload to have it here'); }
      else if (m.t === 'run') {
        // Only what the ledger asks of a desk: a server cannot run anything else here.
        let text = 'err no';
        asked = Date.now();
        if (/^gap_[a-z]+$/.test(m.name)) try { text = await n.desk.command(m.name, m.args); } catch { text = ''; }
        if (socket === s) tell({ t: 'answer', n: m.n, text });
      } else if (!inside) return;                                     // not yet under the right name
      else if (m.t === 'here') { names = m.who; here(); }
      else if (m.t === 'view') {
        m.skew = m.now - Date.now();
        for (const o of m.order) if (!nodes.has(o)) place({ name: o, label: `${o}'s desk` }, false);
        for (const [o, x] of nodes) if (o !== me && !m.order.includes(o)) { x.box.remove(); nodes.delete(o); }
        show(m);
      } else if (m.t === 'cursor') cursor(m);
      else if (m.t === 'bye' && cursors.has(m.who)) { cursors.get(m.who).remove(); cursors.delete(m.who); }
    };
  }
  // A desk in a room is asked something twice a second. One that never was says again that it is here (it was paused, or twelve
  // others were first); one that is asked no more is on a line that died without a word.
  setInterval(() => { if (!inside || n.desk.state !== 'playing') return; if (!asked) hello(); else if (Date.now() - asked > 20000) again(socket); }, 5000);

  // The hands of the others, on the page's cells of 8 x 16. With reduced motion one is shown where it came to rest, not on its way.
  function cursor(m) {
    let c = cursors.get(m.who);
    if (!c) { c = el('pre', 'cursor', '▲ ' + m.who); c.setAttribute('aria-hidden', 'true'); c.style.background = '#000'; c.hidden = true; $('#gap').append(c); cursors.set(m.who, c); }
    const put = () => {
      const b = $('#gap').getBoundingClientRect(), most = Math.floor((b.width - c.textContent.length * 8) / 8);
      c.hidden = false;
      c.style.transform = `translate(${Math.max(0, Math.min(most, Math.round(m.x * b.width / 8))) * 8}px, ${Math.min(Math.floor(b.height / 16) - 1, Math.round(m.y * b.height / 16)) * 16}px)`;
    };
    clearTimeout(c.rest);
    if (calm.matches) c.rest = setTimeout(put, 1000); else put();
    clearTimeout(c.late);
    c.late = setTimeout(() => { clearTimeout(c.rest); c.remove(); cursors.delete(m.who); }, 15000);
  }
  let at = [0, 0], due = 0;                                          // a browser tells of a mouse at 0,0 that nobody has touched
  addEventListener('pointermove', e => {
    if (e.pointerType === 'touch') return;                            // a finger is not there when it is not touching
    if (at[0] === e.clientX && at[1] === e.clientY) return;     // the page moved under a hand that lies still
    at = [e.clientX, e.clientY];
    due = due || setTimeout(() => {                                   // the last place is always sent
      due = 0;
      const b = $('#gap').getBoundingClientRect(), part = (v, low, size) => Math.max(0, Math.min(1, (v - low) / size));
      tell({ t: 'cursor', x: part(at[0], b.left, b.width), y: part(at[1], b.top, b.height) });
    }, 100);
  });
  open();
}

desks = await which();
const all = desks, extra = desks.filter(o => o.beside);
desks = desks.filter(o => !o.beside);
for (const o of desks) o.ready = await boot(o);
WibwobEmbed.maxLive = +(q.get('live') || desks.length + extra.length);     // a film beside them takes no desk's place
if (q.get('room')) { together(q.get('room')); extra.forEach(beside); }
else { for (const o of all) if (o.beside) beside(o); else place(o, true); alone(); }     // in the order of the list
setInterval(fly, 125);
document.body.dataset.ready = '1';
