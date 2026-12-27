# The wide desk, filmed one frame at a time

A desk of 320 by 90 cells, menu bar and status line included, is exactly 3840 x 2160 at 12 x 24 pixels a cell.

- `tools/widefilm.py`: `WideDesk` runs a real desk of any size and makes its windows match a list, frame by frame. Nothing runs against the clock, so a slow frame is never a lost one.
- `tools/cells_paint.py`: `Painter` turns cells into pixels at any cell size (`yuv` for ffmpeg, `rgb` for a picture). Lines and blocks are drawn from rules, so they meet. Needs numpy, numba and Pillow.
- Nearer shots: give `yuv` a bigger cell and a corner. 160 x 45 cells at 24 x 48 pixels, or 80 x 22.5 at 48 x 96, fill the same screen.

- Between the cells: a gliding window has a place with fractions, and the screen has whole cells. `Painter.layers(desk.layers(), cell=48)` paints it where it is, to the pixel, shadow included. `tools/deskstep.py` does it with `film(..., smooth=True)`, and a `Pane` in `tools/widefilm.py` may have an `x` or `y` like 10.5. Sizes, sprites and pointers still go cell by cell.
- Speed: 3840 x 2160 takes about 4 ms a picture on four processors when all of it is painted; ffmpeg is what takes the time.
- Rows: `window_text` and a window's `y` count from the desktop's first row. A row of `desk_frame` or the terminal is that plus `desk_row`, which `get_state` and `get_canvas_size` tell (1 under the menu bar, 0 without it).

## Commands (`app/cells_window.cpp`, `app/app_chrome.cpp`)

| command | what |
|---|---|
| `open_cells path= [title= x= y= w= h= fit=1]` | a window that shows the cells in a file; `fit=1`: as large as the picture is at each `cells_show` |
| `cells_show` | every such window reads its file again |
| `desk_frame file=` | writes what the desk shows to a file |
| `desk_layers file= [of=w1,w2]` | the same in layers, for close shots: what is behind the windows on their way, then each window from the lowest of them up; answers where each stands, with fractions |
| `chrome_set part=menu show=0` | takes the menu bar away and gives its row to the desk; `part=status` the bottom line. `show=1` or `part=reset` brings them back. `part=front show=0`: the front window has the frame of the others, so none looks chosen |
| `window_frame id= [lines=double\|single\|auto] [ink=8] [title_ink=] [icons=0]` | the frame of a window, in front or not. Ink 8 is dark grey. A window that draws a frame of its own says so |
| `desk_cells path=` | the bare desktop behind every window shows a file (row 0 is under the menu bar); no path puts it back |

- The file: two 32-bit numbers, wide and high, then 8 bytes a cell (character 32 bits, ink, paper, 16 bits of nothing). With more than sixteen colours those 16 bits are ink and paper out of 256, and a table follows the cells: `write_cells(path, ch, ink, paper, colours)`, `read_deep`. `desk_layers` writes its pictures one after the other, each with the same table.
- They read and write paths, so no pass reaches them (`docs/agent-api.md`).
- These windows take every `window_colour`, brown included (`ww::AnyColour`, `app/ega_theme.h`).

Test: `tests/resident/test_wide_desk.py` (`WWDOS_BIN` picks the binary).
