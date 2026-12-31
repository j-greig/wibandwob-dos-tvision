# Land: places of blocks and drawings


One text file is a whole world and a whole shot: ground, sky, weather, Wib, Wob and Scramble, what they do, what they say, the camera.

## The look

James's rule, 27 Dec 2026: the ground is 3D, everything that stands on it is a flat ASCII drawing that faces us, as in the first hill film (heartbeat `output/melancholy-hill-2026-09-24`). A world made only of solid blocks stops feeling like Wib and Wob.

- The ground is drawn one whole character at a time: a flat colour for each face, with the material's marks typed on it. No half blocks.
- `put tree`, `put tower`, `put wibhouse` stand a drawing (a card). `grow wood` scatters them.
- `put shed`, `shedopen`, `shedlit` are one shed with its doors shut, open, and lit from inside at dusk: change it on the way with `being door1 0 0 as=shed until=2` and `being door2 0 0 as=shedopen at=2`. `being scramble 3 0 as=conecat` is Scramble in a vet's cone.
- The tower has one size, 14 rows with its WWW flag, however far off it is (James, 31 Dec 2026). `tests/land/test_land.py` holds it.
- The big sizes of the castle, houses, tower, eyed tree and flower are copied from the brand kit (heartbeat `.claude/skills/termsong-v3/brand/parts`). Copy, never redraw.
- `raft` and `write` are still made of blocks.

## A sentence to walk on

- `road "it would have to hold us both" 0 -11 0 13 wide=9 by=wob at=10 over=5 lasts=16`: a word to each step, laid as it is said. Give `say` and `road` the same words and times.
- It crosses gaps in the ground at the height of its two ends. `y=` hangs it in the air.
- `lasts=` seconds later each word goes again, the first one first. `check` says when somebody is still on it.
- Keep the middle clear so it can be read: walkers at the sides, a camera that looks down on it. Seen from the side, the words run along the road.

### Words that are the bridge

- `span "hold" -8 -11 6 -11 y=30 tall=7 by=wob at=12.27`: a word as big as the gap, hung under a deck people walk on. It flies out of `by`'s mouth and lands .45 s later.
- For a sentence, one `span` a word, end to end. Share the length out by letters, so that no word is squeezed.
- `y=` is the height of the deck. It is needed when neither end lies on ground.
- `until=` drops the word, and the deck with it. Say it again with a second `span`.
- Film it side on, from the south for a bridge going east: it reads left to right, the way they walk. From about .77 cells a column and less it turns into a plate with typed letters.
- Flat ground only, not `planet` or `fold`.
- `road` puts small words on planks and reads as a label. When the words must be the bridge, use `span`. Try `app/land/worlds/said.land`.

## The ground bent

Everything is written as if the ground were flat; these lines bend it. Bent ground is `app/land/bend.cpp`.

- `planet 16`: the ground rolled into a ball, 16 blocks from its middle to the ground at 0 0. `planet 16 at=4 over=5` rolls it up as you watch, `planet 0 at=...` unrolls it.
  - Its two edges meet on the far side, 3.14 x the radius away. To walk right round: `walk wib 50 0`, then `stand wib -50 0` at the moment they arrive, and on.
  - Each place has its own hour: walk away from the sun and it sets. `follow=` keeps the camera over them. Try `worlds/planet.land`.
- `fold east 0 180` shuts the ground east of x 0 on top of the rest, like a book; `fold east 0 0 at=2 over=5` opens it. Drawings lie down as a page shuts and stand up as it opens. Try `worlds/book.land`.
- `fold north 8 55`, `fold north 24 55`, `fold north 40 55`: a street that goes up and over. Drawings hang from it, and faces turn over but never slant. Try `worlds/street.land`.
  - Round folds the camera stays where it is written. `follow=` still finds them.
- `put tree 11 5 pop=.6 at=10`: lies flat, swings up. `being` and `grow wood` take it too.
- A world has a planet or folds, not both. The sea goes round a planet; it does not fold.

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
- A film has music, Wib singing and Wob talking, also when it is a test (James, 27 Dec 2026). One song is one file in `tools/songs/`, with heartbeat's tracker and voices (`band.py`): `python3 tools/songs/planet.py planet.wav`. It prints the `sing` and `say` lines with their times: put them in the world file.

## Colour modes

- `mode ega`: the 16 standard colours, mixed with ░▒▓. Used when the file says nothing.
- `mode ega64`: 16 of EGA's 64, picked once for the whole world.
- `mode vga`: 256 of VGA's 262,144, picked for each picture. 240 are the world's, so the desk round a window keeps its sixteen.
- `mode cga`: black, cyan, magenta, white.
- `mode green`, `mode amber`: one phosphor in four strengths. Wib, Wob and Scramble are its brightest.
- Where the display has few colours and the sky takes the colour of Wib or Wob, they are drawn in their colour on black.
- `mode cga at=4` changes the display on the way.
- Nothing newer than 1993: there is no full colour.
- `cycle #0000AA #5555FF #00AAAA speed=3` is palette rotation: whatever shows one of these colours shows the next, so the sea runs and nothing is redrawn.
- Another mode is one line in `kModes` (`app/land/paint.cpp`).

## Where they look, and what they see

- `look wib 0,20,60`, `look wib wob`, `look wib us at=9`: seen from behind a head has no face. So somebody can have their back to us for a whole film and turn round once. Without the line everybody faces us, always.
- A camera far off with a narrow lens draws nearly without perspective, so blocks line up: `camera 0 17 -1000 look=0,17,0 lens=1.2` shows 20 blocks across.
- `camera from=wib look=0,30,90` looks out of Wib's eyes. A later shot with `from=wib` and another `look=` turns the head on the spot.
- Two windows with the same world and `from=wib` in one, `from=wob` in the other show one second twice.
- `rainbow at=2 over=3`: 42 degrees round the shadow of whoever looks, as in life. The camera, Wib and Wob each have their own, and it comes along when they walk. The sun has to be behind and lower than 42 degrees: `hour 18` and `sky west=159` puts it in the north. Try `app/land/worlds/bow.land`.

## Somebody is here

A world in a window can know whether anybody is looking. The arrows turn the head; `v` or `open_land voices=1` says the lines aloud; `r` begins again. Try `open_land world=away voices=1`.

- `shy wob at=10 over=45`: while Wob is on the screen the story stands still. Wind, sea and birds go on. It runs only in a window: a film goes straight through.
- `answer wib "hey!"`, `answer wob "The sea is the other way."`: what they say the first time somebody looks, the second time, and so on.
- `view wib "it's me." around=0`, `view wob "No. It is me." around=90`, `up=88` straight above: places to stand. Whoever goes round by hand and comes within 14 degrees (`within=`) is drawn to it, and the line is said; the next line there the next time. `land_state` says `views` (found, all) and `view`.
- Try `open_land world=us voices=1`: one heap of blocks that says WIB, WOB or US by where you stand. Its material has `east=` (another colour on the faces that look east and west), and `sky noon=89` puts the shadow straight below.
- `meet wib at=55`: the story waits there until Wib is on the screen.
- `spot`: the arrows turn a head that stays where it is. Without it the camera goes round what is in the middle.
- `camera ... take=1`: leads whoever holds the camera there, once, and then lets go.
- `note C-3 at=2 over=1 tone=bell loud=.4`: a note on the desk's own instrument, in a window. `land.py film` does not play it; a film of the desk does (docs/film-kit.md).
- `tune "C-3 E-3:2 - G-3" at=10 beat=.3 times=8 tone=pluck`: notes one after another. While somebody looks at one who is shy the tune stops too, so they hear that they are looking.
- `land_state` says `waits` (somebody is looking) and `looks` (how often they have).
- A thing put at 0 stands on the block from 0 to 1, so its middle is .5: `camera .5 13 15 look=.5,15,-20` has it in the middle.

## Lines on black

- `drawn lines` draws the same world as edges typed on black, with nothing filled. Wib, Wob and Scramble are white (`own=1`: in their own colours); other beings and things keep their colours. James on the film it comes from ("one long thread", 27 Dec 2026): "wibwob weird but 3d and lovingly drawn and weird and 1990 feeling".
- In `drawn lines` a `flat` material is typed all over with its own words: `stuff ink K #F4F0E0 #E0447C us wib flat east=#E8B020 eastmarks=wob` is a block whose top is made of us, its south side of wib, its east side of wob. Shadows are typed too, as `:`.
- `drawn faces at=20` changes back to colour on the way.
- Smooth ground (`rough=0`) gives few, long lines. Rough ground gives many short ones.
- `thread "a whole sentence" X Y Z X Y Z X Y Z at=1 over=18` runs words through the world in one line, behind trees and round the hill. It works in both looks. Try `app/land/worlds/thread.land`.
- `thread ... tall=5 fly=1` is big letters, that many blocks high, which travel the path together, the first letter ahead. They read in order when they fly to the left of the picture. Dark letters get a light edge and light ones a dark edge.

## Good to know

- x is east, z is north, y is up. One block is one step. Wib and Wob are 3.4 blocks tall.
- `being wib X Z` stands them on the ground. The camera's distance picks the drawing, from a dot to 14 rows, and hills hide them.
- Whoever speaks is drawn with a face at least 7 cells wide, however far off.
- A camera from far to near without a cut: a first shot at `camera 50 44 -80 look=0,14,0`, then `camera follow=wib away=11 up=4 around=-50 at=26`.
- The sun: two `hour` lines. It sets at 20, at the bearing `sky west=`. For a sunset behind somebody walking north, `west=0` and `around=0`.
- Lit blocks (`put lamp`) come on by themselves at dusk, one by one.
- The ground never moves under a walk: walkers go over whatever `grow` made. Build ground first, then paths, then pieces, then beings.
- Big far hills look like one thing each. A `stuff` line with `grain=0` calms a near wall too.
- `say wib "in here" unseen=1`: the voice comes from behind something on purpose, so `check` does not miss the face.
- `unseen wib at=28 over=2`: nobody should see Wib then, and `check` says from when to when they can.
- `voice echo colour=#AAAAAA` is somebody who is only heard: `say echo "far?"`.
- Somebody who comes from far off: `walk wib 0 -20 at=4 over=30 near=0,8,-26`, with near= where the camera is. They grow all the way. Without near= they are a dot until the last seconds.
- `ride driver lorry 0 -.3 y=2`: goes along with somebody, not only a raft.
- Somebody carries a thing the same way: `being cup 0 0 as=flower`, `ride cup wib y=3.4`. It stays over their head where the ground turns over.
- Somebody's arm, a nail, a rope: `thread "████████" X Y Z X Y Z over=.5 apart=.12`.
- `plain 5 stuff=sand mirage=.5`: ground that never ends, for a place with nothing in it. Things may stand 900 blocks off as dots. In life hot air shows the sky just under the horizon; `mirage=` does that.
- Any card can be somebody: `being lorry 0 900 as=lorry`, then `walk` and `camera from=lorry`. To make something come steadily nearer, halve the distance in equal times: at one speed it is a dot until the last five seconds.
- `rough=0` makes a flat place flat.
- A picture depends only on the file and the second, so parts of a film can be made in any order.

## Your own pieces, materials and drawings

- A piece is typed: letters are materials, one drawing for each level. Copy one in `app/land/pieces/`.
- A material is one line: `stuff mud m #6A4A30 #58402A .:__ :___`. It can be in the world file, so each place has its own marks.
- `flat` after a material keeps its colour the same in any light, and `east=#FFFF55` gives the faces that look east and west another colour. Together they make a solid that reads as one flat drawing from the south and as another from the west.
- A drawing is a card with sizes, small first: `app/land/cards/things.card` (things), `ours.card` (the family). `foot=` colours a trunk, `flag` flies its Ws, `glow` lights its o's at dusk.
- In the world file: `card sandwich #D8A860 1.2 " ____ " "(~@~@)"`, a row to each pair of quotes. The same name again with another number of rows is how it looks from nearer or further. A row cannot hold a `"`. In `open_land text=` write each `|` of a drawing as `\|`, or give the world its own line ends.
- After changing pieces, cards, letters or `stuff.txt`: `python3 app/land/embed.py`.

## On the desk

- Tools > Desk things > Land, or `open_land world=hill|edge|small|bow|away`. It plays by the desk's clock and goes round again.
- Keys: space holds it, arrows go round, `+` `-` nearer and further, `c` the film's own camera, `m` the display, `,` `.` two seconds, `r` from the start, `w` the next world. Drag and wheel work too.
- `open_land text="grow flat 0 0 40 40 y=5|put tower 6 6|being wib 0 0"`: your own world, `|` between the lines (`\|` is the sign itself, as in the marks of a `stuff`; a text with real line ends needs neither).
- `land_line line="put tree 4 9"` adds a line while it plays. A wrong line is refused and changes nothing. `at=now` is the second it is at, `until=now+20` is 20 later.
- A desk app with `can desk` can do all of this: `docs/screens.md`, "A screen that works a place in 3D".
- `land_show mode= t= play=`, `land_camera turn= up= away= film=1`, `land_new world=|text=`, `land_words`. `open_land` answers with the window's id.
- `land_state`: the second, where each face is on the screen, and `moans` about this picture. `land_check`: the same for the whole film.
- A `desk_frame` file ends in `P256` and a table of 256 colours when a window shows more than sixteen; `tools/deskstep.py` and `tools/widefilm.py` film them, and `open_cells` shows such a file.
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

A light of your own: make the same world twice, once at night and once by day, and take each cell from one or the other.
`at, ways = world.rays(t)` says where the camera is and which way each cell looks, so `at + ways * ((7 - at[1]) / ways[..., 1])[..., None]`
is the place on ground 7 high that a cell shows. Then a lighthouse, a torch or a cloud's shadow is a test on that place.

`captions clear` puts each line at the foot, or at the top when a face would be under it; `check` says when words lie on a face. `captions off` leaves the words to you. Do not write your own loop to ffmpeg: it goes round the check.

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
| `bend` | the ground as a ball, or folded |
| `place`, `picture` | all of it at a second; `check` |
| `c.cpp` | the door for Python |

- A new word: one row in `table()` in `words.cpp`, and one line in `tries` in `tests/land/test_land.py`.
- Test: `python3 tests/land/test_land.py` (5 s).

## When something is hard to use

- A wrong line is answered with the word you probably meant. `check` names hidden, small or missing faces, a blocked camera, walkers over holes, pieces nobody sees, a box that a later one fills whole, and lines too fast to read.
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
| heartbeat `scripts/bricks3d/lab/` `u1_planet.py`, `u3_fold.py`, `t3_popup.py` | a page on a ball, a hinged net, a pop-up book | `planet`, `fold`, `pop=` |
| heartbeat `scripts/bricks3d` (sdf, mesh, panels), `output/isle-3d-2026-11-15` | round shapes, sheets of text in space, drawings as sculptures | not here |
| project files `more-than-three/code`, `town-where-every-street-goes-up`, `nobody-touched-it` | 4D, curved and impossible places, spinning houses | not here |
