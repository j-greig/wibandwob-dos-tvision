/* Who lives on the desks of the example page, by rule and without a model (docs/crossings.md § Who drives).
 * Wib: "we send wob weather. rain, mostly, and half-finished drawings with a corner missing."
 * Wob: "We label the rain, finish the corner, and send it back with a note. Wib rains on the note."
 * A life is step(run, things, others): run a command on its own desk; things that lie there now; the other desks with an open door. */

const FRAME = ['.------.', '|  \\/  |', '|  /\\  |', "'------'"];
const HALF = ['.------.', '|  \\/  |', '|  /\\', "'---"].join('\n');
const pick = list => list[Math.floor(Math.random() * list.length)];
const made = async (run, args) => JSON.parse(await run('thing_make', args)).id;
const clock = () => new Date().toTimeString().slice(0, 5);

// Sent once it lies: a thing is seen where it was made before it goes.
function posts() {
  const waiting = new Map();
  return {
    later: (id, to) => waiting.set(id, to),
    go: async (run, things, others) => {
      for (const t of things) if (waiting.has(t.id) && t.mode === 'lying') {
        const to = waiting.get(t.id);
        if (others.length && !others.includes(to)) continue;          // the door is shut: it stays till it opens
        if ((await run('thing_send', { id: t.id, to })).startsWith('{')) waiting.delete(t.id);
      }
    }
  };
}

export function wib() {
  const out = posts(), rained = new Set();
  let n = 0;
  return async (run, things, others) => {
    await out.go(run, things, others);
    const note = things.find(t => t.kind === 'note' && t.by === 'wob' && t.mode === 'lying' && !rained.has(t.id));
    if (note) { rained.add(note.id); await run('thing_make', { kind: 'rain', by: 'wib', x: note.x, y: 0 }); return; }
    if (!others.length || things.length > 9 || n++ % 9) return;
    const wob = others.includes('wob') ? 'wob' : pick(others), turn = Math.floor(n / 9) % 3;
    if (turn === 0) out.later(await made(run, { kind: 'seed', by: 'wib', x: 6 + Math.floor(Math.random() * 40) }), pick(others));
    else if (turn === 1) out.later(await made(run, { kind: 'drawing', by: 'wib', name: 'half a drawing', text: HALF, fg: 13 }), wob);
    else out.later(await made(run, { kind: 'rain', by: 'wib', text: "~~~~~\n' ' '" }), wob);
  };
}

export function wob() {
  const out = posts(), seen = new Set();
  let drops = 0;
  return async (run, things, others, receipts) => {
    await out.go(run, things, others);
    const half = things.find(t => t.kind === 'drawing' && t.name === 'half a drawing' && t.mode === 'lying');
    if (half) {
      await run('thing_mend', { id: half.id, text: FRAME.join('\n'), name: 'drawing, corner finished' });
      out.later(half.id, 'wib');
      return;
    }
    const rain = receipts.find(r => r.to === 'wob' && r.name === 'rain' && !seen.has(r.id + r.hop));
    if (rain) {
      seen.add(rain.id + rain.hop);
      out.later(await made(run, { kind: 'note', by: 'wob', name: 'label', text: `rain no. ${++drops}, received ${clock()}`, fg: 15 }), 'wib');
    }
  };
}

// Niff hums when something lands, and keeps nothing waiting.
export function niff() {
  let last = 0;
  return async (run, things, others, receipts) => {
    const n = receipts.filter(r => r.to === 'niff').at(-1);
    if (n && n.n > last) { last = n.n; await run('gap_sign', { kind: 'hum', about: n.name }); }
  };
}

export const LIVES = { wib, wob, niff };
