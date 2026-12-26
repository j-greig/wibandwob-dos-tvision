/* Desks on a map (embed/gap-map.html): what one sends another goes along the line between them, one cell at a time.
 *
 * The ledger and the desks know nothing of lines. Two answers passed through here make them follow the map:
 *   gap_row    a desk is told only of the desks its lines reach, the ones that leave by its left side first. So it can send to
 *              no other, and what it sends rolls off the side where the line begins.
 *   gap_take   what arrives comes in by the side and at the height where its line ends.
 * Few desks run at once (WibwobEmbed.maxLive). One that sleeps still has its door as it was left and its things as the ledger
 * has them; it is woken when something sets out for it, and what comes sooner waits at the end of the line.
 */
import { Gap, says } from './gap.js';
import { LIVES } from './lives.js';

const $ = s => document.querySelector(s), q = new URLSearchParams(location.search);
const calm = matchMedia('(prefers-reduced-motion: reduce)');
const GW = 8, GH = 16;                 // the map's grid, in pixels at zoom 1: a node's place and a line's course are whole cells
const CROSS = 9000;                    // ms along a line, however long. A desk wakes in 2 to 4 s, so it is up in time
const STAY = 10000, MOST_STAY = 40000; // how long a desk that was woken for something keeps its turn
const MIN_CELL = 2;                    // glass pixels: under this a desk is a picture
const KEEPS = 6;                       // things a desk keeps; the oldest goes on, line by line, to the garden and is dug in there
const CAT = '/ᐠ｡ﻌ｡ᐟ\\';
const wait = ms => new Promise(r => setTimeout(r, ms));
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };

const at = new URL(q.get('map') || document.body.dataset.map, document.baseURI).href;
const get = async (file, how = 'text') => { const r = await fetch(new URL(file, at)); if (!r.ok) throw new Error(`no ${file}`); return r[how](); };
const plan = await get(at, 'json');
const posters = await get('map-posters.json', 'json').catch(() => ({}));

// ---- the nodes: {name, label, x, y, cols, rows} and boot (a desk), stage (a film) or text (a note) ----
const nodes = new Map(), world = $('#world'), map = $('#map');
for (const o of plan.nodes) {
  if (!/^[\w.-]{1,24}$/.test(o.name) || o.name === 'scramble' || nodes.has(o.name)) continue;
  const n = { ...o, w: o.cols || 60, h: o.rows || 22, box: el('section', 'node'), foot: el('p', 'state'), desk: null, port: { left: [], right: [] }, isDesk: !o.stage && !o.text, dozing: false };
  n.box.style.cssText = `left:${n.x * GW}px;top:${n.y * GH}px;width:${n.w * GW}px;height:${n.h * GH}px`;
  n.box.append(el('h2', '', o.label || o.name));
  if (o.text) n.box.append(el('pre', 'text', o.text));
  else {
    const files = { ...(o.boot || {}).files };
    for (const path in o.load || {}) {                      // a picture goes in as it is, a text as text
      if (!/\.(png|jpe?g)$/i.test(path)) { files[path] = await get(o.load[path]); continue; }
      files[path] = 'base64:' + btoa([...new Uint8Array(await get(o.load[path], 'arrayBuffer'))].map(b => String.fromCharCode(b)).join(''));
    }
    n.desk = WibwobEmbed.create({
      id: 'node-' + n.name, label: o.label || o.name, cols: n.w, rows: n.h, cell: GW, muted: true, 'min-cell': MIN_CELL, autoplay: n.isDesk,
      poster: o.poster ? await get(o.poster) : posters[n.name] || o.label || o.name,
      ...(n.isDesk ? { src: q.get('page') || document.body.dataset.desktop, boot: { empty: true, files, commands: [['set_theme_variant', { variant: 'ega' }], ...((o.boot || {}).commands || [])] } }
        : { stage: new URL(o.stage, at).href, loop: true })
    });
    n.box.append(n.desk);
  }
  n.box.append(n.foot);
  world.append(n.box);
  nodes.set(n.name, n);
}
const desks = [...nodes.values()].filter(n => n.isDesk), names = desks.map(n => n.name);

// ---- the lines: [one, other, side]. side is for two nodes above each other: which way the line goes round ----
const lines = [];
for (const [an, bn, side] of plan.lines) {
  const a = nodes.get(an), b = nodes.get(bn);
  if (!a || !b || a === b) continue;
  const l = { a, b, sa: side || 'right', sb: side || 'right', carries: a.isDesk && b.isDesk };
  if (a.x + a.w <= b.x) [l.sa, l.sb] = ['right', 'left'];
  else if (b.x + b.w <= a.x) [l.sa, l.sb] = ['left', 'right'];
  a.port[l.sa].push(l); b.port[l.sb].push(l);
  lines.push(l);
}
const far = (l, n) => l.a === n ? l.b : l.a;
const lineOf = (x, y) => lines.find(l => l.carries && (l.a.name === x && l.b.name === y || l.a.name === y && l.b.name === x));
const sideAt = (l, name) => l.a.name === name ? l.sa : l.sb;
const reach = n => lines.filter(l => l.carries && (l.a === n || l.b === n)).map(l => far(l, n).name);
// Where a line meets a node, in rows from its top: the lines of one side share it out, the higher neighbour first.
const portRow = (l, n) => { const p = n.port[sideAt(l, n.name)]; return Math.round(n.h * (p.indexOf(l) + 1) / (p.length + 1)); };
for (const n of nodes.values()) for (const s of ['left', 'right']) n.port[s].sort((l, m) => far(l, n).y - far(m, n).y);
for (const l of lines) {
  const start = (n, s) => [s === 'left' ? n.x - 1 : n.x + n.w, n.y + portRow(l, n)];
  const [ax, ay] = start(l.a, l.sa), [bx, by] = start(l.b, l.sb);
  const turn = l.sa !== l.sb ? Math.round((ax + bx) / 2) : l.sa === 'left' ? Math.min(ax, bx) - 6 : Math.max(ax, bx) + 6;
  const cells = l.cells = [[ax, ay]];
  const go = (x, y) => { let [cx, cy] = cells.at(-1); while (cx !== x || cy !== y) { cx += Math.sign(x - cx); cy += Math.sign(y - cy); cells.push([cx, cy]); } };
  go(turn, ay); go(turn, by); go(bx, by);
  const p = document.createElementNS('http://www.w3.org/2000/svg', 'path'), c = (x, y) => `${(x + .5) * GW} ${(y + .5) * GH}`;
  p.setAttribute('d', `M${c(ax, ay)}L${c(turn, ay)}L${c(turn, by)}L${c(bx, by)}`);
  if (!l.carries) p.setAttribute('class', 'shut');
  world.firstChild.append(p);
}
// The way from one desk to another, as desks: over the fewest lines. Two desks with a line between them: just the two.
function way(from, to) {
  const came = new Map([[from, '']]), next = [from];
  for (const n of next) { if (n === to) break; if (nodes.has(n)) for (const m of reach(nodes.get(n))) if (!came.has(m)) { came.set(m, n); next.push(m); } }
  if (!came.has(to)) return [];
  const out = [];
  for (let n = to; n; n = came.get(n)) out.unshift(n);
  return out;
}
function course(from, to) {
  const w = way(from, to);
  return w.slice(1).flatMap((n, i) => { const l = lineOf(w[i], n); return l.a.name === w[i] ? l.cells : [...l.cells].reverse(); });
}

// ---- the ledger, and what the map changes in what passes between it and a desk ----
const KEY = 'wibwob-gap-map:' + names.join();
let saved;
if (!q.has('fresh')) try { saved = JSON.parse(localStorage.getItem(KEY)) || undefined; } catch { /* a first visit, or no storage */ }
const gap = window.gap = new Gap({
  saved, times: { cross: CROSS, away: Infinity, lost: Infinity },      // a desk that sleeps has not gone away
  save: s => { try { localStorage.setItem(KEY, JSON.stringify(s)); } catch { /* it lives as long as the page */ } }
});
const L = gap.ledger, S = L.state, awake = name => !!S.desks[name] && S.desks[name].here;
const inGap = () => Object.values(S.things).filter(t => t.where === 'gap');
for (const name of names) if (!S.desks[name]) { L.join(name, Date.now()); L.leave(name, Date.now()); }   // known before it ever ran
L.open = name => !!S.desks[name] && S.desks[name].open;                // asleep, a door is as it was left
const comesIn = t => L.open(t.to) || t.turned || t.home === t.to;      // its own things always come home
const tick = L.tick.bind(L);
L.tick = now => {
  // Nobody has refused what waits for a desk to wake: its patience starts when the desk is up.
  for (const t of inGap()) if (nodes.has(t.to) && !awake(t.to) && comesIn(t)) t.since = Math.max(t.since, now - CROSS);
  tick(now);
};

function port(n) {
  return async (name, args) => {
    if (name === 'gap_row') {
      const all = new Map(args.desks.split(',').map(d => [d.split(':')[0], d]));
      const by = s => n.port[s].filter(l => l.carries).map(l => far(l, n).name);
      args = { desks: [...by('left'), n.name, ...by('right')].map(d => all.get(d)).filter(Boolean).join() };
    } else if (name === 'gap_take' && !args.lies) {
      const from = (S.things[args.id] || {}).from, w = way(from, n.name), l = w.length > 1 && lineOf(w.at(-2), n.name);
      if (l) args = { ...args, edge: sideAt(l, n.name), at: Math.round(portRow(l, n) * 1000 / n.h) };
    } else if (name === 'gap_join' && !L.open(n.name)) await n.desk.command('gap_door', { open: 0 });   // it was shut when it fell asleep
    return n.desk.command(name, args);
  };
}
for (const n of desks) {
  gap.add(n.name, port(n));
  // A last look before it sleeps, so that what was made or mended a moment ago is written down.
  n.desk.addEventListener('sleep', e => { n.dozing = true; e.detail.waitUntil((async () => { while (gap.busy) await wait(20); await gap.step(); })()); });
  n.desk.addEventListener('ready', () => { n.dozing = false; });
  n.desk.addEventListener('release', () => { if (guest === n.name) until = Math.min(until, Date.now() + 1000); });   // you left it: its turn is over
}
const run = n => (name, args) => n.dozing ? Promise.reject(new Error('it is falling asleep')) : n.desk.command(name, args);

// ---- who runs: the desks that stay up, and one more in turn, for whatever is on its way to it or for you ----
WibwobEmbed.maxLive = +(q.get('live') || 3);
let guest = '', since = 0, until = 0;
function inView(n) {
  const b = n.desk.getBoundingClientRect(), m = map.getBoundingClientRect();
  return b.right > m.left && b.left < m.right && b.bottom > m.top && b.top < m.bottom && b.width / n.w >= MIN_CELL;
}
function invite(name, ms) {
  guest = name; since = Date.now(); until = since + ms;
  // The last one asked for comes first: so the guest, then the ones that stay.
  for (const n of [...desks.filter(n => n.stays && n.name !== name).reverse(), nodes.get(name)]) if (n && n.desk) n.desk.play();
}
function turns() {
  const now = Date.now(), coming = inGap().filter(t => nodes.has(t.to) && comesIn(t)).sort((a, b) => a.since - b.since);
  if (guest && coming.some(t => t.to === guest) && inView(nodes.get(guest)) && now - since < MOST_STAY) until = Math.max(until, now + STAY);
  if (now < until) return;
  const t = coming.find(t => !awake(t.to) && inView(nodes.get(t.to)));
  if (t) invite(t.to, STAY);
}

// ---- who lives there (lives.js), and the way old things go ----
const garden = desks.find(n => n.digs);
async function tidy(n, things) {
  const old = things.filter(t => t.mode === 'lying' && t.kind !== 'rain');
  if (!garden || old.length <= KEEPS) return;
  if (n === garden) await run(n)('thing_drop', { id: old[0].id });
  else { const to = way(n.name, garden.name)[1]; if (to && L.open(to)) await run(n)('thing_send', { id: old[0].id, to }); }
}
if (q.get('lives') ? q.get('lives') !== '0' : !calm.matches) for (const n of desks) {
  const life = LIVES[n.life] && LIVES[n.life]();
  let busy = false;
  setInterval(async () => {
    if (busy || n.dozing || !awake(n.name) || n.desk.entered) return;    // while you use a desk, it is yours
    busy = true;
    try {
      const things = JSON.parse(await run(n)('things')).things;
      if (life) await life(run(n), things, reach(n).filter(L.open), S.receipts);
      await tidy(n, things);
    } catch { /* next time */ }
    busy = false;
  }, 2500);
}

// ---- the picture: things on the lines, and a line of words under each node ----
const flying = new Map();
const looks = t => t.id === 'scramble' ? CAT : t.kind === 'seed' ? 'o' : t.kind === 'rain' ? "' ' '" : t.kind === 'beat' ? '(d)' : t.text || t.name;
const courses = new Map(), courseOf = t => { const k = t.from + '>' + t.to; if (!courses.has(k)) courses.set(k, course(t.from, t.to)); return courses.get(k); };
let k = 1, tx = 0, ty = 0;
function fly() {
  const now = Date.now(), queue = new Map();
  for (const t of inGap().sort((a, b) => a.since - b.since)) {
    let e = flying.get(t.id), cells = courseOf(t);
    if (!e) { e = el('pre', 'thing', looks(t)); world.append(e); flying.set(t.id, e); }
    const u = (now - t.since) / CROSS, n = nodes.get(t.to);
    if (!cells.length && n) { const l = n.port.right[0] || n.port.left[0]; cells = l ? (l.a === n ? [...l.cells].reverse() : l.cells) : [[n.x + n.w, n.y]]; }   // from the shelf, or home again
    e.hidden = !cells.length;
    if (e.hidden) continue;
    let i = calm.matches ? cells.length >> 1 : Math.floor(Math.max(0, u) * cells.length);
    const waits = u >= 1 || t.from === t.to || !t.from;
    if (waits) i = cells.length - 1;
    const [x, y] = cells[Math.max(0, Math.min(cells.length - 1, i))], up = Math.max(1, 12 / 13 / k);
    e.dataset.cell = `${x},${y}`;
    // On its way it sits on the line, and goes in behind the desk's edge. Waiting, it is wholly outside, one behind the other.
    let px = (x + .5) * GW, shift = '-50%';
    if (waits && n) {
      const side = x < n.x ? 'left' : 'right', key = n.name + side + y, before = queue.get(key) || 0;
      queue.set(key, before + (e.offsetWidth + GW) * up);
      px = side === 'left' ? (x + 1) * GW - 4 - before : x * GW + 4 + before;
      shift = side === 'left' ? '-100%' : '0';
    }
    e.style.transform = `translate(${px}px, ${(y + .5) * GH}px) scale(${up}) translate(${shift}, -50%)`;
  }
  for (const [id, e] of flying) if (!S.things[id] || S.things[id].where !== 'gap') { e.remove(); flying.delete(id); }
}

const list = a => { const c = new Map(); a.forEach(t => c.set(t.name, (c.get(t.name) || 0) + 1)); return [...c].map(([s, n]) => n > 1 ? `${n} x ${s}` : s).join(', '); };
let told = Math.max(0, ...S.receipts.map(r => r.n)), chosen = '';
const said = s => { if ($('#said').textContent !== s) $('#said').textContent = s; };
function show() {
  const all = Object.values(S.things), now = Date.now();
  for (const n of desks) {
    const d = S.desks[n.name], here = all.filter(t => t.where === n.name && t.id !== 'scramble'), up = n.desk.state === 'playing' && awake(n.name);
    const waits = all.filter(t => t.where === 'gap' && t.to === n.name && now - t.since >= CROSS);
    const text = [up ? 'awake' : n.desk.state === 'loading' ? 'waking' : 'asleep', d.open ? '' : 'door shut', waits.length ? 'waiting outside: ' + list(waits) : '',
      S.things.scramble.where === n.name ? 'the cat' : '', here.length ? (up ? here.length + ' here' : 'here: ' + list(here)) : ''].filter(Boolean).join(', ');
    if (n.foot.textContent !== text) n.foot.textContent = n.foot.title = text;
    n.foot.classList.toggle('waits', !!waits.length);
    n.box.classList.toggle('awake', up);
  }
  for (const r of S.receipts) if (r.n > told) { told = r.n; said(says(r)); }
  const left = all.filter(t => t.where === 'shelf'), ids = left.map(t => t.id).join();
  if ($('#shelf').dataset.ids !== ids) {
    $('#shelf').dataset.ids = ids; $('#shelf').hidden = !left.length;
    $('#shelf').replaceChildren(el('span', '', 'lost property:'), ...left.map(t => { const b = el('button', '', t.name); b.onclick = () => L.claim(t.id, chosen, Date.now()); return b; }));
  }
}
// The map as text, for an agent or a search.
window.mapText = async () => [
  ...lines.filter(l => l.carries).map(l => `${l.a.name} -- ${l.b.name}`),
  ...Object.values(S.things).map(t => `${t.name} (${t.by || 'nobody'}): ${t.where === 'gap' ? `on the line, ${t.from} to ${t.to}` : t.where === 'shelf' ? 'lost property' : 'on ' + t.where}`),
  ...S.receipts.map(says),
  ...await Promise.all([...nodes.values()].map(async n => `## ${n.label} (${n.foot.textContent || 'no door'})\n${n.text || await n.desk.text()}`))].join('\n');

// ---- the bar: send something from a desk along one of its lines ----
$('#from').append(...desks.map(n => new Option(n.label || n.name, n.name)));
function choose(name) {
  const n = nodes.get(name);
  if (!n || !n.isDesk || chosen === name) return;
  chosen = $('#from').value = name;
  $('#to').replaceChildren(...reach(n).map(o => new Option(nodes.get(o).label || o, o)));
  for (const o of nodes.values()) o.box.classList.toggle('chosen', o === n);
}
$('#from').onchange = e => { choose(e.target.value); show_(chosen); };
async function up(n) {                       // a desk that sleeps is woken first
  if (!awake(n.name)) { show_(n.name); said(`waking ${n.label || n.name}`); invite(n.name, 20000); }
  for (let i = 0; i < 100 && (!awake(n.name) || n.dozing); i++) await wait(200);
}
async function send(kind) {
  const n = nodes.get(chosen), to = $('#to').value;
  try {
    await up(n);
    const made = await run(n)('thing_make', { kind, by: 'you', x: 26, y: 2 });
    if (!made.startsWith('{')) return said(made.replace(/^err /, ''));
    const id = JSON.parse(made).id;
    said(`the ${kind} is on ${n.label || n.name}`);
    for (let i = 0; i < 60; i++) {           // it lies there first, so it is seen to go
      await wait(300);
      const t = JSON.parse(await run(n)('things')).things.find(x => x.id === id);
      if (!t) return;
      if (t.mode === 'lying' && (await run(n)('thing_send', { id, to })).startsWith('{')) return;
    }
  } catch { said(`${n.label || n.name} is asleep`); }
}
document.querySelectorAll('[data-send]').forEach(b => { b.onclick = () => send(b.dataset.send); });
$('#door').onclick = async () => { const n = nodes.get(chosen); try { await up(n); await run(n)('gap_door', { toggle: 1 }); } catch { /* asleep */ } };

// ---- the camera: one finger or the mouse moves it, two fingers or the wheel zoom, and so do the keys ----
const draw = () => {
  world.style.transform = `translate(${Math.round(tx)}px, ${Math.round(ty)}px) scale(${k})`;
  world.style.setProperty('--up', Math.max(1, 12 / 13 / k).toFixed(3));
  world.classList.toggle('far', k < .33);         // no room under a desk but for what waits there
};
function zoom(z, x = map.clientWidth / 2, y = map.clientHeight / 2) {
  z = Math.min(2, Math.max(0.12, z));
  tx = x - (x - tx) * z / k; ty = y - (y - ty) * z / k; k = z; draw();
}
const STEPS = [0.125, 0.25, 0.375, 0.5, 0.75, 1, 1.5, 2];
const nearer = d => zoom(d > 0 ? STEPS.find(s => s > k + .01) || 2 : STEPS.findLast(s => s < k - .01) || .125);
const centre = (x, y) => { tx = map.clientWidth / 2 - x * k; ty = map.clientHeight / 2 - y * k; draw(); };
function all() {
  const ns = [...nodes.values()], x0 = Math.min(...ns.map(n => n.x)) * GW, y0 = Math.min(...ns.map(n => n.y)) * GH;
  const w = Math.max(...ns.map(n => n.x + n.w)) * GW - x0, h = Math.max(...ns.map(n => n.y + n.h)) * GH - y0;
  k = Math.min(1, (map.clientWidth - Math.min(120, map.clientWidth / 12)) / w, (map.clientHeight - 56) / h);
  centre(x0 + w / 2, y0 + h / 2);
}
function show_(name) {                       // move only when it is not wholly in view
  const n = nodes.get(name), b = n.box.getBoundingClientRect(), m = map.getBoundingClientRect();
  if (b.left < m.left || b.right > m.right || b.top < m.top || b.bottom > m.bottom) centre((n.x + n.w / 2) * GW, (n.y + n.h / 2) * GH);
}
const fingers = new Map();
let moved = false, from = null;
const spot = e => { const m = map.getBoundingClientRect(); return [e.clientX - m.left, e.clientY - m.top]; };
map.addEventListener('wheel', e => { e.preventDefault(); zoom(k * Math.exp(-e.deltaY / 400), ...spot(e)); }, { passive: false });
map.addEventListener('pointerdown', e => {
  if (e.button) return;
  if (!fingers.size) { moved = false; from = spot(e); }
  fingers.set(e.pointerId, spot(e));
  desks.forEach(n => { if (n.desk.entered) n.desk.release(true); });     // a phone has no Esc: a touch beside the desk leaves it
});
addEventListener('pointermove', e => {
  const was = fingers.get(e.pointerId);
  if (!was) return;
  const now = spot(e), other = [...fingers].find(([id]) => id !== e.pointerId);
  if (!moved && !other && Math.hypot(now[0] - from[0], now[1] - from[1]) < 5) return;
  moved = true;
  fingers.set(e.pointerId, now);
  tx += (now[0] - was[0]) / (other ? 2 : 1); ty += (now[1] - was[1]) / (other ? 2 : 1);
  if (other) {
    const o = other[1], d = (a, b) => Math.max(1, Math.hypot(a[0] - b[0], a[1] - b[1]));
    zoom(k * d(now, o) / d(was, o), (now[0] + o[0]) / 2, (now[1] + o[1]) / 2);
  } else draw();
});
for (const t of ['pointerup', 'pointercancel']) addEventListener(t, e => fingers.delete(e.pointerId));
const nodeOf = e => { const b = e.target.closest && e.target.closest('.node'); return b && [...nodes.values()].find(n => n.box === b); };
map.addEventListener('click', e => {
  if (moved && e.detail) { e.stopPropagation(); e.preventDefault(); return; }     // a drag is not a click on a desk
  const n = nodeOf(e);
  if (n && n.desk) { choose(n.name); invite(n.name, 20000); }
}, true);
map.addEventListener('focusin', e => { const n = nodeOf(e); if (n && e.composedPath()[0].matches(':focus-visible')) { choose(n.name); show_(n.name); } });
map.addEventListener('scroll', () => { map.scrollLeft = map.scrollTop = 0; });     // the browser scrolls to what has the focus; the camera does that here
map.addEventListener('keydown', e => {
  const by = { ArrowLeft: [64, 0], ArrowRight: [-64, 0], ArrowUp: [0, 64], ArrowDown: [0, -64] }[e.key];
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  if (by) { tx += by[0]; ty += by[1]; draw(); } else if (e.key === '+' || e.key === '=') nearer(1); else if (e.key === '-') nearer(-1); else if (e.key === '0') all(); else return;
  e.preventDefault();
});
$('#in').onclick = () => nearer(1); $('#out').onclick = () => nearer(-1); $('#all').onclick = all;

if (innerWidth > 700) all();
else { const n = nodes.get(names[0]); k = Math.min(1, (map.clientWidth - 48) / (n.w * GW)); centre((n.x + n.w / 2) * GW, 0); ty = 28; draw(); }   // a phone starts at the first desk
choose(names[0]);
if (!S.receipts.length) said('Choose a desk, then send something along a line.');
invite(names.find(n => !nodes.get(n).stays) || names[0], STAY);
// A desk that is up but has not answered for a while has crashed: it starts again, and gets its things from the ledger.
const dumb = new Map();
function nurse() {
  for (const n of desks) {
    if (document.hidden || n.dozing || n.desk.state !== 'playing' || awake(n.name)) { dumb.delete(n); continue; }
    if (!dumb.has(n)) dumb.set(n, Date.now());
    else if (Date.now() - dumb.get(n) > 9000) { dumb.delete(n); n.desk.stop().then(() => n.desk.play()); }
  }
}
setInterval(() => { gap.step(); turns(); show(); nurse(); }, 300);
setInterval(fly, 100);
document.body.dataset.ready = '1';
