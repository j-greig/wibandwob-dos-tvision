# The wild

A desktop left alone goes back to nature. Words come loose from the open windows, land on window tops or the desk's floor and grow into plants drawn in their own letters. No window's text is changed: a gap is drawn over the word, and the word goes home when its plant dies.

## Use

- Menu: View > Leave It Alone (command 9978). Off until turned on.
- `wild on=1 speed=1 skip=DAYS date=YYYY-MM-DD sky=auto|clear|rain|snow|wind still=SECONDS seed=N`
  - `speed`: wild minutes in a real minute. `172800` is a month in 15 seconds.
  - `skip`: lives through that many days at once. `date` is applied after `skip`.
  - `still`: seconds without the person's hand before words come loose.
- `wild_state`: JSON of the date, sky, creatures and every plant.
- `wild_loose word= id= row= col= to=WINDOW|floor at=COLUMN as=grass|mushroom|flower|fern|vine|tree|pine now=1`: one word, by hand.
- `wild_home word= id= row= col=`: sends words home and takes their plants away. `wild_state` gives each word's row and column.
- `wild_cross word=long with=have`: the two, both out, make a third at once (love). By itself a crossing is a matter of chance: a bee, or years.
- `wild_visit who=bird|bee|snail|deer`, `wild_harvest` (every flower so far, in the answer as `flowers` and as HERBARIUM.TXT; `open=0` opens no window).
- `wild_clear`: as if it had never been wild, and the calendar is back where `date=` last put it (today, if it never did): `wild_clear`, `wild seed=N skip=90` lives the same summer again.
- `WWDOS_WILD=1|0` turns it on or off at the start.

## How it works

- Two clocks: flights, rain and creatures run on real seconds, growth on wild minutes.
- Kind depends on how long the desk has been alone: grass in minutes, flowers in days, trees in months.
- `WILD.TXT` in `WWDOS_HOME` keeps it. Time while the program was closed is worked out 1.5 s after the start, when the windows are back.
- Drawing: `sprites::layer` puts cells behind the sprites and in front of the windows; `sprites::underneath()` reads the screen without them. The `expect` character in a cell keeps a gap from covering text that has since moved.
- `wild::heard` gets each event as words ("sow kettle flower 24 13"); a film made with `desk_record` holds the same words as marks, for making its sound.

## The page

- `kernel/build-web.sh`, then `python3 kernel/tools/make_page.py wild` writes `dist-web/wild.html`: notes on a desk, a place to write one, a month away in 15 seconds, sound. It keeps the desk in the browser's localStorage and grows between visits.
- `app/web/page_bridge.h`: how a page hands the browser desktop files and commands and hears back.

## Test

- `WWDOS_BIN=... python3 tests/resident/test_wild.py` (25 s, own desk; `WILD_TEST_NAME` when others run it too).
