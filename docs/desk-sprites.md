# Desk sprites

To script windows, figures, speech, pans and pushes in one text file, use a story: `docs/desk-stories.md`.

Text figures that move over the desk and between windows. Source: `app/desk_sprites.cpp`. Python helper:
`tools/desk_actors.py`. Test: `tests/resident/test_desk_sprites.py`.

## Model

A sprite is rows of text at a position. A space in the text is transparent.

- Bound (`win=<id>`): x,y are cells inside that window's frame (0,0 is the first cell inside the frame).
  The sprite moves with the window and with the pan.
- Unbound (`win=` empty): x,y are pan world cells.
- On another sprite (`on=<name>`; a pointer is a sprite with its own name, `pointer`): x,y are cells of that one, and it goes where that goes.

The app decides each cell of each sprite separately:

```
 cell ──▶ frontmost window under it?
            ├─ a window ─▶ show if the cell is inside the frame and the sprite is unbound or bound to it
            └─ bare desk ─▶ show only if air >= 1
 unbound and air >= 1 ─▶ show everywhere, frames included
 (air is 1 for a new sprite with no window, 0 for one on a window)
 air = 2              ─▶ show everywhere, bound or not
 air = -1 (ground)    ─▶ show only on the bare desk; any window hides it, frame included
```

A cell that shows takes the background colour of the cell under it, another sprite's too, unless `bg=` is given. One-row views in
the application group, in front of the desk, draw the cells. A click on a sprite cell goes to the view under it.
The IPC `screenshot` text does not include sprites; read the terminal (tmux `capture-pane`) to check them.

## Commands (IPC)

```
sprite name=<n> [text=..] [win=<id>|win=|on=<n>] [x= y=] [to_x= to_y= ms= arc=] [fps= loop=] [fg= bg=] [air=] [show=] [front=1] [clip=1] [solid=] [tall= wide=] [font=]
sprite_clear [name=<n>]          (or: sprite name=<n> gone=1)
sprite_state
```

- `tall=40 wide=60` stretches the rows to that many cells by repeating them, `0` is its own size. Blocks and half blocks (big letters) keep their shape; a line drawing does not, since each mark is repeated. `font=letters` writes `text` in big letters first: `text=UP font=letters tall=40`
- `fg`: 0-15; `auto` is black or white, whichever can be read; `fg=0,14` is 14 where 0 cannot be read on what is under the cell
- `text`: rows separated by newlines. Several frames: first line `FPS=<n>`, frames separated by a line `----`
  (the primer file form). Frames cycle while the sprite moves, or always with `loop=1`.
- `to_x to_y ms`: move from the current position in `ms` milliseconds; the app advances it from its idle loop.
  `arc=<rows>` lifts the path by that many rows at the midpoint.
- `fg bg`: BIOS colours 0-15. `fg=auto`: black over a light cell, white over a dark one, sent as 24-bit colour
  (the default in `desk_actors.py` and stories). `show=0` hides. `solid=1` draws the spaces in the text too. `clip=1` cuts a sprite of a window at its frame, whatever `air` is. `front=1` draws this sprite over the others, and over a pane from `open_ahead`. Without `bg`, a cell takes
  the background under it; over a shade glyph (░ ▒ ▓ █, the desk pattern) it takes the mix of that cell's two colours.
  For a 16-colour cell the mix needs the terminal's palette: start the app with
  `WWDOS_TERM_PALETTE=rrggbb,...` (16 values, ANSI order 0-15). `tools/term_palette.py` prints that value by asking
  the terminal it runs in (OSC 4), in Ghostty, Rex or any terminal that answers: `export WWDOS_TERM_PALETTE=$(python3 tools/term_palette.py)`. Unset, the EGA table is used and the cell can show
  as a box of another colour.
- `ink paper`: colours cell by cell, as rows of hex digits in the shape of the text (`.` is none): `ink` over `fg`, `paper` over `bg`. A space
  with a paper colour is drawn.
- A `sprite` call with a new name creates the sprite; later calls change only the fields given.
- `sprite_state` returns `layouts`, `ticks`, `runs` and each sprite's name, win, x, y, w, h, frames, moving, air.

## Moves between windows

`tools/desk_actors.py` builds these from the commands above.

| move | how |
|---|---|
| walk | `to_x` inside the bound window |
| cross (two windows as joined monitors) | make a twin `<name>~` bound to the destination window, offset by the source window's inner width (or height); move both by the same amount over the same time; each copy is clipped by its own window; then drop the original and rename the twin |
| jump | unbind to world cells with `air=1`, move with `arc`, then bind to the target window |
| hop | `to_x` in steps of a few cells, each with a small `arc`, inside the bound window |
| say | a one-row sprite `<name>!` above the figure, moved with it; `desk_actors.py` also speaks it with macOS `say` |
| fly | an unbound sprite with `air=1` moves between world cells; it shows over the desk, the frames and every window |

```python
from desk_actors import Desk, Actor
desk = Desk("/tmp/wibwob_pan.sock")
cat = Actor(desk, "cat", {"sit": SIT_TEXT, "walk": WALK_FRAMES}, speed=22)
cat.put("w1", 4, 10); cat.walk(60); cat.cross("w2", "right"); cat.jump("w3", 20, 10, arc=8); cat.hop(40)
bird = Actor(desk, "bird", {"right": RIGHT_TEXT, "left": LEFT_TEXT})
bird.float_at(100, 40); bird.fly(10, 20, arc=2)      # world cells; the pose follows the direction
```

## Limits

- A bound sprite is drawn over the window's content; it does not scroll with terminal text.
- The gap between two windows is not part of a crossing: the figure leaves one edge and enters the other at once.
- `desk_actors.py` waits with `time.sleep` for each move, so two figures move together only from two threads.
- Sprite cells are single-width; a double-width glyph in `text` shifts the cells after it.
