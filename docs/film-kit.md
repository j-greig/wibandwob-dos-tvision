# A film of the desk with one command

    python3 tools/film.py new   my-film              # a folder with film.py, 80 x 50 cells, that already plays
    python3 tools/film.py still my-film 0.5 4 9.2    # those seconds, and my-film/stills/sheet.png with all of them
    python3 tools/film.py film  my-film --voices     # my-film/film.mp4
    python3 tools/film.py check my-film
    python3 tools/film.py join  all.mp4 one/film.mp4 two/film.mp4

A fresh machine: `tools/cloud_setup.sh`, or `python3 -m pip install -r tools/requirements-film.txt` with ffmpeg and tmux.

- Everything a film makes is in its own folder, so two films do not touch each other.
- `film.py` says `SIZE`, `CELL`, `SECONDS`, `SEED`, `BARS`, `SMOOTH` and `LINES`, and has `script(d, f)`, which is called before every
  frame and gives the desk commands, and `sound(m)`. `DESK = {"texture": "░", "ground": (1, 0)}` sets anything else of `SteppedDesk`.
- The film is cut in parts and all parts are filmed at once, each on its own desk. So a script may depend on the frame number and on
  what it did before on `d`, and not on chance or on the time of day.
- `film --from 4 --to 9` makes only that piece.

## What is said

A `Line(from, to, who, words, x, y)` is a speech bubble whose tail points at x, y. Its letters are three cells wide (`big=1`, 23 to a line at 80
columns) or six (`big=2`, 11 to a line), because the desk's own letters are too small to read on a phone at 80 columns. A bubble that would not fit
stops the film with a message. `tools/film_bubble.py` has `say` and `hush` for use without the kit.

`--voices` has Wib and Wob speak their lines (`docs/voices.md`; fetch the voice once), one file a line in `my-film/voice/`. A changed line
gets a new file. Any other recording: put it there under the name `film_sound.spoken(folder, line)` gives, or use `m.file(path, at)`.

## Sound (`tools/film_sound.py`)

`m.tune("C4 E4 G4 - C5:2", at=0, beat=.25, wave="square")`, `m.note`, `m.noise`, `m.file`. `Mix.lines(lines, folder)` and `voices(lines, folder)` take
the lines and the folder, so they work for any film.

## check

- Words that a window or a sprite covers, with the time and the window (five looks a second).
- Flashing (`tools/film_check.py`, which takes any film file): more than three flashes in a second, light or red, as in WCAG 2.3.1. It is a help, not
  a certificate.
- Size, length, and whether the sound is silent or cut off. Exit 1 when the film flashes too much or its sound track is silent; covered words are only listed.

Test: `python3 tests/test_film_kit.py` (about 20 s).
