# Solid windows

With this on, no two windows stand in the same place: one that is moved, stretched or opened pushes the others along. Off by default.

| command | what |
|---|---|
| `solid on=1`, `on=0` | for the whole desk; also Tools > Desk things > Solid windows |
| `solid id=w3 stay=1` | this one will not be pushed. It can still move and stretch itself |
| `solid id=w3 least=6` | how narrow it can be squeezed (12 columns unless told; 0: never) |
| `solid_state` | for each window: its size, its full size when squeezed, whether it stays, which windows it touches |

- A pushed window pushes the next one. At the edge of the desk they get narrower, and then the one that pushes can go no further.
- A squeezed window grows back when there is room.
- A window that opens on top of others sends each the shortest way out.
- Windows that overlap when it is turned on are left alone until they part. So is a tile, a cascade, an undo or a pan (three windows or more, all moved at once). A zoomed window pushes nobody.
- A window that was gliding gives its journey up when it is pushed.
- A jump (`glide ms=0`, `move_window`) pushes only what it lands on.
- One push is one step for `desk_undo`, by whoever moved the first window.

In the code: `app/solid.cpp`. A feature that moves windows itself calls `solid::settle()` after each move, or a frame can show an overlap.

Test: `tests/resident/test_solid.py` (about 5 s).
