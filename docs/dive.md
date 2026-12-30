# Breathe in

Wib and Wob go down into the sea in a window full of air. The window keeps Boyle's law: half the room at 10 metres, a third at 20, a tenth at 90. What they say has to fit in it, so words go as it sinks and come back as it rises.

## Use

- Menu: View > Breathe In (command 9982), again to stop. `dive on=1`.
- Every other window on the desk shrinks by the same law where it stands, down to 16 by 6.
- Stopping takes the sea away and puts every window back.

## Commands

- `dive on= to= rate= stay= at= air= eye= inside= breath= asleep= auto=`: `to` is a depth in metres and `rate` metres a second. `stay=1` stops about here. `at` is there at once. `air` is how many roomfuls there are: with 6 the room is larger than the desk at the surface. `eye` opens the eye of the enormous one, 0 to 1; `inside=1` puts it in the room. `breath=1` sends up bubbles. `auto=0` stops time, so things only move by `dive_step`.
- `dive big=1`: letters of 3 by 5 cells, to be read in a film. One of them speaks at a time. `light=15` makes the room white, and Wob yellow.
- `dive_state`: depth, air, the room's place and size, and the words of each that still fit.
- `dive_step n=`: moves on by n twenty-fifths of a second. With `auto=0` a script gets the same journey every time.
- `dive_say who=wib|wob|cat|sea says= keep=`: `keep` lists the words that go last, the very last first. The sea's letters stand a long way apart. `mouth=O` moves a mouth and leaves the words.

## How it works

- `app/dive.cpp` draws the sea through `TWibWobBackground::floor` and the room in a window of its own (type `room`), which may be smaller or larger than other windows can be.
- `dive::fewer(sentence, n)` keeps the n words a sentence would miss most, in order. `dive::fit(sentence, columns, rows)` keeps as many as wrap into the space.
- `dive::heard` gets "metres N" every ten, "lose|find wib|wob WORD", "there N".
- Test: `python3 tests/resident/test_dive.py`, about 6 s.

## The page

- `kernel/build-web.sh`, then `python3 kernel/tools/make_page.py dive` writes `dist-web/dive.html`.
