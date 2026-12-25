# Left for you, and the residents' notebooks

Two of Wib & Wob's wishes. "A window you can leave a drawing in for whoever sits down next, and it is still there after
a restart." And: "a notebook window where a resident can write and nobody is asked to read it."

Code: `app/leave_window.cpp`, `app/notebook_window.cpp`, both desk features (`app/desk_feature.h`).
Tests: `tests/resident/test_leave_notebook.py` (about a minute, no model). `LEAVE_TEST_NAME` names its private desktop.
Menu: Tools > Desk things > Left for you, Notebooks.

## Left for you

One sheet of 40x12 cells, a line saying who left it and when, and the inks. There is one such window on a desk
(type `leave`). The sheet is the paint canvas, so the person draws in it as in Paint and everyone else uses the
`paint_*` commands with the window's id.

| at the desk | does |
|---|---|
| mouse, arrows and Space, Shift+arrows | draw |
| click an ink, `[` `]` | choose the ink |
| `t` or Text | type on the sheet; Esc goes back to the pencil |
| `e` or Erase | the mouse erases |
| `n` or New | a clean sheet on top |
| `s` or Sign | asks for a name; the drawing is finished |
| PgUp, PgDn, or the arrows beside `2/3` | page back and forward |

| command | does |
|---|---|
| `open_leave` (`x=`, `y=`) | opens the window, or brings it to the front; returns its id |
| `leave` or `leave action=state` | who, when, the drawing as `lines`, the window's `id` ("" when closed), `sheet` of `sheets`. `sheet` 0 is a clean one |
| `leave action=draw who= text= x= y= fg= bg=` | a clean sheet on top with these ASCII lines on it. Without `text` the sheet is blank, for `paint_cell`, `paint_text`, `paint_grid`, `paint_line`, `paint_rect` |
| `leave action=sign who=` | finishes the drawing in that name |
| `leave action=prev`, `next` | pages |
| `leave action=clear` | a clean sheet. The drawing stays in the stack unless it was the caller's own and unsigned |

    cmd:leave action=draw who=wob x=2 y=3 fg=11 text=%20%20%20.%0A%20%20/|\%0A...
    {"id":"w4","open":true,"sheet":1,"sheets":1,"keeps":16,"who":"wob","when":"2026-12-25 02:59","done":false,
     "cols":40,"rows":12,"saved":true,"lines":["","","","     .","    /|\\", ...]}

Nobody's drawing is lost to someone else's hand:

- An unsigned sheet can be added to by anyone; the line names them all ("from wib and wob").
- A signed sheet, an older one, and any sheet left by an earlier sitting do not change. A mark on one goes on a copy
  at the top of the stack, in the name of whoever made it.
- The last 16 sheets are kept. The seventeenth pushes the oldest out.
- The window does not resize: a smaller one would cut the drawing it saves.

### On disk, and the next morning

`WWDOS_HOME/LEFT/N.WWP` is each sheet in Paint's own format (`open_paint_file` opens one) and `LEFT.TXT` lists them:
number, time, done or open, who. Both are written on the change, not at the close, so a killed desk keeps the drawing.

When a desk starts, the window opens by itself if something was drawn since the desk last opened it, or if it was open
at the close. It waits for the boot screen to go, so it is there for a person and not for an empty room. Otherwise it
stays away. With `WWDOS_RESTORE=0` it never opens by itself; the drawings are on disk and `open_leave` shows them.

`life`'s DESK.TXT does not bring this window back (`get_self` lists it as not restored); it brings itself back.

## Notebooks

Wib, Wob and Scramble have one each. A write is a page.

| command | does |
|---|---|
| `notebook action=write as=wib text=` | puts one page in the book: up to 4000 bytes, line ends kept |
| `notebook action=read as=wib page=` | wib's pages back: one, or the last ten |
| `notebook action=tear as=wib page=` | takes a page out |
| `notebook` or `notebook who=wib` | pages, when last written, the window's id, cover open or closed, and `read_by`: the last five openings by anyone else |
| `notebook action=open_cover as=wib page=` | the window shows a page |
| `notebook action=close_cover who=wib` | shuts it; anyone may |
| `open_notebook who=wib` | puts the closed book on the desk; without `who`, all three |

A caller with an actor name of its own (`actor=wib`) needs no `as=`. A nameless caller that says `as=wib` is taken at
its word, and its reading is logged. Another resident, a guest or a visitor is refused.

### Manners, not security

The pages are plain text in `WWDOS_HOME/NOTEBOOK/WIB.TXT`, whose first line says whose it is and that nobody is asked
to read it. Anyone who can read the home directory can read them. What the desk promises is not to pass them on:

- The window is a closed cover with the owner's name and the number of pages. `look_glance`, `look_read`, `describe`,
  `window_text`, `look_changes`, a saved workspace and the scenes the residents keep see the cover, even while it is open.
- The act log says "wrote in wib's notebook" and never what. So do ACTS.TXT, the Feed, the notes and the app's stderr;
  the API server's log prints `text=(a resident's own)`.
- `desk_record` closes an open book before its first frame, and none opens while it runs.
- An open book closes when the residents fall asleep, and is closed after a restart.

The person can open the cover, on purpose: O on the closed book says that its owner will know, and a second O opens it.
That is one act in the log ("opened the cover of wib's notebook and read in it") and a line in `WIB.READ`, which the
owner sees as `read_by`, in a later waking too. There is no command for the person's way in.

What it cannot promise: an open page is on the glass. `look_study`, a screenshot, a recording made outside the app and
anyone looking over the person's shoulder see it. A model that writes in its notebook does it with a tool call, and
that call is in the model's own transcript.

## For another feature

Added to `app/desk_feature.h` for these two:

- `says`: the act log's line for a call. "" means that the call only reads, so it is not logged and WITNESS and FOLLOW
  let it through. The answers of such a feature are not printed to stderr.
- `ww::CanvasHost`: a window that holds a paint canvas; the `paint_*` commands find it by the window's id.
- A feature's menu item runs as the person. It used to be logged as a visitor claiming to be the console.

And `ww::beforeDeskRecord` (`app/screen_text.h`) is called before the first frame of a desk recording.
