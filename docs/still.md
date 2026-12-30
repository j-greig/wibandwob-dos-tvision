# Stand still very fast

Nothing on the floor of the desk moves while it can be seen. What a window has covered is somewhere else once the window has gone by, so Wib and Wob travel by standing still.

## Use

- Menu: View > Stand Still Very Fast (command 9983), again to stop. `still on=1`.
- Drag any window about. When nine tenths of what can be seen is the next picture, they are there, and the window starts to leave the one after that.
- With nothing going past for 9 seconds, the number 9 bus comes and changes all of it.

## Commands

- `still on= picture= auto= folk= words=`: `picture` starts at one of the ten; `auto=0` keeps the bus away. `folk=0` leaves Wib, Wob and the cat out of the pictures and `words=0` their lines, for a film that brings its own. Off and on again puts them back.
- `still_state`: the picture, its two lines, `changed` (how much of what can be seen is the next picture), `hidden` (how much of the desk is covered).
- `still_pass w= way= rate=`: sends the bus. `way=-1` is from the right; `rate` is columns a second.
- `still_blink`: eyelids shut over the floor for a moment. Everything is covered at once, so one blink is one picture.

## How it works

- `app/still.cpp` keeps the number of the picture each cell shows, and paints through `TWibWobBackground::floor`. The floor asks where the windows are before it draws, so a cell is never drawn as it was before the window went over it.
- A window that jumps counts as having passed over what is between.
- The pictures are a table (`kPictures`): a place, where they stand, two lines and the cat. A new one is a row, and a `Land` with its `scenery` when the place is new.
- `app/cell_canvas.h` is the canvas it shares with `dive.cpp`.
- `still::heard` gets "change CELLS COLUMN", "there N NAME", "bus", "shut", "open".
- Test: `python3 tests/resident/test_still.py`, about 10 s.

## The page

- `kernel/build-web.sh`, then `python3 kernel/tools/make_page.py still` writes `dist-web/still.html`. The blink button works once they have reached the moon.
