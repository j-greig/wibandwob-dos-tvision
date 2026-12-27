# Niff's garden, and a door

Two of Wib & Wob's wishes. "Niff in a garden window: one sprout, very slow, only hums. nothing to win." And: "a door:
a window that opens onto another place in the castle, with that room and its sound behind it."

Code: `app/garden.cpp`, `app/door_window.cpp`, `app/sound/soft.cpp` (quiet sounds with no instrument window),
`app/row_view.h`, the places in `places/`. Tests: `tests/resident/test_garden_door.py` (under two minutes, no model);
`GARDEN_TEST_NAME` names its private desktop. Menu: Tools > Desk things > Niff's garden, A door.

## The garden

    ╔═[■]══════ Niff's garden ═══════[↑]═╗
    ║                                    ║
    ║                                    ║
    ║                                    ║
    ║                                    ║
    ║              ~                     ║
    ║              ~                     ║
    ║                                    ║
    ║    ₍ᐢ..ᐢ₎              )           ║
    ║   ^^^^^^^^             ,           ║
    ║.        .  ·   · .    ,  , ..    ··║
    ║      .   ,    ,  ··,             . ║
    ║.  ,   . ,  .,         ·      .   · ║
    ║             one sprout             ║
    └─══════════════════════════════════─┘

(`tmux capture-pane -p -N`, on a test's fast clock, a moment after a hum.)

The garden is a date: the moment its soil was dug, which is the first time anybody opened it. It is kept in
`WWDOS_HOME/GARDEN.TXT`, and what stands there is worked out from the wall clock whenever somebody looks, so it goes on
while the desk is off.

- For two and a half days the report is "nothing yet".
- Then there is one sprout, one character tall. Every three days it is one character taller, up to seven. There is
  never a second one, and it has no flower.
- Nothing makes it faster: no key, no command, no rain. The window takes no input.
- Niff hums three to five soft notes within a minute of the garden being opened, then every four to nine minutes, and
  a `~` or two goes up. Not while the residents sleep, and not when no window shows the garden.
- When the desk's weather (`docs/desk-weather.md`) rains or drizzles on a window that shows the garden, the state tells
  it: "it rained on the garden 4 minutes ago". Snow is not told.

Niff is `modules/wibwob-2026/primers/being-niff-small.txt`, whole. The test compares them.

| command | does |
|---|---|
| `open_garden` (`x= y= w= h=`) | opens the window, or brings it to the front: there is one garden. Returns its id, and `already_open` when it was open: then it stays where it was |
| `garden action=state` | the report, and changes nothing; it is not logged as an act |

    cmd:garden
    {"ok":true,"id":"w1","report":"nothing yet","says":"nothing yet; Niff hummed 2 minutes ago","dug":true,"age":"5 hours",
     "age_s":18204,"sprouts":0,"height":0,"hummed_s_ago":131,"hums":3,"rained_s_ago":null,"saved":true}

`dug` is false until somebody has opened the garden, and then `age_s` is 0. `hums` counts since the desk started. A
wall clock set back before the digging shows a garden of age 0 until the clock catches up.

`WWDOS_GARDEN_SCALE=86400` makes a day pass in a second. It is for tests: the file keeps the real date.

## The door

Closed, it is a door with a nameplate:

    ╔═[■]═════════════════ a door ═════════════════[↑]═╗
    ║                ╔════════════════╗                ║
    ║                ║                ║                ║
    ║                ║ ┌────────────┐ ║                ║
    ║                ║ │ the castle │ ║                ║
    ║                ║ └────────────┘ ║                ║
    ║                ║                ║                ║
    ║                ║                ║                ║
    ║                ║                ║                ║
    ║                ║                ║                ║
    ║                ║              o ║                ║
    ║                ║                ║                ║
    ║                ║                ║                ║
    ║                ║                ║                ║
    ║                ║                ║                ║
    ║                ║                ║                ║
    ║────────────────╨────────────────╨────────────────║
    ║        Enter opens it   ← → another door         ║
    └─════════════════════════════════════════════════─┘

Enter, Space or a click opens and closes it; the arrow keys turn it onto the next place. (The first click on a door
behind another window only brings it to the front.) Open, the place is behind it, with its sound:

    ╔═[■]═══════════════ the castle ═══════════════[↑]═╗
    ║                               |  :||             ║
    ║                               |. :||             ║
    ║             *                 |: :||             ║
    ║        *   /|\                |, :||             ║
    ║       /|\ //|\\    _ _ ___ ___|   ||__ ___       ║
    ║      //|\\//|\\\   |;|_|;|_|;||. :||;|_|;|       ║
    ║     ///|\\\|||\   ╱           |:  ||    ╱        ║
    ║      /|||\/|||\  ╱   ◕‿◕‿◕༽⊃  |___|/   ╱ |       ║
    ║      /|||\ ||| _╱_ ___ ___ ___ ___ ___╱  |       ║
    ║     //|||\\||| |;|_|;|_|;|_|;|_|;|_|;|   |       ║
    ║      /|||\/|||\|                     |   |       ║
    ║     //|||\\|||\|   ╭─╮  ╭╮ ╭╮   ╭╮   |   |       ║
    ║      /|||\/|||\|   ╰╮╰╮╭╯╰─╯╰╮ ╭╯╰╮  |   |       ║
    ║     //|||\\|||\|    ╰╮╰╯   ╭─╯╭╯  │  |   |       ║
    ║                                                  ║
    ║  The west tower, cut open, and the trees beside  ║
    ║          it. There is wind at the top.           ║
    └─════════════════════════════════════════════════─┘

A picture larger than the doorway is looked over slowly, up and down, a cell each 700 ms; a bigger window shows more
of it. The sound stops when the door or its window closes. There can be several doors.

| command | does |
|---|---|
| `open_door` (`place= open=1 x= y= w= h=`) | hangs a door, closed unless `open=1`; the castle when no place is named. Returns its id |
| `door action=state` | which place, open or closed; when it is open also `picture` (all of it, with its moving marks where they are), `sounds`, `art`, and for the garden the garden's state |
| `door action=open`, `close` | the front door, or `id=`. `open` hangs one when there is none, and takes `place=` |
| `door action=to place=` | the door leads there now; it stays open or closed as it was |
| `door action=list` | the places: name, line, sounds, art |

A resident sees with `door` (or `window_text`, which has the whole picture too) and hears with `hear`:

    exec_command name=hear window=w2 seconds=10
    ... {"source":"synth","window":"w2","voice":"fm","note":"G-2","patch":"frogs","dur_ms":260,"level":0.17,"who":"the grate"}

`patch` is what is sounding, in the place's own word, and `who` is the place (in the garden, `niff`).

The window type is `castle_door`: `door` was already the slug of the residents' list of who came in.

## The places

| place | picture | sound |
|---|---|---|
| `castle` | `place-castle-west-tower-cutaway.txt` | wind, and the walls |
| `courtyard` | a plain room; the warm spot crosses it from six to eighteen o'clock by this machine's clock, and is not there at night | air |
| `garden` | the garden itself, as the garden window shows it | Niff |
| `gate` | the doorway of the Gate of New Alexandria, from the disk (`tools/door/disks/GATE/GAME.JSON`) | wind, a lamp |
| `grate` | a plain room with a grate; a drop falls and sounds as it lands | the drip, the frogs |
| `library` | `place-iso-library-arch.txt` | a hush, a page |

    ╔═[■]═════════════ the courtyard ══════════════[↑]═╗
    ║                                                  ║
    ║     ┌─────────── the courtyard ────────────┐     ║
    ║     │                                      │     ║
    ║     │                                      │     ║
    ║     │                                      │     ║
    ║     │                                      │     ║
    ║     │                                      │     ║
    ║     │                                      │     ║
    ║     │                                      │     ║
    ║     │                                      │     ║
    ║     │            ░░░░░░                    │     ║
    ║     │                                      │     ║
    ║     │                                      │     ║
    ║     └──────────────────────────────────────┘     ║
    ║                                                  ║
    ║                                                  ║
    ║        The warm spot moves with the sun.         ║
    └─════════════════════════════════════════════════─┘

Pictures are copied whole from art this repository has, and `art:` names the file. Where there is none, the place is a
plain box with its name. The frogs have no drawing here, so they are heard and not seen.

A place is a file, `places/<place>.place`, read when a door is hung on it. To add one, add a file:

    ; a comment
    name: the grate
    says: This is where the frogs croak.
    art: modules/wibwob-2026/primers/x.txt
    move: ' from=19,1 to=19,8 over=1200 every=6400
    sound: frogs croak G-2,A-2 every=2600-9000 first=0 for=260 vel=30
    ---
    the picture, to the end of the file

- `move` is a mark that crosses the picture from one cell to another in `over` milliseconds, again every `every`;
  `over=day` takes it from six to eighteen o'clock.
- `sound` is a word for `hear`, a patch (`air`, `drone`, `hum`, `drop`, `croak`, or one of the synth's), the notes it
  picks from, the milliseconds between them, before the first (`first`, optional) and the length and loudness (`vel`,
  at most 60). The first `sound` line begins as the door opens.
- `live: garden` shows the garden and takes no picture.

A line that is not understood is an error that names it; `door action=list` shows it beside the place.
`WWDOS_DOOR_HOUR=12` holds the hour for tests and pictures.

`life`'s DESK.TXT does not bring either window back after a restart. The garden is on disk; open it again.
