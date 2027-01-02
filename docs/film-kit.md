# A film of the desk with one command

    python3 tools/film.py new   my-film              # a folder with film.py, 80 x 50 cells, that already plays
    python3 tools/film.py still my-film 0.5 4 9.2    # those seconds, and my-film/stills/sheet.png with all of them
    python3 tools/film.py film  my-film --voices     # my-film/film.mp4
    python3 tools/film.py check my-film
    python3 tools/film.py join  all.mp4 one/film.mp4 two/film.mp4

A fresh machine: `tools/cloud_setup.sh`, or `python3 -m pip install -r tools/requirements-film.txt` with ffmpeg and tmux.

- Everything a film makes is in its own folder, so two films do not touch each other.
- `film.py` says `SIZE`, `CELL`, `SECONDS`, `SEED`, `BARS`, `SMOOTH` and `LINES`, and has `script(d, f)`, which is called before every
  frame and gives the desk commands, and `sound(m)`. `DESK = {"texture": "░", "ground": (1, 0)}` sets anything else of `SteppedDesk`. `DESK = {"caret": True}` films the blinking caret of the text that is typed in.
- What a script keeps from one frame to the next goes in `d.my` (`d.my.cat = id`). A name that the desk uses itself (`d.n`, `d.ms`, `d.do`) is refused.
- A key in a film: `d.do("resident_key", id=..., keys="Space", wait=1)`. Without `wait=1` it lands some frames later, and not the same number each time.
- `SMOOTH = False`, also when a film does not say: windows move by whole cells, on the grid. `SMOOTH = True` lets them glide between the cells while
  they travel, and they land on the grid (James, 30 Dec 2026). Glide when a window goes somewhere or we browse along a row; for the rest, step or cut. A sprite with `win=` goes with its window exactly, either way. `still` shows what `film` films.
- The film is cut in parts and all parts are filmed at once, each on its own desk. So a script may depend on the frame number and on
  what it did before on `d`, and not on chance or on the time of day.
- `film --from 4 --to 9` makes only that piece.

## What is said

A `Line(from, to, who, words, x, y)` is a speech bubble whose tail points at x, y. Its letters are three cells wide (`big=1`, 23 to a line at 80
columns) or six and twice as high (`big=2`, 11 to a line), because the desk's own letters are too small to read on a phone at 80 columns. A bubble that would not fit
stops the film with a message. It stands over the point; `side="left"`, `"right"` or `"below"` puts it there, and one beside the point
folds its words into the room on that side; `room=12` is the most letters in a row. A bubble moved to fit keeps its tail on the point.
With no y (`Line(1, 4, "wib", "Hello.", 20)`) it goes to the rows where it covers the fewest letters and drawings at the moment it comes. `tools/film_bubble.py` has `say` and `hush` for use without the kit.

### Letters

- `FACE = "small"` in `film.py` sets every bubble in that FIGlet face, `Line(..., face="small")` one of them. `new` deals a face by chance, so that
  two films do not look the same: change it to one that suits yours. Without `FACE`, and with `film_bubble.say` without `face=`, bubbles have the plain small letters.
- `WWDOS_FACES="small,slant"` names the only faces a film may use; any other stops it. Wib&Wob's films have it set (wibwob `tools/faces.py`): their
  list is the one James approved.
- A face can be a file: `face="/path/own.tlf"`. A letter that a face lacks stops the film with a message.
- A title: `d.do("sprite", name="title", x=4, y=4, text="\n".join(words("he is tall", "larry3d")))`, with `from film_bubble import words`.
- The desk of a film knows every face of pyfiglet by its name: `open_figlet_text font=larry3d`, `sprite font=script`.
- Look at a still at phone size before you keep a thin one.

`--voices` has Wib and Wob speak their lines (`docs/voices.md`; fetch the voice once), one file a line in `my-film/voice/`. A changed line
gets a new file. 
Your own recordings: `VOICE = "clips"` in `film.py` names a folder in the film's folder, and each line takes the file that begins with its
number (`01.wav` or `1 wib.mp3` is the first line) or is called by its words (`is-it-raining.wav`). A single line can say `clip="name.wav"`.
`--voices` speaks only the lines that have none.

## Sound (`tools/film_sound.py`)

- What the desk itself plays and says (synth, TR-808, tracker, `say`) is in the film, on the frame where it happens. Nothing to do for it.
  `DESK_SOUND = 0.5` makes it quieter, `0` leaves it out. `sound(m)` goes over it.
- `apps/*.app` in the film's folder are on the desk's shelf: `open_app called=NAME`.
- `used.json` beside the film counts the commands it used (`tools/stretch.py used` reads them).

`m.tune("C4 E4 G4 - C5:2", at=0, beat=.25, wave="square")`, `m.note`, `m.noise`, `m.file`. `sound(m)` may call `m.lines(LINES, VOICE_FOLDER,
gain=.8)` itself: a line is placed once. `Mix.lines(lines, folder)` and `voices(lines, folder)` take
the lines and the folder, so they work for any film.

## A screen that comes apart (`tools/film_loose.py`)

- For a film where windows turn into something alive, made only of what was on them.
- `shell` and `outline`: a window that goes from square to round. `thread` and `rope`: words along a curve. `loose` and `Flock`: every mark leaves, flies with the others and lands where you say.
- Test: `python3 tests/test_film_loose.py` (needs numpy).

## The end card (`tools/film_end.py`)

Every film ends on the same card: tower, logo, wibandwob.com and a prompt, one under another in the middle of the picture. Each film then
does something of its own to it, the way a cartoon's opening has a new joke every week: a lace pulls it together, a word climbs on the
tower, it comes up out of a well on a rope. `card(w, h, t, word)` gives the pieces and where they belong; `word` is typed at the prompt. `show(d, t, *SIZE, word)`
in a script puts it up with no window round it, and a new film already does. Move
them as the film likes, and leave them in their places for two seconds or more.

A scene needs no window either. To give a picture the whole sheet: `write_cells(path, ...)` at 80 x 50, then `d.do("desk_cells", path=path)` on every
frame (`cells_show` does not read that file again). Open a window when the scene needs one.

## A long film at 4K (`tools/render4k.py`)

- For a film written as `frame(seconds)` on a painter from `tools/cells_paint.py`: `python3 tools/render4k.py FILM.py OUT.mp4 --end SECONDS --audio MIX.wav`. `--cell 10` for 1080p.
- It keeps ten-second pieces in `/tmp/render4k` and makes again only those whose cells changed. On four cores, 12 minutes of 3840 x 2160 took about 4 minutes, and about 1.5 after a small change.

## check

- Words that a window or a sprite covers for a second or more, with the time and the window. `--covered 3` waits longer, `--covered 0` lists all.
- The grid: every character in its own cell, 80 x 50 unless `SIZE` says more. In a film with `SMOOTH = True` the cells under a window
  that is on its way are left out, and all else is looked at. For that, check the folder: the file alone does not say which windows were moving. For any file: `python3 tools/film_check.py film.mp4` (`--grid 80x71`).
- Flashing (`tools/film_check.py`, which takes any film file; `film` looks for it too, as its last step): more than three flashes in a second, light or red, as in WCAG 2.3.1. It is a help, not
  a certificate.
- Your own checks: every program in `~/.cache/wibwob/film-checks/` (or `WWDOS_FILM_CHECKS`) is given the file's path; anything but exit 0 is a
  fault. They run on every film with sound that `film`, `join`, `tools/land.py film` or `deskstep.film` makes, so a check of your voices or music
  is never forgotten.
- `open_blocks calm=1` is the moving colour floor in four colours of one brightness, for a film: without it, it flashes too much.
- Size, length, and whether the sound is silent or cut off. Exit 1 when the film flashes too much or its sound track is silent; covered words are only listed.

Test: `python3 tests/test_film_kit.py` (about 20 s).
