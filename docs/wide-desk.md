# The wide desk, filmed one frame at a time

A desk of 320 by 90 cells, menu bar and status line included, is exactly 3840 x 2160 at 12 x 24 pixels a cell.

- `tools/widefilm.py`: `WideDesk` runs a real desk of any size and makes its windows match a list, frame by frame. Nothing runs against the clock, so a slow frame is never a lost one.
- `tools/cells_paint.py`: `Painter` turns cells into pixels at any cell size (`yuv` for ffmpeg, `rgb` for a picture). Lines and blocks are drawn from rules, so they meet. Needs numpy, numba and Pillow.
- Nearer shots: give `yuv` a bigger cell and a corner. 160 x 45 cells at 24 x 48 pixels, or 80 x 22.5 at 48 x 96, fill the same screen.

## Commands (`app/cells_window.cpp`)

| command | what |
|---|---|
| `open_cells path= [title= x= y= w= h=]` | a window that shows the cells in a file |
| `cells_show` | every such window reads its file again |
| `desk_frame file=` | writes what the desk shows to a file |
| `desk_cells path=` | the bare desktop behind every window shows a file (row 0 is under the menu bar); no path puts it back |

- The file: two 32-bit numbers, wide and high, then 8 bytes a cell (character 32 bits, ink, paper, 16 bits of nothing).
- They read and write paths, so no pass reaches them (`docs/agent-api.md`).
- These windows take every `window_colour`, brown included (`ww::AnyColour`, `app/ega_theme.h`).

Test: `tests/resident/test_wide_desk.py` (`WWDOS_BIN` picks the binary).
