/* The twelve houses of "One cat" as a chain tells of it (docs/house.md): its two kinds of event, and an invented one to try things on.
 * What the bytes of a house mean is contracts/house.json. How the houses stand is worked out by the desk (app/house_life.cpp).
 */
import { moves, TRANSFER } from './chain.js';

export const ROOM = '0xcba2263ad777f8d8f2abf7e1357123ae20ca0ae43f2865b810cbd023c8bb773b';   // Room(uint256,bytes4)
export const topics = [[TRANSFER, ROOM]];
export function means(l) {
  if (l.topics[0].toLowerCase() === ROOM && l.topics.length === 2 && /^0x[0-9a-fA-F]{8}/.test(l.data || '')) return { kind: 'room', token: BigInt(l.topics[1]).toString(), value: l.data.slice(2, 10).toLowerCase() };
  return moves(l);
}

const word = n => '0x' + BigInt(n).toString(16).padStart(64, '0');
export const lit = (room, to = 1) => ({ topics: [TRANSFER, word(0), word(to), word(room)], data: '0x' });
export const set = (room, state) => ({ topics: [ROOM, word(room)], data: '0x' + state.padEnd(64, '0') });

// Invented sales: a house every `each` seconds from `start`. The holder of house 5 puts the lamp out for a while when 7 is sold. The same every time.
export function invented({ start, each = 3600, houses = 12 } = {}) {
  const logs = [];
  let block = 100;
  const add = (time, l) => logs.push({ ...l, blockNumber: '0x' + (++block).toString(16), blockHash: '0xh' + block, logIndex: '0x0', blockTimestamp: '0x' + Math.round(time).toString(16) });
  for (let n = 1; n <= houses; n++) {
    const t = start + (n - 1) * each;
    add(t, lit(n));
    if (n === 7) { add(t + each * 0.6, set(5, '01000000')); add(t + each * 0.9, set(5, '00000000')); }
  }
  return logs;
}
