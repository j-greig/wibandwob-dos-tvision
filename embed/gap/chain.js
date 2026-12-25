/* Desks on chain that know what the others are doing (docs/crossings.md § On chain).
 *
 * Everything here is worked out from the public log of an ERC-721 contract and the time, with no server: any page that shows a token
 * reads the same log and comes to the same signs, so what a token does about its neighbours can be checked by anyone.
 * Reading only. Nothing here signs, sends or spends, and a price is never read.
 *
 *   moved   the token changed hands     every other token leaves a light on in one window for a day
 *   woke    the token was minted        the nearest token hums, and the new one hums back
 *   quiet   30 days with no move of it  the nearest token has a cup put outside its door, until it moves again
 */
export const TRANSFER = '0xddf252ad1be2c89b69c2b068fc378daa952ba7f163c4a11628f55a4df523b3ef';
export const DAY = 86400, QUIET = 30 * DAY, HUM = 60;
const NOBODY = '0x' + '0'.repeat(64);

// eth_getLogs entries, with the block's time in `time` (seconds), as events in the order they happened. Who sent it to whom is
// not kept: only that the token was made or moved.
export function events(logs) {
  const seen = new Set();
  return logs.filter(l => l.topics && l.topics.length === 4 && l.topics[0].toLowerCase() === TRANSFER && !l.removed)
    .map(l => ({ kind: l.topics[1] === NOBODY ? 'woke' : 'moved', token: BigInt(l.topics[3]).toString(), time: Number(l.time ?? l.blockTimestamp), block: Number(l.blockNumber), index: Number(l.logIndex), tx: l.transactionHash }))
    .filter(e => { const k = `${e.block}:${e.index}`; return seen.has(k) ? false : seen.add(k); })
    .sort((a, b) => a.block - b.block || a.index - b.index);
}

// The other token with the nearest number, the lower of two as near.
export function nearest(token, all) {
  const n = BigInt(token), far = o => { const d = BigInt(o) - n; return d < 0n ? -d : d; };
  return all.filter(o => o !== token).sort((a, b) => { const d = far(a) - far(b); return d ? (d < 0n ? -1 : 1) : BigInt(a) < BigInt(b) ? -1 : 1; })[0] || '';
}

// What this token shows at `now` (seconds). Each sign names the event it comes from.
export function signs(token, list, now) {
  const past = list.filter(e => e.time <= now), last = new Map();
  for (const e of past) last.set(e.token, e);
  const all = [...last.keys()], out = [];
  if (!last.has(token)) return out;
  for (const e of past) {
    if (e.kind === 'moved' && e.token !== token && now - e.time < DAY && last.get(e.token) === e) out.push({ kind: 'light', about: '#' + e.token, until: e.time + DAY, tx: e.tx });
    if (e.kind === 'woke' && now - e.time < HUM) {
      const then = [...new Set(past.filter(o => o.block <= e.block).map(o => o.token))], by = nearest(e.token, then);
      if (by === token) out.push({ kind: 'hum', about: '#' + e.token, until: e.time + HUM, tx: e.tx });
      else if (by && e.token === token) out.push({ kind: 'hum', about: '#' + by, until: e.time + HUM, tx: e.tx, back: true });
    }
  }
  for (const e of last.values())
    if (now - e.time >= QUIET && e.token !== token && nearest(e.token, all) === token) out.push({ kind: 'cup', about: '#' + e.token, until: 0, tx: e.tx, side: BigInt(e.token) < BigInt(token) ? 'left' : 'right' });
  return out;
}

// The contract's log from any public node, in steps a public node accepts.
export async function read(rpc, contract, from, { step = 5000, ask = fetch } = {}) {
  let id = 0;
  const call = async (method, params) => {
    const r = await (await ask(rpc, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ jsonrpc: '2.0', id: ++id, method, params }) })).json();
    if (r.error) throw new Error(`${method}: ${r.error.message}`);
    return r.result;
  };
  const hex = n => '0x' + n.toString(16), head = Number(await call('eth_blockNumber', [])), logs = [], times = new Map();
  for (let a = from; a <= head; a += step) logs.push(...await call('eth_getLogs', [{ address: contract, topics: [TRANSFER], fromBlock: hex(a), toBlock: hex(Math.min(head, a + step - 1)) }]));
  for (const l of logs) {
    if (!l.blockTimestamp && !times.has(l.blockNumber)) times.set(l.blockNumber, Number((await call('eth_getBlockByNumber', [l.blockNumber, false])).timestamp));
    l.time = Number(l.blockTimestamp || times.get(l.blockNumber));
  }
  return events(logs);
}
