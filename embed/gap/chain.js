/* Desks on chain that know what the others are doing, and answer (docs/chain-signs.md).
 *
 * Everything here is worked out from the public log of an ERC-721 contract up to one block, with no server: any page that shows the
 * same block of the same contract comes to the same signs and the same answers, so both can be checked by anyone.
 * Reading only. Nothing here signs, sends or spends; a price is never read, and who held a token is not kept.
 *
 *   moved   the token changed hands     every other token leaves a light on in one window for a day
 *   woke    the token was minted        the nearest token hums, and the new one hums back
 *   quiet   30 days with no move of it  the nearest token has a cup put outside its door, until it moves again
 *   gone    the token was burned        the nearest token keeps one light on for it, with no end; nothing else, and no answer
 *
 * RULES goes up when a rule or a wording changes: two pages agree when the contract, the block and RULES are the same.
 */
export const RULES = 1;
export const TRANSFER = '0xddf252ad1be2c89b69c2b068fc378daa952ba7f163c4a11628f55a4df523b3ef';
export const DAY = 86400, QUIET = 30 * DAY, HUM = 60;
const NOBODY = '0x' + '0'.repeat(64);

// eth_getLogs entries in the order they were heard, with the block's time in `time` (seconds), as events in the order they happened.
// A block that was replaced takes its events with it: a log marked removed cancels its own block's copy, and a log with another block
// hash puts out what was heard of that height before.
// means: what one log says, {kind, token, ...}, or null when it is nothing this is about.
export function moves(l) {
  if (l.topics.length !== 4 || l.topics[0].toLowerCase() !== TRANSFER) return null;
  const made = l.topics[1] === NOBODY, gone = l.topics[2] === NOBODY;
  return made && gone ? null : { kind: gone ? 'gone' : made ? 'woke' : 'moved', token: BigInt(l.topics[3]).toString() };   // from nobody to nobody is nothing
}
export function events(logs, means = moves) {
  const blocks = new Map();
  for (const l of logs) {
    const e = l.topics && l.topics.length ? means(l) : null;
    if (!e) continue;
    const block = Number(l.blockNumber), index = Number(l.logIndex), hash = l.blockHash || '';
    let b = blocks.get(block);
    if (l.removed) { if (b && b.hash === hash) b.logs.delete(index); continue; }
    if (!b || b.hash !== hash) blocks.set(block, b = { hash, logs: new Map() });
    const time = Number(l.time ?? l.blockTimestamp);
    if (!Number.isFinite(time)) continue;                       // a log with no time cannot be placed
    b.logs.set(index, { ...e, time, block, index, tx: l.transactionHash });
  }
  return [...blocks.values()].flatMap(b => [...b.logs.values()]).sort((a, b) => a.block - b.block || a.index - b.index);
}

// A token's number as a desk shows it. Some contracts use 77 digits, and a desk cuts what a sign is about at 32 letters.
export const label = token => '#' + (token.length > 20 ? token.slice(0, 8) + '..' + token.slice(-8) : token);

// The nearest other number in a sorted row of BigInts, the lower of two as near.
function beside(n, row) {
  let low = 0, high = row.length;
  while (low < high) { const m = (low + high) >> 1; if (row[m] < n) low = m + 1; else high = m; }
  const under = row[low - 1], over = row[row[low] === n ? low + 1 : low];
  return under === undefined ? over : over === undefined || n - under <= over - n ? under : over;
}
export function nearest(token, all) {
  const n = beside(BigInt(token), all.map(BigInt).sort((a, b) => a < b ? -1 : a > b ? 1 : 0));
  return n === undefined ? '' : n.toString();
}

const newest = (h, block = Infinity) => { let i = h.length - 1; while (i >= 0 && h[i].block > block) i--; return h[i]; };
const up = e => !!e && e.kind !== 'gone';
const times = n => n === 1 ? 'once' : n === 2 ? 'twice' : n + ' times';

// Every token at one moment: `now` is {block, time} (the block shown and its own time), or seconds alone.
// The time is the block's, never the visitor's clock, so a clock that is wrong changes nothing.
export class View {
  constructor(list, now) {
    this.now = typeof now === 'object' ? now : { block: Infinity, time: now };
    const past = list.filter(e => e.block <= this.now.block && e.time <= this.now.time), t = this.now.time;
    this.past = new Map();                                      // token -> its events, oldest first
    for (const e of past) { const h = this.past.get(e.token); if (h) h.push(e); else this.past.set(e.token, [e]); }
    this.ids = [...this.past].map(([token, h]) => [BigInt(token), h]).sort((a, b) => a[0] < b[0] ? -1 : a[0] > b[0] ? 1 : 0);
    this.seat = new Map(this.ids.map(([, h], i) => [h[0].token, i]));
    this.rows = new Map(); this.counts = new Map();
    this.moved = []; this.near = new Map();                     // the lights everybody leaves; what the nearest one alone shows
    const give = (token, s) => { if (!token) return; const g = this.near.get(token); if (g) g.push(s); else this.near.set(token, [s]); };
    const sign = (kind, e, until, why, more) => ({ kind, about: label(e.token), token: e.token, until, block: e.block, index: e.index, tx: e.tx, why, ...more });
    for (const e of past) {
      if (e.kind === 'moved' && t - e.time < DAY && this.last(e.token) === e) this.moved.push(sign('light', e, e.time + DAY, `${label(e.token)} moved, so every other token leaves a light on for a day`));
      if (e.kind === 'woke' && t - e.time < HUM && this.last(e.token).kind !== 'gone') {
        const by = this.nearest(e.token, e.block);
        if (!by || !this.awake(by)) continue;
        give(by, sign('hum', e, e.time + HUM, `${label(e.token)} woke, and this is the nearest token`));
        give(e.token, { ...sign('hum', e, e.time + HUM, `this one woke, and ${label(by)} is the nearest token: it hums back`), about: label(by), token: by, back: true });
      }
    }
    for (const [token, h] of this.past) {
      const e = h.at(-1);
      if (e.kind === 'gone') give(this.nearest(token), sign('light', e, 0, `${label(token)} was burned, and its light stays with the nearest token`, { stays: true }));
      else if (t - e.time >= QUIET) {
        const by = this.nearest(token);
        give(by, sign('cup', e, 0, `${label(token)} has not moved for 30 days, and this is the nearest token`, { side: by && BigInt(token) < BigInt(by) ? 'left' : 'right' }));
      }
    }
  }
  last(token, block) { return newest(this.past.get(token) || [], block); }
  awake(token, block) { return up(this.last(token, block)); }
  // Every token awake after a block; the ones that were burned are nobody's neighbour.
  row(block = Infinity) {
    if (!this.rows.has(block)) this.rows.set(block, this.ids.filter(([, h]) => up(newest(h, block))).map(([n]) => n));
    return this.rows.get(block);
  }
  nearest(token, block) { const n = beside(BigInt(token), this.row(block)); return n === undefined ? '' : n.toString(); }
  // Was `token` the nearest to `other` after an earlier block? Looks out from `other` to the first one awake on each side, so asking
  // about a hundred blocks does not take a hundred rows.
  wasNearest(token, other, block) {
    const here = this.seat.get(other), row = [];
    for (const way of [-1, 1]) { let i = here + way; while (this.ids[i] && !up(newest(this.ids[i][1], block))) i += way; if (this.ids[i]) row.push(this.ids[i][0].toString()); }
    return nearest(other, row) === token;
  }
  moves(token) {
    if (!this.counts.has(token)) this.counts.set(token, (this.past.get(token) || []).filter(e => e.kind === 'moved').length);
    return this.counts.get(token);
  }

  // What one token shows. Each sign names the event it comes from and says why.
  signs(token) { return this.awake(token) ? [...this.moved.filter(s => s.token !== token), ...this.near.get(token) || []] : []; }

  // What the token a sign is about says back to the one that shows it: two short lines, each a fact out of the two histories.
  // null where there is no answer: one that is quiet answers by moving, and one that was burned does not answer.
  answer(token, s) {
    if (s.kind === 'cup' || s.stays || !this.awake(token) || !this.awake(s.token)) return null;
    const them = this.moves(s.token), me = this.moves(token), said = lines => ({ from: s.token, to: token, lines });
    if (s.kind === 'hum') {
      if (s.back) return said(['good morning.', them ? `I have moved ${times(them)}.` : 'I have not moved yet.']);
      const ago = s.block - this.past.get(token)[0].block;
      return said(['I am awake.', ago ? `you came ${ago} block${ago === 1 ? '' : 's'} before me.` : 'you too, in the same block.']);
    }
    const h = this.past.get(s.token), i = h.findIndex(e => e.block === s.block && e.index === s.index), was = h[i - 1];
    if (was && h[i].time - was.time >= QUIET && this.wasNearest(token, s.token, s.block - 1)) return said(['I found the cup.', 'thank you.']);
    const mine = this.last(token);
    if (mine.kind === 'moved' && this.now.time - mine.time < DAY) return said(['you moved too.', 'a light for a light.']);
    return said([`I have moved ${times(them)}.`, me ? `you have moved ${times(me)}.` : 'you have not moved.']);
  }

  // A token's signs with their answers, and a short sum of them: two people can read their sums to each other.
  told(token) { return this.signs(token).map(s => ({ ...s, answer: this.answer(token, s) })); }
  sum(tokens) {
    let h = 2166136261;
    const text = JSON.stringify([RULES, tokens.map(t => [t, this.awake(t), this.told(t).map(s => [s.kind, s.token, s.block, s.index, s.until, s.side || '', s.answer && s.answer.lines])])]);
    for (const c of text) h = Math.imul(h ^ c.codePointAt(0), 16777619) >>> 0;
    return h.toString(16).padStart(8, '0');
  }
}
export const signs = (token, list, now) => new View(list, now).signs(token);

// The contract's log from any public node, as events; `upto` on the list is the block it was read up to: {block, time, hash}.
// It stops `depth` blocks before the newest, where a block is seldom replaced. past: an earlier answer to go on from, read again from
// the start when the block it ended at has been replaced. A step the node refuses is halved; a busy node is asked again.
export async function read(rpc, contract, from, { step = 5000, depth = 12, past = null, topics = [TRANSFER], means = moves, ask = fetch, wait = ms => new Promise(r => setTimeout(r, ms)), told = () => {} } = {}) {
  let id = 0;
  const call = async (method, params) => {
    for (let n = 0; ; n++) {
      const r = await ask(rpc, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ jsonrpc: '2.0', id: ++id, method, params }) });
      if (r.status === 429 || r.status >= 500) { if (n < 4) { await wait(1000 * 2 ** n); continue; } throw new Error(`${method}: the node is busy (${r.status})`); }
      const m = await r.json();
      if (m.error) throw Object.assign(new Error(`${method}: ${m.error.message}`), { refused: true });
      return m.result;
    }
  };
  const hex = n => '0x' + n.toString(16), block = async n => {
    const b = await call('eth_getBlockByNumber', [hex(n), false]);
    if (!b) throw new Error(`the node does not have block ${n}`);
    return { block: n, time: Number(b.timestamp), hash: b.hash };
  };
  const at = await block(Math.max(0, Number(await call('eth_blockNumber', [])) - depth));
  if (past && past.upto.block > at.block) return past;            // this node is behind the one asked before
  if (past && (await block(past.upto.block)).hash !== past.upto.hash) past = null;
  const logs = [], when = new Map([[at.block, at.time]]);
  for (let a = past ? Math.max(from, past.upto.block + 1) : from; a <= at.block;) {
    const b = Math.min(at.block, a + step - 1);
    let got;
    try { got = await call('eth_getLogs', [{ address: contract, topics, fromBlock: hex(a), toBlock: hex(b) }]); }
    catch (e) { if (!e.refused || b === a) throw e; step = Math.max(1, (b - a + 1) >> 1); continue; }
    for (const l of got) logs.push(l);                          // not push(...got): a long answer is too many arguments
    told(b, at.block);
    a = b + 1;
  }
  for (const l of logs) {
    const n = Number(l.blockNumber);
    if (!l.blockTimestamp && !when.has(n)) when.set(n, (await block(n)).time);
    l.time = Number(l.blockTimestamp || when.get(n));
  }
  return Object.assign([...past || [], ...events(logs, means)], { upto: at });
}
