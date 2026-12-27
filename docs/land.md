# Land

A window onto a block world. A world is a list of lines, a piece a line, and every piece finds the ground by itself. Wib, Wob and Scramble walk about in it, a camera follows, and the picture is drawn in one of five colour modes from before 1993.

## Use

- Menu: Tools > Desk things > Land, or `open_land world=hill`.
- Keys: arrows go round, `+` `-` nearer and further, `m` colour mode, `h` hour, `w` next world. Drag and wheel work too.
- Worlds: `hill`, `edge` (the land stops, the path does not), `night`, `words` (a hill made of a sentence), `pieces` (one of each).

## A world of your own

    open_land text="ground w=60 d=60 h=5|hill x=30 y=30 r=12 h=8|path x=30 y=8 to=30,30|tree x=20 y=24|lamp x=34 y=14"

- x is east, y is north, z is up. One block is one unit. `turn=0..3` turns a piece a quarter at a time.
- Lines play in order: ground first, then hills, then what stands on them.
- `land_pieces` lists every piece and the words it takes. A word or piece it does not know is refused and changes nothing.
- Drawn pieces are in `app/land/pieces.inc`, a layer at a time, a letter a block. Worlds are in `app/land/worlds.inc`.

## Commands

- `open_land world=|text= mode= hour= x= y= w= h= title=`
- `land_new world=|text=`: another world in the same window.
- `land_put piece= x= y= ...`, `land_take n=`: add a piece, take one out.
- `land_look mode= hour= rate= ink= haze= lines=`: `rate` is hours a second.
- `land_camera at=x,y,z yaw= pitch= dist= fov= seconds= follow= turn=`: `seconds` makes it a move, `follow=both` keeps the two of them in the middle.
- `land_walk who=wib|wob|scramble x= y= to=x,y;x,y speed= lamp=1 talking=1 gone=1`
- `land_state`: world, camera, who is where, where each head is on the screen, and `moans`.
- `id=` picks the window; without it, the front one.

## Moans

`land_state` says what would spoil the picture: somebody is hidden, too small to have a face (with the distance that would mend it), over nothing, the camera is in a block, a picture is too slow. Read it at each cut.

## Colour modes

| mode | the machine | colours on the screen |
|---|---|---|
| `mono` | Hercules, 1982 | one ink (`ink=amber`, `green`, `white`) on black |
| `cga` | CGA, 1981 | black, cyan, magenta, white |
| `ega` | EGA in its usual 16 | the desk's own sixteen |
| `ega64` | EGA, 1984 | 16 picked from its 64, for the place and the hour |
| `vga` | VGA, 1987 | 256 picked from 262,144 |

- There is no full colour.
- The picture is made of numbers into a table of 256 colours. Night falls, water moves and stars twinkle by changing the table, as games did.
- The poorer modes make a missing colour from two they have and a shade character. `mono` and `cga` go by what a thing is made of (`few()` in `picture.cpp`).

## How it works

- `app/land/world.cpp`: the grid, the pieces and the lines. `app/land/picture.cpp`: a ray for each half cell, sun and lamp shadows, haze, the tables, the figures. `app/land_window.cpp`: the window and commands.
- A picture of 100 by 45 cells takes 5 to 15 ms.
- `desk_frame` files carry the 256 colours when a window shows more than sixteen: a trailer `P256` and 768 bytes. `tools/deskstep.py` films them. `open_cells` and `tools/widefilm.py` still read sixteen.
- Somebody who walks over a hole goes on at the same height.
- Tests: `python3 tests/resident/test_land.py`, about 5 s.

## Not there yet

- A world is not saved when the desk closes.
- No rain or snow falling, no doors that open, no going inside a house.
- The sentence on the `words` hill is hard to read in order.
