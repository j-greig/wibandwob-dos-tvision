/* State from outside: small events from a source, told to desks (docs/sources.md). A clock, a tape, a neighbour, a chain nobody has
 * deployed and a real node are all sources, and a desk cannot tell them apart. An event is the message `event` of wire.js:
 *
 *   { t: 'event', what: 'room', of: '3', value: '02050300', at: 1766714400, n: 7 }        at: seconds, n: goes up by one
 *
 *   const source = chain({ rpc, contract, from, ...house });   await source() -> the events since last time
 *   new Follow({ house: source }).add(run).step()              tells them to every desk, each once
 *
 * A source only reads. Nothing here signs, sends or spends.
 */
import { read } from './chain.js';

// Events of a chain's log. ask: who answers instead of a network (node() below), topics and means: house.js, else transfers.
export function chain({ rpc = '', contract, from = 0, topics, means, depth, ask, wait, step }) {
  const more = Object.fromEntries(Object.entries({ topics, means, depth, ask, wait, step }).filter(e => e[1] !== undefined));
  let past = null, told = 0, last = '';
  return async () => {
    const list = await read(rpc, contract, from, { ...more, past });
    if (list === past) return [];
    // A block that was replaced after it was told: everything is told again from the start, and desks go by the newest telling.
    const again = told > list.length || told > 0 && key(list[told - 1]) !== last;
    past = list;
    const fresh = list.slice(again ? 0 : told).map((e, i) => event(e.kind, { of: e.token, value: e.value, at: e.time, n: (again ? 0 : told) + i + 1 }));
    told = list.length; last = told ? key(list[told - 1]) : '';
    return again ? [event('again', { at: list.upto.time, n: 0 }), ...fresh] : fresh;
  };
}
const key = e => `${e.block}.${e.index}.${e.kind}.${e.token}.${e.value || ''}`;
export function event(what, { of, to, value, at, n }) {
  const m = { t: 'event', what, at };
  for (const [k, v] of Object.entries({ of, to, value, n })) if (v !== undefined && v !== '') m[k] = k === 'n' ? v : String(v);
  return m;
}

// A node that never was: it answers chain.js from a list of logs, up to what has happened by now() (seconds). For tests and films.
export function node(logs, { now = () => Date.now() / 1000 } = {}) {
  const at = l => Number(l.blockTimestamp), num = l => Number(l.blockNumber), first = logs.length ? num(logs[0]) - 1 : 0;
  const so = () => logs.filter(l => at(l) <= now());
  return async (_, { body }) => {
    const { method, params } = JSON.parse(body), hex = n => '0x' + n.toString(16);
    const head = () => { const l = so().at(-1); return l ? num(l) : first; };
    const result = method === 'eth_blockNumber' ? hex(head())
      : method === 'eth_getBlockByNumber' ? (l => ({ timestamp: l ? l.blockTimestamp : hex(Math.floor(now())), hash: l ? l.blockHash : '0xh' + Number(params[0]) }))(logs.find(l => num(l) === Number(params[0])))
      : method === 'eth_getLogs' ? so().filter(l => num(l) >= Number(params[0].fromBlock) && num(l) <= Number(params[0].toBlock)) : null;
    return { status: 200, json: async () => ({ result }) };
  };
}

// One event each `every` seconds of the clock: the same for everybody who reads it.
export function clock({ every = 60, now = () => Date.now() / 1000 } = {}) {
  let last = Math.floor(now() / every);
  return async () => { const k = Math.floor(now() / every); if (k === last) return []; last = k; return [event('tick', { value: new Date(k * every * 1000).toISOString().slice(11, 16), at: k * every, n: k })]; };
}

// A tape (docs/tape.md) told again: its marks, and what was done, at the pace it had. speed 2 is twice as fast.
export function tape(text, { now = () => Date.now() / 1000, speed = 1 } = {}) {
  const start = now(), all = [];
  for (const line of text.split('\n').slice(1)) {
    let row; try { row = JSON.parse(line); } catch { continue; }
    if (row[1] === 'm') all.push([row[0], 'mark', '', row[2]]);
    if (row[1] === 'c') { const c = typeof row[2] === 'string' ? JSON.parse(row[2]) : row[2]; all.push([row[0], 'did', c.by, c.name]); }
  }
  let i = 0;
  return async () => { const out = []; for (; i < all.length && all[i][0] / speed <= now() - start; i++) out.push(event(all[i][1], { of: slug(all[i][2]), value: all[i][3], at: Math.round(start + all[i][0] / speed), n: i + 1 })); return out; };
}
const slug = s => String(s || '').replace(/[^\w.-]/g, '-').slice(0, 24);

// What crossed between desks: a neighbour as a source. gap: a Gap or its ledger.
export function neighbours(gap) {
  const S = () => (gap.ledger || gap).state;
  let last = S().receipts.length ? S().receipts.at(-1).n : 0;
  return async () => { const fresh = S().receipts.filter(r => r.n > last); if (fresh.length) last = fresh.at(-1).n; return fresh.map(r => event(r.to ? 'crossed' : 'ended', { of: r.from, to: r.to, value: r.name, at: Math.round(r.at / 1000), n: r.n })); };
}

// Reads its sources and tells every desk what it has not heard, in order. A desk that was away is told the rest when it is back, and
// one that comes later hears it all: the desk keeps what it knows by source and number, so nothing counts twice.
export class Follow {
  constructor(sources, { most = 500, trouble = () => {} } = {}) {
    this.sources = Object.entries(sources).map(([name, read]) => ({ name, read, list: [], again: 0 }));
    this.desks = []; this.most = most; this.trouble = trouble;
  }
  add(run) { this.desks.push({ run, heard: new Map() }); return this; }
  async step() {
    if (this.busy) return;
    this.busy = true;
    for (const s of this.sources) {
      let fresh = [];
      try { fresh = await s.read(); } catch (e) { this.trouble(s.name, e); }
      for (const e of fresh) { if (e.what === 'again') { s.list = []; s.again++; } s.list.push(e); }
    }
    await Promise.all(this.desks.map(async d => {
      for (const s of this.sources) {
        let h = d.heard.get(s.name);
        if (!h || h.again !== s.again) d.heard.set(s.name, h = { again: s.again, n: 0 });
        while (h.n < s.list.length) {
          const { t, ...e } = s.list[h.n];
          let a = '';
          try { a = await d.run('outside', { ...e, from: s.name }); } catch { return; }
          if (typeof a !== 'string' || a === '' || /^err unknown/.test(a)) return;
          h.n++;
        }
      }
    }));
    this.busy = false;
  }
}
