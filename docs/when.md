# The same spot, another time

Every window titled "here" looks at one place, at one of sixteen ages. The place is fixed to the desk: moving a window looks along it, and two windows side by side join up.

## Use

- Menu: The Same Spot, Another Time (command 9979). `open_when age= x= y= w= h= [place_x= place_y=]`: `place_x`, `place_y` look that many cells further along, and down, than where the window stands.
- Ages, in order: `hot swamp neck light ice stones castle halt tuesday now minute flood forest sand sun after`.
- Turn a window: ◄ ► on its bottom edge, a drag along that edge, the wheel, or the left and right keys.
- Leave a word (10 letters at most): type it, then Enter or a click on the ground. Every later age knows it, each in its own way; no earlier age does. The latest word left before an age is the one it knows.

## Commands

- `when_turn id= age=` or `by=N`. No `id=` means the window in front.
- `when_leave word= age= x=`, `when_clear`.
- `when_put who=wib|wob age= x= says= walking=1`, or `gone=1`: one of the two waits at that age.
- `when_state`: JSON of the windows, words, who is waiting, `front` and `met`.
- An age that does not exist is an error and changes nothing.

## How it works

- `app/when_place.cpp` draws an age into cells and knows no Turbo Vision. x 0 is the middle of the desk, y 0 the ground beside the stone.
- `app/when_window.cpp` is the window. All of them read one clock, so they move together.
- Where two windows overlap, whoever waits in either is in both. `met` is true when Wib's and Wob's spots are both inside one overlap.
- `when::heard` gets each event as words ("turn castle", "leave kettle neck", "meet halt", "part", "cat ice"); `desk_record` holds them as marks.

## The page

- `kernel/build-web.sh`, then `python3 kernel/tools/make_page.py when` writes `dist-web/when.html`.

## Test

- `WWDOS_BIN=... python3 tests/resident/test_when.py` (15 s, own desk; `WHEN_TEST_NAME` when others run it too).
