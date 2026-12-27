# Have you got your end

Wib and Wob carry every open window on a plank between them, through eight places to a new house. The pile stops them seeing each other until things fall off.

## Use

- Menu: View > Have You Got Your End (command 9981), again to stop. `carry on=1`.
- The windows on the desk become the load. Open another and it lands on top. Drag one and let go over the plank to put it back, or below the plank to leave it behind.
- Raise one end and things slide to the other. What goes off the left stays behind; what goes off the right rolls ahead and is on the new roof when they arrive.
- Stopping puts every window back where it was.

## Commands

- `carry on= wib= wob= level= pace= at= auto= down= asleep=`: `level=1` keeps the plank flat over the hills by itself, as far as 14 rows of difference. `wib` and `wob` are how high each holds their end, 0 to 14 rows. `pace` is cells in a second. `at` is where in the country. `auto=0` stops time, so they only move by `carry_step`. `down=1` puts the plank on the floor. `bright=1` fills their heads with pink and yellow, to be seen in a film.
- `carry_state`: where they are, both ends, the slope, `sees` (nothing is between them), and for each window whether it `is` carried, falling, behind or ahead.
- `carry_step n=`: moves on by n twenty-fifths of a second. With `pace=0 auto=0` a script gets the same journey every time.
- `carry_push id= vx= vy= drop=1`: a shove, or off the front.
- `carry_say who=wib|wob|cat says=`. `mouth=O` (wib or wob) moves a mouth and leaves the words.

## How it works

- `app/carry.cpp` moves the windows in fixed steps, so the result does not depend on the machine. A window is as heavy as it is wide.
- `app/carry_country.cpp` is the country: eight places, each with its own height, colours and drawings. `TWibWobBackground::floor` asks for it row by row.
- `carry::heard` gets "land X W", "off ahead|behind|front ID" (in the browser, its title), "bump wib|wob", "see 0|1", "place N", "there".
- Test: `python3 tests/resident/test_carry.py`, about 10 s.

## The page

- `kernel/build-web.sh`, then `python3 kernel/tools/make_page.py carry` writes `dist-web/carry.html`.
