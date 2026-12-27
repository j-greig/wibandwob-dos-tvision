# The sun

The desktop gets a sun. Every window casts a shadow on the floor that swings and stretches with the hour, and a snowman who can only stand in the shade has to get to the other side.

## Use

- Menu: View > Put The Sun On (command 9980), again to put it out. `sun on=1`.
- Move a window and its shade moves with it. The snowman walks through shade by himself, as near home as it goes.
- In the sun he drips; what he loses comes up as flowers. Out of water, he is gone.
- Scramble wants the sun and moves when the shade reaches her.
- At night the whole floor is shade. Small things live in the shade and are never seen in the sun.

## Commands

- `sun on= hour= rate= walk= home_x= home_y= label= words=`: `hour` is 0 to 24, `rate` hours in a second (0 holds it), `walk=1` lets them move by themselves, `label=0` hides the time, `words=0` what is said in the shade (it is only said where all of it fits).
- `sun_put who=snowman|wib|wob|cat x= y= says=`: x, y are the middle of the feet in world cells; giving one puts them there, `says=` alone does not. `gone=1`, `walking=1`, `asleep=1` (the cat). `water=0..100` for the snowman; `drip=1` turns the water he loses into flowers.
- `sun_state`: hour, how far shadows reach, water, flowers, `home`, and who is where with how much of them is in the shade.
- `sun_clear`: nobody and no flowers.

## How it works

- `app/sun.cpp`. `TWibWobBackground::floor` asks it for each row of the desktop background, so windows always cover the floor. Other windows, sprites and the wild are untouched.
- Sunrise is 6, sunset 20. Shadows reach furthest left at sunrise, almost straight down at 13, furthest right at sunset.
- A cell is in the shade when a step back along the light lands on a window. Nothing is stored, so any window works.
- While the sun is on, the windows' usual shadows are put away; they come back when it goes out.
- `sun::heard` gets "up", "down", "drip X", "home WATER", "gone", "cat X".
- Test: `python3 tests/resident/test_sun.py`, about 15 s.

## The page

- `kernel/build-web.sh`, then `python3 kernel/tools/make_page.py sun` writes `dist-web/sun.html`.
