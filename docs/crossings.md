# The Gap: things that cross between windows, desks and pages

A thing (a seed, rain, a note, a drawing, a beat, Scramble) is in exactly one place: on a desk, in the gap between desks, or on
the lost property shelf. One ledger says which. A desk that was reloaded gets its things back; a thing that is somewhere else
according to the ledger is taken off. What arrives is data and is never run as a command. A shut door is respected.

Try it: `python3 -m http.server` in the repository, then `/embed/demos.html`.

## On one desk (`app/crossing.cpp`)

| command | what |
|---|---|
| `thing_make kind=seed\|rain\|note\|drawing\|beat\|app` | it falls and lands on a window or the bare desk (`text= name= value= x= y= fg=`; a drawing's cells take colours of their own with `ink= paper=`, `docs/desk-sprites.md`) |
| `thing_send id= to=left\|right\|<desk>\|<window>` | over the edge, to a desk by name, or a jump into another window |
| `things`, `thing_mend`, `thing_open`, `thing_drop` | list, change a drawing, take the app off a disk, take one away |
| `share key= value=`, `wire` | a value every desk knows; a wire says what a value does here (`tempo` sets the TR-808 and the tracker) |
| `gap_door open=0\|1` | shut or open this desk to things from outside (`WWDOS_GAP_DOOR=shut` starts it shut); `stop=<column>` is where arrivals rest, `pace=<ms>` the time a thing takes over a cell |
| `open_colour_film path=`, `film_play id=` | a text film in colour (SGR codes, frames between lines of `----`, `FPS=n` first), and a part of it: `first= last= loop=` |

A window decides what a landing means: a seed grows by what it stands on, a beat sets the drum machine. The other `gap_` commands are
the ledger's side: a page or server that links desks calls them, nobody else needs to.

## How a move works (`embed/gap/ledger.js`, `gap.js`)

Each move has a hop number. The sender keeps the thing, unseen, until the other desk has signed; taking the same hop twice
changes nothing. If the door is shut the thing waits on the bench, then walks home; refused at both doors, it goes to the shelf. Each
round asks every desk what it has and puts right what differs. Any number of desks: the row is the order they were added in.
Scramble goes to the warmest open desk. There is one of her.

## Where desks meet

| where | what links them |
|---|---|
| one page | `embed/gap.html`, `embed/gap/page.js`; a list picks what each desk shows |
| a map | `embed/gap-map.html`; things follow the lines (`embed/mindmap.md`) |
| terminals on one machine | `node tools/gap/hub.mjs wib=/tmp/a.sock wob=/tmp/b.sock ... [--board]` |
| different browsers and terminals | a room with a link to send: `docs/rooms-gap.md` (not deployed) |
| tokens | signs worked out from the public log (`docs/chain-signs.md`) |

The message board (`docs/board.md`) crosses the same way, but a post is copied, not moved.

## The list of desks (`?desks=FILE.json`, example `embed/gap/example/desks.json`)

`{name, label, show: [{file, title, x, y, w, h}], boot: {commands, files}, life}` is a desk. A `.png` or `.jpg` opens as a picture
in cells, a `.txt` as text, or as a film when lines of `----` part its frames. `{beside: FILE, label, poster}` stands next to the desks,
in its place in the list: a film page, an mp4, a picture. Text films have no colour, and casts do not play in the browser build.
`?lives=0` stops Wib, Wob and Niff from sending things.

## Tests

`node --test tests/gap/*.test.mjs` (rules, hostile visitors, chain), `python3 tests/gap/live.py` (real desks, `WWDOS_BIN`),
`node tests/gap/page.mjs`, `map.mjs`, `chain_page.mjs`, `room_browsers.mjs` (real browsers). Each is under 90 s.

The desktop the pages use is a built copy, `embed/desk/wwdos-webgl.html`: after a change to the app, run `kernel/build-web.sh` and copy
`dist-web/wwdos-webgl.html` there.
