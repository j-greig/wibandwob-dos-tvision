# Rooms: one Gap for desks in different browsers

A room is an address. Whoever opens it brings a desk, in a browser or in a terminal, and things, cursors and shared values go between.

```
 browser ─ WebSocket ─┐
 terminal ─ join.mjs ─┼─▶  room.js, one ledger   (a Cloudflare worker, or the page itself for the desks in its frames)
 frame ─ MessagePort ─┘
```

## Going in

| | |
|---|---|
| a new room for friends | `gap.html?desks=1&room=new&at=HOST`, or `node tools/gap/join.mjs new HOST --page URL`; both show the link to send |
| from a terminal | `node tools/gap/join.mjs LINK --desk /tmp/wibwob_1.sock --name wib` |
| from a browser | open the link; `&as=wib` asks for a name |
| a page as the room | `host(new Room({friends: true}))` from `wire.js`, and frames with `src="gap.html?desks=1&room=parent"` |

An address is `wss://HOST/parties/gap/ROOM`; `ROOM@HOST` is short for it. A room whose name is `friends-` and twenty random letters is
a **friends' room**: the link is the key. Only there may a desk send words, drawings and apps, and a visitor choose a name.

Try it here: `npm ci --prefix partykit && npm run dev --prefix partykit` (port 1999), and serve the repo with any web server.

## Files

`embed/gap/wire.js` has every message, the check of one, and the addresses. `room.js` is the room (no transport in it), `visitor.js` a
desk's side of it, for the page (`page.js`) and the terminal (`tools/gap/join.mjs`). `hands.js` is cursors for terminals.
`partykit/src/gap.ts` runs a room on a server. The ledger inside is the one a single page uses (`ledger.js`).

## Messages (JSON, one a frame): `MESSAGES` in `wire.js` is the list

A visitor says `hello`, `back`, `call`, `answer`, `claim` and `cursor`; a room says `you`, `run`, `view`, `here`, `bye`, `cursor`, `event`, `full`
and `moved`. What is not in the list, or lacks a field, is dropped. A desk runs only `gap_` commands for a room.

A dropped desk tries again after 1, 2, 4 up to 30 s and sends `back` with its name and key, so it is the same visitor for a minute.
Under a new name it first gets `gap_leave`, so what is on it is written down again.

**Hands.** A cursor is a place on a desk (`on`, 0 to 1 across and down), or on the page where there is none. Every page puts it over that
desk in its own layout. In a terminal it is an arrow with a name; the mouse held at the edge of one screen shows just inside the next.

**Apps** cross as a disk `[=]`: `thing_make kind=app called=NAME to=DESK`. Nothing opens by itself. A double click, or `thing_open`, puts it on
the shelf and opens it, and it asks before it is heard or leaves words, as every app from elsewhere does. 8,000 letters at most.

## Limits
- 60 visitors, 12 of them with a desk; the others watch. 24 places in the row, those who left a moment ago included.
- A message: 32768 characters. 40 a second are read, 400 in a second end the connection. Asked-for answers are not counted.
- Outside a friends' room a desk sends seeds, rain and beats: no words, names, drawings or apps. 12 things out at once, 8 shared values.
- A desk has 4 s to answer. It is asked in a lane of its own, so a silent one holds up nobody.
- A cursor is passed on every 60 ms at most, and every 10 ms times the visitors in a crowd. It goes after 15 s without a move.
- A room has no password: whoever knows its address can come in, and nobody can guess a friends' room. A desk can keep or use up what landed on it, as its owner can.

## What is kept
One stored value, `room`: the ledger (200 things, 60 receipts, 32 values at most), the names and keys of desks, and the count that
keeps a name from being given twice. The worst case is 93 KB, and 96 KB more for the twelve apps a friends' room carries; a value may be 2 MB (SQLite storage).
Cursors are not kept, and no address, account or typed text is asked for. A visitor who left has 60 s to come back; then their
things go to the shelf. The shelf keeps 40, and the oldest goes: the one place where a thing ends without anybody using it up.

## Putting it on a server

`partykit/` is a Cloudflare worker with PartyServer (PartyKit's own hosting ended on 23 October 2026). `npm run check` there builds it
without sending it anywhere. **It is not deployed.** To do it, in `partykit/`: `npx wrangler login`, then `npx wrangler deploy`. The same worker
runs the older rooms of `tools/room/` at `/party/ROOM`; those copy one layout to several terminals and have messages of their own.

## What it might cost (Cloudflare's price page of 23 December 2026; the sums are ours, nothing was measured there)

- Time: a room is billed while anybody is in it, 0.128 GB-s a second. The free plan's 13,000 GB-s a day is 28 room-hours. The paid
  plan ($5 a month) has 400,000 a month, 868 room-hours, then $12.50 a million. An empty room stops its timer.
- Messages in, 20 to a request: a desk answers twice a second, 360 requests an hour; a mouse that never rests is 1,800 an hour. Free:
  100,000 a day, about 23 hours of twelve desks. Paid: a million a month, then $0.15 a million. Messages out are free.
- Writes: one row for each half second in which something changed, 7,200 an hour at most. Free: 100,000 a day.
- Connections: PartyKit's guide gives 100 a room without hibernation; ours stops at 60.

Tests: `node --test tests/gap/room.test.mjs` (8 s), `node tests/gap/room_browsers.mjs` (45 s, real server and browsers),
`python3 tests/gap/join.py` (30 s, real server and two terminals).
