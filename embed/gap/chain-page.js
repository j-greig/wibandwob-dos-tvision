/* The page of the signs (embed/chain.html): four tokens' desks at one block of a log, each sign with its event and its reason.
 * Everything shown comes from chain.js, the log and the block. The visitor's clock is only used to say that a node is behind. */
import { DAY, View, events, label, read } from './chain.js';

const $ = s => document.querySelector(s), q = new URLSearchParams(location.search);
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
const DRAWN = { light: '\\|/', hum: '~ ~', cup: 'c[_]' };
const SCANS = { 1: 'https://etherscan.io/tx/', 10: 'https://optimistic.etherscan.io/tx/', 8453: 'https://basescan.org/tx/', 42161: 'https://arbiscan.io/tx/', 11155111: 'https://sepolia.etherscan.io/tx/' };
const plain = e => String(e.message || e).replace(/0x[0-9a-f]{40,}/gi, '0x...').slice(0, 200);   // a node's words may hold an address

let list = [], moments = [], tokens = [], view = null, real = false, scan = '', now = 0;
const nodes = new Map();             // token -> {box, desk, head, signs, want, has}

// ---- the time ----
const when = t => {
  if (real) return new Date(t * 1000).toISOString().slice(0, 16).replace('T', ' ') + ' UTC';
  const s = t - moments[0].time, two = n => String(n).padStart(2, '0');
  return `day ${Math.floor(s / DAY)}, ${two(Math.floor(s % DAY / 3600))}:${two(Math.floor(s % 3600 / 60))}:${two(s % 60)}`;
};
const did = { woke: 'woke', moved: 'moved', gone: 'was burned' };

function show(i) {
  now = Math.max(0, Math.min(moments.length - 1, i));
  const m = moments[now], here = list.filter(e => e.block === m.block);
  view = new View(list, m);
  $('#slide').value = now; $('#slide').setAttribute('aria-valuetext', `block ${m.block}, ${when(m.time)}`);
  $('#back').disabled = !now; $('#on').disabled = now === moments.length - 1;
  $('#what').textContent = `Block ${m.block}, ${when(m.time)}. ` + (here.length ? here.slice(0, 6).map(e => `${label(e.token)} ${did[e.kind]}`).join(', ') + (here.length > 6 ? ` and ${here.length - 6} more` : '') + ' in this block.' : 'Nothing moved in this block.');
  $('#sum').textContent = `Sum of all signs and answers below: ${view.sum(tokens)}. Another page with these tokens at this block has the same one.`;
  for (const [token, n] of nodes) {
    const last = view.last(token), told = view.told(token);
    n.box.classList.toggle('out', !view.awake(token));
    n.head.textContent = !last ? 'has not woken yet' : `${did[last.kind]} in block ${last.block}` + (last.kind === 'gone' ? '' : last.kind === 'moved' ? `, move ${view.moves(token)} of its life` : ', has not moved');
    n.signs.replaceChildren(...told.slice(0, 8).map(row), ...(told.length > 8 ? [el('li', '', `and ${told.length - 8} more`)] : []), ...(told.length || !view.awake(token) ? [] : [el('li', '', 'No signs at this block.')]));
    // What the desk is to show, by name. An answer is a note: words made here from the log, never anything that was sent.
    n.want = new Map();
    for (const s of told.slice(0, 8)) n.want.set(`${s.kind} ${s.about} ${s.kind === 'hum' ? s.block : ''}`, s);
    told.filter(s => s.answer).slice(-2).forEach((s, k) => n.want.set(`note ${s.about} ${s.answer.lines.join('|')}`, { note: `${s.about} says:\n${s.answer.lines.join('\n')}`, x: 2 + 29 * k }));
  }
  const u = new URL(location.href);
  u.searchParams.set('block', m.block);
  history.replaceState(null, '', u);
}

function row(s) {
  const li = el('li');
  li.append(el('b', '', DRAWN[s.kind]), `${s.kind[0].toUpperCase() + s.kind.slice(1)} for ${s.about}. Block ${s.block}: ${s.why}. `);
  if (real && scan && /^0x[0-9a-f]{64}$/i.test(s.tx || '')) { const a = el('a', '', 'the transaction'); a.href = scan + s.tx; a.target = '_blank'; a.rel = 'noreferrer noopener'; li.append(a); }
  li.append(el('span', 'said', s.answer ? `${s.about} answers: ${s.answer.lines.join(' ')}` : s.kind === 'cup' ? `${s.about} has not answered: it answers when it moves.` : ''));
  return li;
}

// ---- the desks: what each shows is put right one command at a time, so a desk that starts late or again gets its signs ----
function place(token) {
  const n = { box: el('section', 'desk'), head: el('span'), signs: el('ul', 'signs'), want: new Map(), has: new Map() }, h = el('h2', '', label(token) + '  ');
  const path = '/desk/LOG.TXT';
  h.append(n.head);
  n.desk = WibwobEmbed.create({ id: 'token-' + token, label: 'the desk of ' + label(token), cols: 60, rows: 20, cell: 8, autoplay: true, muted: true, src: q.get('page') || document.body.dataset.desktop,
    boot: { empty: true, files: { [path]: `I am ${label(token)}.\nI read the log.\n` }, commands: [['set_theme_variant', { variant: 'ega' }], ['open_text', { path, x: 14, y: 4, w: 30, h: 7 }]] } });
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) n.desk.play();
  n.desk.addEventListener('ready', () => { n.has.clear(); n.ready = true; });
  n.box.append(h, n.desk, n.signs);
  $('#desks').append(n.box);
  nodes.set(token, n);
}
async function settle(n) {
  if (n.busy || !n.ready || n.desk.state !== 'playing') return;
  n.busy = true;
  const run = (c, a) => n.desk.command(c, a);
  try {
    for (const [key, s] of [...n.has]) if (!n.want.has(key)) {
      if (s.note) await run('thing_drop', { id: s.id });
      else if (s.kind !== 'hum' && ![...n.want.values()].some(w => w.kind === s.kind && w.about === s.about)) await run('gap_sign', { kind: s.kind, about: s.about, ms: 1 });   // out in a moment
      n.has.delete(key);
    }
    for (const [key, s] of [...n.want]) if (!n.has.has(key)) {
      if (s.note) { const a = JSON.parse(await run('thing_make', { kind: 'note', text: s.note, name: 'answer', by: 'the log', x: s.x, y: 13 })); n.has.set(key, { ...s, id: a.id }); }
      else if ((await run('gap_sign', { kind: s.kind, about: s.about, ms: 10 * DAY * 1000, ...(s.side ? { side: s.side } : {}) })).startsWith('ok')) n.has.set(key, s);
    }
  } catch { /* it went away halfway: the next round puts it right */ }
  n.busy = false;
}

// ---- the log: the invented one of this repository, or a contract's, read only ----
async function recorded() {
  const r = await (await fetch(new URL('example/transfers.json', import.meta.url))).json();
  list = events(r.logs); moments = r.moments; tokens = r.tokens;
  $('#source').textContent = 'This log is INVENTED. It was written by hand to show the rules: there is no contract, no token and no transaction behind it.';
}
function asked() {
  const rpc = new URL(q.get('rpc')), contract = q.get('contract') || '', from = q.get('from') || '';
  if (rpc.protocol !== 'https:' && !/^(localhost|127\.0\.0\.1)$/.test(rpc.hostname)) throw new Error('rpc= is an https address');
  if (!/^0x[0-9a-f]{40}$/i.test(contract)) throw new Error('contract= is 0x and 40 digits');
  if (!/^\d{1,15}$/.test(from)) throw new Error('from= is the number of the block the contract was made in');
  return [rpc.href, contract, +from];
}
async function live() {
  const [rpc, contract, from] = asked(), source = t => { $('#source').textContent = t; };
  real = true;
  const more = async () => {
    list = await read(rpc, contract, from, { past: list.upto ? list : null, told: (b, end) => { if (!moments.length) source(`Reading the log: block ${b} of ${end}.`); } });
    const seen = new Map(list.map(e => [e.block, { block: e.block, time: e.time }]));
    seen.set(list.upto.block, list.upto);
    moments = [...seen.values()].slice(-200);
    $('#slide').max = moments.length - 1;
    const old = Date.now() / 1000 - list.upto.time;
    source(`A real contract, read only, from block ${from} to block ${list.upto.block}.` + (old > 1800 ? ` The node is behind, or this clock is ahead: its block is ${Math.round(old / 60)} minutes old.` : ''));
  };
  source('Reading the log.');
  await more();
  const v = new View(list, list.upto);
  tokens = [...v.past.keys()].filter(t => v.awake(t)).slice(0, 4);
  const chain = Number((await (await fetch(rpc, { method: 'POST', headers: { 'content-type': 'application/json' }, body: '{"jsonrpc":"2.0","id":1,"method":"eth_chainId","params":[]}' })).json().catch(() => ({}))).result);
  scan = SCANS[chain] || '';
  (async function next() {
    await new Promise(r => setTimeout(r, 15000));
    const newest = now === moments.length - 1, at = moments[now].block;
    try { await more(); show(newest ? moments.length - 1 : moments.findLastIndex(m => m.block <= at)); } catch (e) { source(`The node did not answer (${plain(e)}). What is below is as of block ${list.upto.block}.`); }
    next();
  })();
}

try {
  await (q.has('rpc') ? live() : recorded());
  const named = (q.get('tokens') || '').split(',').filter(t => /^\d{1,78}$/.test(t)).map(t => BigInt(t).toString());
  if (named.length) tokens = [...new Set(named)].slice(0, 4);
  WibwobEmbed.maxLive = 4;
  tokens.forEach(place);
  $('#slide').max = moments.length - 1;
  $('#slide').oninput = e => show(+e.target.value);
  $('#back').onclick = () => show(now - 1);
  $('#on').onclick = () => show(now + 1);
  const b = q.get('block'), i = b === null ? -1 : moments.findLastIndex(m => m.block <= +b);
  show(b === null ? real ? moments.length - 1 : 0 : Math.max(0, i));
  setInterval(() => nodes.forEach(settle), 300);
} catch (e) { $('#source').textContent = `No log: ${plain(e)}.`; }

// The page as text, for whoever does not look at it.
window.chainText = () => [$('#source'), $('#what'), $('#sum')].map(e => e.textContent).concat([...nodes].map(([t, n]) => `${label(t)} ${n.head.textContent}\n${[...n.signs.children].map(li => '  ' + li.textContent).join('\n')}`)).join('\n');
window.chainDesks = () => Object.fromEntries([...nodes].map(([t, n]) => [t, { ready: !!n.ready, done: !n.busy && n.has.size === n.want.size && [...n.want.keys()].every(k => n.has.has(k)), desk: n.desk }]));
document.body.dataset.ready = '1';
