# Eight upgrades

Started 26 December 2026 (UTC). James asked for eight upgrades, built overnight with nobody to ask. This page is the
brief that was worked from, the plan, and an honest list of what is done, partly done and parked.

## What was asked

> yes to a plan for 1,2,3,4,5,6,7,8 and build it overnight with max autonomy and no human input [...] only skip items
> after first trying a different approach and if all else fails moving them to a parking list so we know clearly which
> tasks in your plan done (ticked off as such) or deferred and 10x this prompt before you start and ensure our codebase
> is DRY and clear as you go

## The brief, ten times over

Make WibWob-DOS a desk that can understand a sentence, remember what happened, talk to the next desk, and carry on
working while its person is asleep. Each upgrade is one new noun on the desk, and the nouns work on each other: a sentence
makes an **app**, an app is a file, **find** finds it, a **letter** carries it to another desk, the **tape** has the
moment it was made, the **night shift** builds the next one, a **visitor** with the right badge may do any of it, and a
**token** remembers how many times it happened.

Rules the work is held to:

1. **It runs.** Done means a test drives the real desk (or a real browser, or a real chain on this machine) and passes.
2. **One of each.** One language of commands, one list of who may do what, one wire format, one file writer. A new
   feature is one `.cpp` on `app/desk_feature.h`, not an edit in five places.
3. **What arrives is data.** An app from another desk, a tape, a post, a visitor's words: none is ever run as a command
   until the person at the desk opens it, and then only inside what it said it would do.
4. **No key, no network, no model** is the normal case. A bigger model, when there is one, makes it better, not possible.
5. **Nothing is lost.** Tidying moves, never deletes. A fork opens beside the present, it does not replace the past.
6. **Quiet.** Everything new is still when nobody uses it.
7. **It looks like 1988** and says things the way a person would.

What each kind of person would ask, and the answer the build must have:

- *Someone at the desk:* what do I type? A sentence, in one box.
- *An engineer:* can I reproduce the bug? Send me the tape.
- *A security reviewer:* what can a stranger's app or token do? Only what is on its label; read `docs/agent-api.md`.
- *An outside agent:* where is the spec? `GET /v1`.
- *A collector:* is it true without your server? Yes: the state is a few bytes any node can give.
- *Wob:* what did it do in the night? It wrote it down.
- *Wib:* can i send the snake to wob's desk? yes.

## The plan

| | upgrade | the thing on the desk | where | proof |
|---|---|---|---|---|
| 1 | On-device agent in every build | `ask`: a sentence becomes a program becomes windows | `app/nano/`, `tools/local_agent/nano/` | same answers as the Python original; goals on a live desk; browser and PDF builds |
| 2 | Desk-to-desk protocol | `desk_link`: an address, a join link, cursors, letters | `embed/gap/wire.js`, `tools/gap/`, `partykit/` | two terminal desks and a browser over a socket |
| 3 | A window from a sentence | `new_app`, `.app` files | `app/desk_app*.cpp` | make, use, save, send, reopen |
| 4 | Recording and replay | `tape`, a window with a scrubber | `app/tape*.cpp`, `tools/tape.py` | replay on a clean desk gives the same screen |
| 5 | Overnight jobs | `night`, a changelog window at the next start | `app/night_shift.cpp` | a job due while the desk runs, or while it was off |
| 6 | Search-first storage | `find`, one box; `tidy` | `app/finder*.cpp` | plain-language questions with known answers |
| 7 | Public agent API | tokens, scopes, limits, a log | `tools/api_server/visitors.py`, `docs/agent-api.md` | each scope tried against each act |
| 8 | State from outside (James, 26 Dec: make it better for the codebase) | a desk that changes when a neighbour, a clock or a chain does | `embed/gap/wire.js` sources, `contracts/` | one adapter each for the invented chain and a real node, the same tests for both; a local chain, nothing deployed |

Order: 1 starts first because training takes hours by itself; then 4, 3, 6, 2, 7, 5, 8, then 1 again.

Item 8 is not a chain feature. A desk reads small events from a *source*, in the message format of item 2, and never
learns what a blockchain is: a neighbour desk, a node, a clock and a tape are all sources. The contract holds a few
bytes a token and says one event; what the bytes mean is one table that the contract's tests and the desk both read.

James, 26 Dec, on item 8: the wib&wob project made a set of twelve with Scramble in the rooms of a house, and what is
built here might help if they become tokens. So the case it is tested with is twelve rooms in a row and one cat: she is
in one room at a time, every room agrees which, and a room keeps a few bytes of its own. The rooms in the tests are
invented; the set's own art and order are wib&wob's.

## Done

| | what there is now | show it with | tests that pass |
|---|---|---|---|
| 1 | a sentence in F9 is done by the desk, in the terminal, the page and the PDF, with a 600 KB model inside (`docs/ask.md`) | F9, *open a cube on the left and a torus on the right*, Enter | `tests/resident/test_ask.py`, `tests/web/ask.mjs` |
| 2 | one message format for everything between desks; a link that brings friends' desks together, in browsers and terminals; notes, apps and hands cross (`docs/rooms-gap.md`) | two terminals: `node tools/gap/join.mjs new HOST` in one, the link it prints in the other, then carry a note over the edge | `tests/gap/room.test.mjs`, `join.py`, `live.py`, `room_browsers.mjs` |
| 3 | an app from a sentence, kept as a small file that says what it may do (`docs/desk-apps.md`) | `new_app about="a timer for tea, 4 minutes"` | `tests/resident/test_desk_app.py` |
| 4 | tapes: a desk recorded with who did what, watched on a scrubber, and gone on from at any second (`docs/tape.md`) | Tools > Desk things > Record, then Tapes; Space, arrows, F to go on from there | `tests/resident/test_tape.py` |
| 5 | jobs at night, your own check among them, and a changelog when you come back (`docs/night-shift.md`) | `open_night`, A, *a game about a moth*; `night action=now` does the night at once | `tests/resident/test_night_shift.py` |
| 6 | F9 finds anything in plain words; `tidy` puts old things away and never deletes (`docs/find.md`) | F9, *the list with the snail* | `tests/resident/test_find.py` |
| 7 | a door for other people's agents: passes with leave to look, note, use the desk or make sound, limits, a log, HTTP and MCP (`docs/agent-api.md`) | `python tools/api_server/visitors.py pass new kim --may look,note`, then `serve` | `tests/api/test_visitors.py` |
| 8 | a desk that hears of what happens elsewhere, and a house of twelve rooms with one cat in it (`docs/sources.md`, `docs/house.md`) | see To film, below | `contracts/` `npm test`, `tests/gap/sources.test.mjs`, `house.py` |

Along the way: one dispatcher for every command line; one table of what a command reaches; `send_text` now writes in the window it is told to (it wrote in
the front one whatever `id=` said); no two items of Desk things have one letter.

## To film

Start the desk with `WWDOS_BOOT=0 WWDOS_SLEEP_MS=0 WWDOS_WARM=0`, so nothing opens by itself. Tried at 80x50 (one portrait screen) and 192x54 (16:9).
`SOCKET` is the desk's own, `/tmp/wibwob_NAME.sock`; a command goes to it with `tools/api_server` or any script that writes a line.

- **Ask**: F9, type *open a cube on the left and a torus on the right*, Enter. The best single shot: a sentence, then the desk does it.
- **App**: `new_app about="a timer for tea, 4 minutes"`. Press Y or N on the line at the bottom, which asks if it may make a sound.
- **Tape**: `tape action=start called=show`, do things, `tape action=stop`, `open_tape called=show`, Space. F goes on from that second.
- **Night**: `open_night`, A, an idea, Enter, then `night action=now`.
- **House, all lit**, a day in 24 minutes:

      node tools/gap/source.mjs --house invented --start 1766700000 --once SOCKET
      open_house
      house_clock at=1766745000 pace=60

  To film the twelve being lit one after another, set `at=1766700000 pace=600`: a room every six seconds. `across=12` makes a street. `house_radio on=1` for the tune.
- **Two desks**: `node tools/gap/join.mjs new HOST` in one, the link in the other, then `thing_make kind=seed` and `thing_send to=right`.
- **To a file**: `desk_record` (`app/README.md`), or a tape, which is an asciinema cast.

## Parked

Tried another way first where there was one. None of these stops the rest from working.

| | why | what it would take |
|---|---|---|
| rooms on the internet (2) | the port to Cloudflare's own library is written and runs here with `wrangler dev`; putting it up needs James's account | `npx wrangler deploy` in `partykit/`, and a rule for what strangers may send |
| `tools/room`, the older shared desk, on the new message format (2) | it copies whole desks by polling, which is another job than carrying things; joining the two would break it for no gain | retire it when the Gap does all it is used for |
| a contract on a real chain (8) | not audited, and a mint is James's to start | an audit, a testnet, the art and the order from Wib and Wob |
| a model that holds a conversation (1) | 600 KB knows how to do things, not how to talk; a larger one would not fit in the page | the chat window, when there is a key |
| training on a larger machine (1) | it would spend money | the command is in `tools/local_agent/nano/README.md`; twice the width took 33 minutes on a rented card in December |
| a Mac build, sound by ear, a real phone, Safari | none of them is in this container | one pass by hand, `docs/upgrades.md` as the list |
