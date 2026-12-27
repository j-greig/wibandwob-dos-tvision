# Land: 3D worlds of blocks

For what makes a journey film worth sending to somebody, read `docs/journeys.md`.

One text file is a whole world and a whole shot: ground, sky, weather, Wib, Wob and Scramble, what they do, what they say, the camera.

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
- `mode vga`: 262,144 colours, soft skies and dusk.
- `mode green`, `mode amber`: one phosphor in four strengths.
- `cycle #0000AA #5555FF #00AAAA speed=3` is palette rotation: whatever shows one of these colours shows the next, so the sea runs and nothing is redrawn.
- Another mode is one line in `kModes` (`app/land/paint.cpp`).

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
- A figure is a card with sizes: `app/land/cards/ours.card`.
- After changing pieces, cards, letters or `stuff.txt`: `python3 app/land/embed.py`.

## Your own things over the top (Python)

```python
import land
world = land.World(open("walk.land").read())
f = world.frame(12.5)            # f.ch, f.ink, f.paper: 50 x 80 arrays; f.seen: where each face is, how wide, how hidden
f.ch[2, 5] = ord("!")            # draw a window, a title, a graph
rgb = land.picture(f)
```

Use one `World` per thread. `captions off` leaves the words to you.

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
