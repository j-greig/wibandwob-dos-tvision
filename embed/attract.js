/* Desks that show themselves: what a desk asks for next, from what is on it, what the other desk just did, and the newest block.
 *
 *   const next = ideas({ me: 'wib', desks, fact, memory })      best first: [{ kind, text, why, expect, thing }]
 *
 * desks: { wib: { windows: [{ id, type, x, y, w, h, z }], sky: '' }, wob: ... }, fact: { full: 0..100, seed: hex, what: 'block' | 'clock' }.
 * Nothing in here is random: the same desks, fact and memory give the same ideas. The small model has the last word: the page asks it
 * for a plan (ask_plan) and passes over an idea whose program is not what `expect` says, or of which it is not sure.
 */
const OTHER = { wib: 'wob', wob: 'wib' }, NAME = { wib: 'Wib', wob: 'Wob' };
// What the model opens well and what looks alive in 40 x 20. Not here: blocks and test_pattern (they flash), terminal,
// browser and find, and big letters, which a page has no fonts for.
const THINGS = ['cube', 'torus', 'orbit', 'life', 'verse', 'mycelium', 'gradient', 'garden'];
const PICTURES = ['candle', 'kettle', 'robot', 'cat', 'castle', 'clock', 'bell', 'computer', 'floppy disk', 'island', 'jelly', 'gardener', 'donkey', 'library', 'wibbler', 'mech', 'spiral', 'skyline'];
const APPS = [['breathing', 'I need to breathe.'], ['stopwatch', 'I want to know how long this takes.'], ['counter', 'I am going to count them.'], ['coin', 'I cannot decide.'], ['timer for tea', 'It is time for tea.']];
const APP_NAME = { breathing: 'breathing app', 'timer for tea': 'tea timer' };
const a = n => (/^[aeiou]/.test(n) ? 'an ' : 'a ') + n;
const say = n => n === 'life' ? 'game of life' : n;
const list = l => l.length < 2 ? l.join('') : l.slice(0, -1).join(', ') + ' and ' + l.at(-1);

// The same words and number give the same answer: 0..1.
export function spread(...words) {
  let h = 2166136261;
  for (const c of words.join('|')) h = Math.imul(h ^ c.charCodeAt(0), 16777619);
  h = Math.imul(h ^ h >>> 15, 2246822507); h = Math.imul(h ^ h >>> 13, 3266489909);
  return ((h ^ h >>> 16) >>> 0) / 4294967296;
}
const order = (l, seed, ...why) => [...l].sort((x, y) => spread(seed, ...why, x) - spread(seed, ...why, y));

export class Memory {
  constructor() { this.n = 0; this.kinds = new Map(); this.texts = new Map(); this.last = {}; this.names = {}; }
  // name of a window: what it was asked for, for a picture has no title
  nameOf(desk, w) { return (this.names[desk] || {})[w.id] || (THINGS.includes(w.type) ? w.type : w.type === 'text_editor' ? 'editor' : ''); }
  did(desk, idea, opened = []) {
    this.n++;
    this.kinds.set(desk + idea.kind, this.n); this.texts.set(idea.text, this.n);
    this.last[desk] = idea;
    const names = this.names[desk] = this.names[desk] || {};
    opened.forEach((id, i) => { const n = (idea.names || [])[i]; if (n) names[id] = n; });
  }
}

export function ideas({ me, desks, fact, memory }) {
  const other = OTHER[me], mine = desks[me], theirs = desks[other], seed = `${fact.seed}.${memory.n}`, out = [];
  const add = (kind, worth, text, why, expect, more = {}) => out.push({ kind, worth, text, why, expect, ...more });
  const old = [...mine.windows].sort((x, y) => +x.id.slice(1) - +y.id.slice(1)), names = old.map(w => memory.nameOf(me, w));
  const known = old.filter((w, i) => THINGS.includes(names[i]) && names.filter(n => n === names[i]).length === 1), n = old.length;
  const seen = theirs.windows.map(w => memory.nameOf(other, w)).filter(Boolean), before = memory.last[other];
  const drawn = seen.filter(n => PICTURES.includes(n)).at(-1);        // notes and papers name pictures only: a window's name in a sentence makes the model open one
  const free = order(THINGS.filter(t => !names.includes(t)), seed, 'thing'), art = order(PICTURES.filter(p => !names.includes(p)), seed, 'art');
  const side = spread(seed, 'side') < 0.5 ? 'left' : 'right', far = side === 'left' ? 'right' : 'left';
  const block = fact.what === 'block', full = `This ${block ? 'block' : 'minute'} is ${fact.full}% ${block ? 'full' : 'gone'}.`;

  if (n >= 3) {                                                       // no more than three: a phone draws all of them
    if (known.length) {
      const t = memory.nameOf(me, known[0]), keep = memory.nameOf(me, known.at(-1));
      add('close', 9, `close the ${t}`, `Three is enough. The ${say(t)} has been here longest.`, `^close \\[ type ${t} \\]$`);
      add('keep', 5, `close everything but the ${keep}`, `${full} I keep the ${say(keep)}.`, `^keep \\[ type ${keep} \\]$`);
    }
    add('clear', known.length ? 3 : 9, 'close everything', `${full} I start again.`, '^close \\[ all \\]$');
    add('tile', 8, 'tile the windows', 'They are standing on each other.', '^tile$');
  } else {
    if (n === 0) for (const [x, y] of [[free[0], free[1]], [free[2], free[3]]]) {
      add('pair', 9, `open ${a(x)} on the left and ${a(y)} on the right`, `An empty desk. I put ${a(say(x))} beside ${a(say(y))}.`, `^open \\$a ${x} ; open \\$b ${y} ; fill \\$a left ; fill \\$b right$`, { names: [x, y] });
      add('floors', 8, `open ${a(x)} on the top and ${a(y)} on the bottom`, `${full} The ${say(x)} goes upstairs.`, `^open \\$a ${x} ; open \\$b ${y} ; fill \\$a top ; fill \\$b bottom$`, { names: [x, y] });
    }
    if (n < 2) {
      add('twins', 5, `open two ${free[0] === 'life' ? 'cube' : free[0]}s side by side`, 'One of each is lonely.', `^open \\$a \\w+ ; open \\$b \\w+ ; layout \\$a \\$b$`);
      add('row', 4, 'open three editors in a row', `${NAME[other]} will want to write something.`, 'layout \\$a \\$b \\$c$');
    }
    for (const t of seen.filter(t => THINGS.includes(t) && !names.includes(t)).slice(-1))
      add('echo', 8, `open ${a(t)} on the ${side}`, `${NAME[other]} has ${a(say(t))}. I want one too.`, `^open \\$a ${t} ; fill \\$a ${side}$`, { names: [t] });
    add('one', 5, `open ${a(free[0])} on the ${far}`, `${full} That is ${a(say(free[0]))}.`, `^open \\$a ${free[0]} ; fill \\$a ${far}$`, { names: [free[0]] });
    for (const p of art.slice(0, 3)) add('draw', 6, `draw ${a(p)}`, seen.length ? `${NAME[other]} has ${a(say(seen.at(-1)))}. I answer with ${a(p)}.` : `${full} I think of ${a(p)}.`, `^picture \\$a " ${p} "$`, { names: [p] });
    const [what, why] = order(APPS.map(x => x.join('|')), seed, 'app')[0].split('|');
    add('app', 5, what === 'coin' ? 'make an app to flip a coin' : what === 'stopwatch' ? 'make me a stopwatch' : what === 'timer for tea' ? 'make me a timer for tea' : `make me a ${what} app`, why, `^app \\$a " ${what} "$`, { names: [APP_NAME[what] || what] });
    { const t = free[1], c = spread(seed, 'corner') < 0.5 ? 'top left' : 'bottom right';
      add('corner', 5, `open ${a(t)} and put it in the ${c} corner`, `There is room in the ${c} corner.`, `^open \\$a ${t} ; put \\$a ${c.replace(' ', '')}$`, { names: [t] }); }
    if (n === 0) add('three', 6, `draw three ${art[4]}s side by side`, `${full} I think of three things, and they are all ${art[4]}s.`, `^picture \\$a " ${art[4]}s? " ; picture \\$b " ${art[4]}s? " ; picture \\$c " ${art[4]}s? "`, { names: [art[4], art[4], art[4]] });
    const words = theirs.sky ? `it is ${theirs.sky === 'snow' ? 'snowing' : 'raining'} on ${other}` : drawn ? `i like the ${drawn}` : `hello ${other}`;
    add('write', 6, `write "${words}" in a new editor`, 'I write down what I see.', `write \\$a " ${words} "$`, { names: ['editor'] });
  }

  for (const w of known.slice(-2)) {
    const t = memory.nameOf(me, w), to = w.x > 8 ? 'left' : 'right';
    if (w.w < 60) add('move', 5, `move the ${t} to the ${to}`, `The ${say(t)} has stood there long enough.`, `^fill \\[ type ${t} \\] ${to}$`);
    if (n > 1 && old.some(o => o.z < w.z)) add('front', 3, `bring the ${t} to the front`, `I cannot see the ${say(t)}.`, `^focus \\[ type ${t} \\]$`);
    const wide = 30 + Math.floor(spread(seed, 'wide', t) * 4) * 5;
    if (Math.abs(w.w - wide) > 6) add('size', 4, `make the ${t} ${wide} wide`, `${full} The ${say(t)} is the wrong size.`, `^size \\[ type ${t} \\] ${wide} =$`);
  }
  if (n === 2) add('tile', 4, 'tile the windows', 'Side by side, please.', '^tile$');
  if (names.includes('editor')) add('reverse', 5, 'reverse the text in the editor', 'I read it backwards, to be sure.', '^reverse \\[ type text_editor \\]$');
  if (memory.last[me] && /^(move|size|tile)$/.test(memory.last[me].kind)) add('undo', 4, 'undo that', 'No. It was better before.', '^undo$');

  // The sky goes by the block, or by the other desk's sky.
  const sky = fact.full >= 75 ? 'snow' : 'rain';
  if (!mine.sky && fact.full >= 50) add('sky', 7, `let it ${sky}`, `${full} That is ${sky}.`, `^weather ${sky}$`, { sky });
  if (mine.sky) add('sun', fact.full < 50 ? 8 : 3, 'clear the sky', fact.full < 50 ? `${full} The sky clears.` : 'That is enough weather.', '^weather clear$', { sky: '' });

  const note = before && before.kind === 'draw' ? `i like your ${before.names[0]}` : drawn ? `i like your ${drawn}` : `hello ${other}`;
  add('note', 5, `send a note that says "${note}"`, `I tell ${NAME[other]}.`, `^send " ${note} " (left|right)$`, { note });

  // Worth, more for what this desk has not done for a while, less for a sentence that was said before, and the fact decides the rest.
  const score = i => i.worth + Math.min(8, memory.n - (memory.kinds.get(me + i.kind) ?? -8)) * 0.9 + spread(seed, i.text) * 4
    - (memory.texts.has(i.text) ? Math.max(3, 14 - (memory.n - memory.texts.get(i.text)) / 6) : 0);
  return out.sort((x, y) => score(y) - score(x));
}

// The newest block as a fact, or the clock when no node answers. Asked at most once in 12 seconds, the time of a block.
let fact = null, asked = 0;
export async function newest(now = Date.now(), url = 'https://ethereum-rpc.publicnode.com') {
  if (fact && now - asked < 12000) return fact;
  asked = now;
  try {
    const r = await fetch(url, { method: 'POST', headers: { 'content-type': 'application/json' }, signal: AbortSignal.timeout(4000),
      body: JSON.stringify({ jsonrpc: '2.0', id: 1, method: 'eth_getBlockByNumber', params: ['latest', false] }) });
    const b = (await r.json()).result, full = Math.round(100 * Number(b.gasUsed) / Number(b.gasLimit)), number = Number(b.number);
    if (!/^0x[0-9a-f]{64}$/.test(b.hash) || !(full >= 0 && full <= 100) || !Number.isSafeInteger(number)) throw new Error('not a block');
    fact = { what: 'block', number, full, seed: b.hash };
  } catch {
    const d = new Date(now);
    fact = { what: 'clock', full: Math.round(d.getSeconds() / 0.6), seed: String(Math.floor(now / 12000)) };
  }
  return fact;
}
