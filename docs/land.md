# Land: places of blocks and drawings

For what makes a journey film worth sending to somebody, read `docs/journeys.md`.

One text file is a whole world and a whole shot: ground, sky, weather, Wib, Wob and Scramble, what they do, what they say, the camera.

## The look

James's rule, 27 Dec 2026: the ground is 3D, everything that stands on it is a flat ASCII drawing that faces us, as in the first hill film (heartbeat `output/melancholy-hill-2026-09-24`). A world made only of solid blocks stops feeling like Wib and Wob.

- The ground is drawn one whole character at a time: a flat colour for each face, with the material's marks typed on it. No half blocks.
- `put tree`, `put tower`, `put wibhouse` stand a drawing (a card). `grow wood` scatters them.
- `put shed`, `shedopen`, `shedlit` are one shed with its doors shut, open, and lit from inside at dusk: change it on the way with `being door1 0 0 as=shed until=2` and `being door2 0 0 as=shedopen at=2`. `being scramble 3 0 as=conecat` is Scramble in a vet's cone.
- The big sizes of the castle, houses, tower, eyed tree and flower are copied from the brand kit (heartbeat `.claude/skills/termsong-v3/brand/parts`). Copy, never redraw.
- `raft` and `write` are still made of blocks.

## A sentence to walk on

- `road "it would have to hold us both" 0 -11 0 13 wide=9 by=wob at=10 over=5 lasts=16`: a word to each step, laid as it is said. Give `say` and `road` the same words and times.
- It crosses gaps in the ground at the height of its two ends. `y=` hangs it in the air.
- `lasts=` seconds later each word goes again, the first one first. `check` says when somebody is still on it.
- Keep the middle clear so it can be read: walkers at the sides, a camera that looks down on it. Seen from the side, the words run along the road.
- Try `app/land/worlds/said.land`.

## Make a film in five commands

```
python3 tools/land.py new walk.land                  # a small working world to change
python3 tools/land.py words                          # every word, stuff, piece and card there is
python3 tools/land.py still walk.land sheet.png      # the whole film on one sheet (add seconds for single pictures)
python3 tools/land.py check walk.land                # what is written wrong, and what a viewer would miss
python3 tools/land.py film walk.land walk.mp4 --sound song.wav
```

- Needs a C++ compiler, ffmpeg, numpy and Pillow. No desk, no GPU. `tools/cloud_setup.sh` installs the packages.
- The first run compiles the parts (about 6 s) and keeps them.
- 44 s at 80 x 50 cells, 1280 x 1600 pixels, 24 pictures a second: about 40 s to make on 4 cores.
- `--size 80x71` is 9:16. `--from 10 --to 14` films a part. `--mode vga` shows the same world on another display.
- `lines` prints who says what and when, for the voices. The mouths move by the same times.

## Colour modes

- `mode ega`: the 16 standard colours, mixed with ░▒▓. Used when the file says nothing.
- `mode ega64`: 16 of EGA's 64, picked once for the whole world.
- `mode vga`: 256 of VGA's 262,144, picked for each picture. 240 are the world's, so the desk round a window keeps its sixteen.
- `mode cga`: black, cyan, magenta, white.
- `mode green`, `mode amber`: one phosphor in four strengths. Wib, Wob and Scramble are its brightest.
- `mode cga at=4` changes the display on the way.
- Nothing newer than 1993: there is no full colour.
- `cycle #0000AA #5555FF #00AAAA speed=3` is palette rotation: whatever shows one of these colours shows the next, so the sea runs and nothing is redrawn.
- Another mode is one line in `kModes` (`app/land/paint.cpp`).

## Lines on black

- `drawn lines` draws the same world as edges typed on black, with nothing filled. Wib, Wob and Scramble are white; things keep their colours. James on the film it comes from ("one long thread", 27 Dec 2026): "wibwob weird but 3d and lovingly drawn and weird and 1990 feeling".
- `drawn faces at=20` changes back to colour on the way.
- Smooth ground (`rough=0`) gives few, long lines. Rough ground gives many short ones.
- `thread "a whole sentence" X Y Z X Y Z X Y Z at=1 over=18` runs words through the world in one line, behind trees and round the hill. It works in both looks. Try `app/land/worlds/thread.land`.

## Good to know

- x is east, z is north, y is up. One block is one step. Wib and Wob are 3.4 blocks tall.
- `being wib X Z` stands them on the ground. The camera's distance picks the drawing, from a dot to 14 rows, and hills hide them.
- Whoever speaks is drawn with a face at least 7 cells wide, however far off.
- A camera from far to near without a cut: a first shot at `camera 50 44 -80 look=0,14,0`, then `camera follow=wib away=11 up=4 around=-50 at=26`.
- The sun: two `hour` lines. It sets at 20, at the bearing `sky west=`. For a sunset behind somebody walking north, `west=0` and `around=0`.
- Lit blocks (`put lamp`) come on by themselves at dusk, one by one.
- The ground never moves under a walk: walkers go over whatever `grow` made. Build ground first, then paths, then pieces, then beings.
- Big far hills look like one thing each. A `stuff` line with `grain=0` calms a near wall too.
- `unseen wib at=28 over=2`: nobody should see Wib then, and `check` says from when to when they can.
- `voice echo colour=#AAAAAA` is somebody who is only heard: `say echo "far?"`.
- `rough=0` makes a flat place flat.
- A picture depends only on the file and the second, so parts of a film can be made in any order.

## Your own pieces, materials and drawings

- A piece is typed: letters are materials, one drawing for each level. Copy one in `app/land/pieces/`.
- A material is one line: `stuff mud m #6A4A30 #58402A .:__ :___`. It can be in the world file, so each place has its own marks.
- A drawing is a card with sizes, small first: `app/land/cards/things.card` (things), `ours.card` (the family). `foot=` colours a trunk, `flag` flies its Ws, `glow` lights its o's at dusk.
- After changing pieces, cards, letters or `stuff.txt`: `python3 app/land/embed.py`.

## On the desk

- Tools > Desk things > Land, or `open_land world=hill|edge|small`. It plays by the desk's clock and goes round again.
- Keys: space holds it, arrows go round, `+` `-` nearer and further, `c` the film's own camera, `m` the display, `,` `.` two seconds, `r` from the start, `w` the next world. Drag and wheel work too.
- `open_land text="grow flat 0 0 40 40 y=5|put tower 6 6|being wib 0 0"`: your own world, `|` between the lines.
- `land_line line="put tree 4 9"` adds a line while it plays. A wrong line is refused and changes nothing.
- `land_show mode= t= play=`, `land_camera turn= up= away= film=1`, `land_new world=|text=`, `land_words`.
- `land_state`: the second, where each face is on the screen, and `moans` about this picture. `land_check`: the same for the whole film.
- A `desk_frame` file ends in `P256` and a table of 256 colours when a window shows more than sixteen; `tools/deskstep.py` films them. `open_cells` and `tools/widefilm.py` still read sixteen.
- `app/land_window.cpp`; test: `python3 tests/resident/test_land.py` (5 s).

## The one grid

James's rule, 27 Dec 2026: every character sits in one cell of the one 80 x 50 grid (80 x 71 for 9:16). No letter between two cells, none of another size, no caption or title laid over the picture, no close-up on a coarser grid.

- `land.picture` refuses fewer than 80 columns. For a close-up, bring the camera nearer.
- `film` holds each cell of the finished picture against every character we can draw. A film that fails is not made: it is kept as `NAME.refused.mp4`, with the seconds that are wrong.
- The same check for any file: `python3 tools/film_check.py film.mp4`.

## Your own things in the grid (Python)

```python
import land
def draw(f, t):                                         # f.ch, f.ink, f.paper: 50 x 80 arrays; f.seen: where each face is, how wide, how hidden
    land.put(f, 5, 2, "one character a cell", 0xFFFFFF, 0)
    land.put_big(f, 5, 4, "for a phone", 0xFFFFFF, 0)   # letters 3 cells wide and 5 high, made of block characters: 26 to a line
land.film([(17.6, wood), (99, home)], "walk.mp4", "song.wav", draw=draw)    # one world, or several with the second each ends
```

`captions off` leaves the words to you. Do not write your own loop to ffmpeg: it goes round the check.

## The parts

Each is a file in `app/land/` that knows only the ones above it. None of them knows the desk.

| part | what it is |
|---|---|
| `vec.h` | arithmetic, and chance that is the same every time |
| `stuff` | materials |
| `grid.h` | the blocks |
| `pieces` | drawn pieces and block letters |
| `ray` | what a ray meets, over the ground and moving pieces |
| `light` | sky, sun, moon, shadows, lamps |
| `keys.h`, `camera` | numbers in time, and shots joined into one movement |
| `cards` | figures at every size |
| `paint` | colours to characters, for each display |
| `words` | the language: one table that reads the file and prints the page of words |
| `place`, `picture` | all of it at a second; `check` |
| `c.cpp` | the door for Python |

- A new word: one row in `table()` in `words.cpp`, and one line in `tries` in `tests/land/test_land.py`.
- Test: `python3 tests/land/test_land.py` (5 s).

## When something is hard to use

- A wrong line is answered with the word you probably meant. `check` names hidden, small or missing faces, a blocked camera, walkers over holes, pieces nobody sees and lines too fast to read.
- Every wrong line is counted with the desk's own moans: `python3 tools/moans.py` lists what trips people most (docs/moans.md). A word that many people try belongs in the table.
- Anything else that cost you time: fix it here in the same pull request, or write it in the project's complaints folder.

## Where the parts came from

Our earlier 3D, and what was taken. Look there for what is not here.

| where | good at | taken |
|---|---|---|
| heartbeat `output/melancholy-hill-2026-09-24/hill_a.py` | one shot from far to near, sun going down line by line, figures from dot to full | camera, sun, sizes |
| heartbeat `scripts/bricks3d/three/voxel.py`, `output/farlands-*` | ground that breaks up at the edge of the world, marks per material, haze | `grow edge`, marks, fog |
| heartbeat `output/journeys-11-two-paths-2026-09-26/voxel.py` | a world that loads in over a shoulder | `arrive` |
| project files `journeys-dec24/code/blocks.py` | movable blocks, ruled edges | rafts, falling pieces, edges |
| `app/downstairs.cpp` | shadows and lamp between desk windows | light |
| heartbeat `scripts/bricks3d` (sdf, mesh, panels), `output/isle-3d-2026-11-15` | round shapes, sheets of text in space, drawings as sculptures | not here |
| project files `more-than-three/code`, `town-where-every-street-goes-up`, `nobody-touched-it` | 4D, curved and impossible places, spinning houses | not here |
