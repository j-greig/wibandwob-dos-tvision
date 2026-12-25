# Rooms: one Gap for desks in different browsers

`embed/gap.html?room=ws://127.0.0.1:1999/parties/gap/NAME` puts your desk in a room with everybody else who opened that address.
`embed/gap/room.js` is the room (no transport in it), `partykit/src/gap.ts` runs it on a server, `together()` in `embed/gap/page.js`
is the visitor's side. The ledger inside is the same one a single page uses (`embed/gap/ledger.js`).
Try it: `npm ci --prefix partykit`, `cd partykit && npx partykit dev --port 1999`, and serve the repo with any web server.

## Protocol (JSON, one message a frame)

| message | |
|---|---|
| **to the room** | |
| `hello {desk:1}` | this visitor has a desk that can be asked things |
| `back {name, key}` | I was here under that name; once a connection, answered with another `you` |
| `answer {n, text}` | the answer to question `n`; one for each question, others count as noise |
| `cursor {x, y}` | 0 to 1 of the page |
| `claim {id}` | take a thing from the shelf to my desk |
| **from the room** | |
| `you {name, key}` | the made-up name, and the secret that gives it back later |
| `run {n, name, args}` | a `gap_` command; the page refuses any other |
| `view {...}`, `here {who}` | where everything is; who is here |
| `cursor {who, x, y}`, `bye {who}` | |
| `full`, `moved` | no place left; the same visitor came in again in another tab |

A dropped page tries again after 1, 2, 4 up to 30 s and sends `back`. Its key is in `sessionStorage`, so a reload comes back too.
Under a new name the page first sends its desk `gap_leave`, so what is on it is written down again.

## Limits
- 60 visitors, 12 of them with a desk; the others watch. 24 places in the row, those who left a moment ago included.
- A message: 32768 characters. 40 a second are read, 400 in a second end the connection. Asked-for answers are not counted.
- A guest's desk sends seeds, rain and beats: no words, names or drawings. 12 things out at once, 8 shared values.
- A desk has 4 s to answer. It is asked in a lane of its own, so a silent one holds up nobody.
- A cursor is passed on every 60 ms at most, and every 10 ms times the visitors in a crowd. It goes after 15 s without a move.
- A room has no password: whoever knows its address can come in. A desk can keep or use up what landed on it, as its owner can.

## What is kept
One stored value, `room`: the ledger (200 things, 60 receipts, 32 values at most), the names and keys of desks, and the count that
keeps a name from being given twice. The worst case is 93 KB of the 128 KB a value may have (`tests/gap/room.test.mjs`).
Cursors are not kept, and no address, account or typed text is asked for. A visitor who left has 60 s to come back; then their
things go to the shelf. The shelf keeps 40, and the oldest goes: the one place where a thing ends without anybody using it up.

## Putting it on a server

PartyKit's hosted platform shut down on 23 October 2026, and `npx partykit deploy` stopped the same day, also for your own Cloudflare
account ([their notice](https://docs.partykit.io/guides/migrate-to-partyserver/), read 25 December 2026). `partykit dev` still works
here. So `gap.ts` must first move to PartyServer: the class extends `Server`, `room.storage` becomes `ctx.storage`, `onMessage` takes
its arguments the other way round, and a `wrangler.jsonc` binds it as `Gap`. That is not done. After it, in `partykit/`: `npx wrangler deploy`

## What it might cost (Cloudflare's price page of 23 December 2026; the sums are ours, nothing was measured there)

- Time: a room is billed while anybody is in it, 0.128 GB-s a second. The free plan's 13,000 GB-s a day is 28 room-hours. The paid
  plan ($5 a month) has 400,000 a month, 868 room-hours, then $12.50 a million. An empty room stops its timer.
- Messages in, 20 to a request: a desk answers twice a second, 360 requests an hour; a mouse that never rests is 1,800 an hour. Free:
  100,000 a day, about 23 hours of twelve desks. Paid: a million a month, then $0.15 a million. Messages out are free.
- Writes: one row for each half second in which something changed, 7,200 an hour at most. Free: 100,000 a day.
- Connections: PartyKit's guide gives 100 a room without hibernation; ours stops at 60.

Tests: `node --test tests/gap/room.test.mjs` (8 s), `node tests/gap/room_browsers.mjs` (45 s, real server and browsers).
