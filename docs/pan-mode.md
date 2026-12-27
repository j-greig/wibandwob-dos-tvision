# Pan mode

The desktop is a viewport onto an unbounded world of cells. Panning moves the camera: every
desktop window moves by (-dx, -dy) on screen and the app keeps the accumulated camera offset.
Windows may sit partly or wholly off screen; Turbo Vision clips them and they stay alive.

Code: `namespace pan` in `app/pan_mode.cpp`; registry entries in
`app/command_registry.cpp`; test `tests/resident/test_pan_mode.py`.

## Coordinates

- `x`, `y` in `get_state`, `look_*`, `resident_mouse`, `create_window` and `open_*` stay screen
  (desk) cells, as before.
- World cell = screen cell + camera offset. `get_state` adds `world_x`/`world_y` per window and a
  top-level `pan` {x, y}.
- Home is offset 0,0: at home, world and screen cells are equal.

## Commands (socket and registry)

| command | effect |
|---|---|
| `pan dx= dy=` | move the camera by dx, dy cells (windows move by -dx, -dy) |
| `pan_to x= y=` | set the camera offset |
| `pan_home` | offset 0,0 |
| `pan_state` | `{"x","y","windows","view":{x,y,w,h},"world_bounds":{x,y,w,h}\|null}` |

With `ms=1900 ease=both` (`docs/desk-glide.md`) the first three travel there. A window on its way keeps its place in the world.

All four reply with `pan_state`'s JSON.

## Input

- Alt (Option) + left-drag anywhere on the desk, over a window or not: pan (the ground follows the
  pointer). The window under the pointer does not receive that drag.
- Wheel motion is eased: each frame (8 ms) travels 35% of the cells still owed, at least one, so a
  flick slows to a stop. Drag motion is applied whole, once per frame.
- Alt + wheel: pan 3 rows; Alt + horizontal wheel: pan 6 columns. Alt + Shift + wheel pans
  horizontally where the terminal sends Shift with the wheel (tmux drops those events).
- View > Pan Home, or Alt-Home: back to 0,0 (command 9977, `cmPanHome`).
- Plain clicks and drags are unchanged. A dragged window is no longer stopped at the desk's top
  edge (the drag-limit flags are cleared on each mouse-down); Turbo Vision still keeps one cell of a
  dragged window inside the desk, and the pointer cannot leave the terminal, so use a pan to take a
  window fully off screen.
- The status line shows `PAN x,y` while the offset is not 0,0.

## Terminal resize

A change of terminal size or font size shows more or less of the world. Every window keeps its size
and place (Turbo Vision's proportional scaling is undone after each resize), and `resize_window`
accepts a size larger than the desk. Zoomed windows and modal dialogs still follow the desk.

## Workspaces

Save writes screen bounds as before plus a last top-level key `"pan": {"x","y"}`. Open restores
the windows at their saved screen bounds and sets the offset without moving them, so the camera and
every window come back as saved. When the file has `pan`, off-screen bounds are kept (no clamp to
the screen); files without it are clamped as before.

## Known limits

- Zoomed windows (bounds equal to the whole desk) and modal dialogs do not move with the camera.
  A window zoomed while away from home unzooms to its pre-zoom screen rect, which does not include
  pans made while it was zoomed.
- The desktop pattern is one repeated character, so it is not shifted; the ground looks still.
- Windows opened while away from home open at screen positions, i.e. near the camera.
- `PAN x,y` is drawn over the right end of the status items on narrow terminals.
- One pan step sets new bounds on every window and redraws the desk once from the windows' buffers
  (about 0.2 ms for 33 windows). `pan_state` reports `steps`, `last_us` and `max_us` for this.
- Not ported to the browser desktop separately (same source file, untested there).

## Smooth output

- `vendor/tvision` wraps each screen flush in synchronized output (terminal mode 2026), so a terminal that
  supports it (Ghostty, kitty, WezTerm, iTerm2) shows a pan step as one frame.
- Turbo Vision caps screen updates at 60 per second. Start the desk with `TVISION_MAX_FPS=120` for a
  120 Hz display.
- Figures that move between windows: `docs/desk-sprites.md`.
