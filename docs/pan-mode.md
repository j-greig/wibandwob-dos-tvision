# Pan mode

The desktop is a viewport onto an unbounded world of cells. Panning moves the camera: every
desktop window moves by (-dx, -dy) on screen and the app keeps the accumulated camera offset.
Windows may sit partly or wholly off screen; Turbo Vision clips them and they stay alive.

Code: `namespace pan` in `app/wwdos_app.cpp` (above `TCustomStatusLine`); registry entries in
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

All four reply with `pan_state`'s JSON.

## Input

- Alt (Option) + left-drag on empty desk: pan (the ground follows the pointer).
- Alt + wheel: pan 3 rows; Alt + horizontal wheel: pan 6 columns. Alt + Shift + wheel pans
  horizontally where the terminal sends Shift with the wheel (tmux drops those events).
- View > Pan Home, or Alt-Home: back to 0,0 (command 9977, `cmPanHome`).
- Plain clicks and drags are unchanged. A dragged window is no longer stopped at the desk's top
  edge (the drag-limit flags are cleared on each mouse-down); Turbo Vision still keeps one cell of a
  dragged window inside the desk, and the pointer cannot leave the terminal, so use a pan to take a
  window fully off screen.
- The status line shows `PAN x,y` while the offset is not 0,0.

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
- Panning moves every window (`moveTo`), O(windows) per step; fine for tens of windows.
- Not ported to the browser desktop separately (same source file, untested there).
