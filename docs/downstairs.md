# Downstairs

Every window is the roof of a building, and the floor of the desk is the street between them. Wib and Wob walk about down there. Another window shows what Wib sees.

## Use

- Menu: Tools > Desk things > Downstairs, again to put it away. `downstairs on=1`.
- Tools > Desk things > What Wib sees down there opens an `eyes` window. It is a building too.
- Drag a window and its building goes with it. The window in front is the tallest.
- In the `eyes` window the arrow keys walk Wib and turn, PgUp and PgDn look up and down. Wob follows. After 12 seconds without a key they walk by themselves again.
- Shut the two of them in with windows and they look up. The arrow up there is the mouse pointer.

## Commands

- `downstairs on= hour= rate= walk= toggle=`: `hour` is 0 to 24 (15 at the start), `rate` hours in a second (0 holds it), `walk=0` has them stand.
- `downstairs_state`: where they are in desk cells, `facing` in degrees (0 right, 90 down the screen), `sees` (the windows Wib can see, nearest first), `boxed` (shut in), `indoors` (no street left), `says`.
- `downstairs_walk go= turn= look=`: walks Wib as the arrow keys do: columns forward, degrees right, degrees up.
- `downstairs_put x= y= face=`: stands them somewhere. An error when a building is there.
- `downstairs_paint id=w3 colour=red`: the walls of that window's building; also `stone`, `blue`, `green`, `cyan`, `magenta`, `yellow`. The same colour in the window makes the two easy to match.
- `downstairs pen=1`: the street from above drawn with characters on black: dots where the sun is, strokes in the shade. `people=0`: nobody down there, and no lamp, for a film with its own figures.
- `downstairs hush=1`: they say nothing of their own. `downstairs_put wob_x= wob_y=`: Wob stands apart. Places may be between two cells, for a walk made by a script.
- `open_eyes x= y= w= h=`.

## How it works

- `app/downstairs.cpp`, a desk feature. It paints through `TWibWobBackground::floor` and passes a row on to whoever was there before when it is off.
- The desk is seen from 230 units above its middle; a unit is one column, or half a row. A window stays where it is on the screen at the height of its roof, so its walls lean in towards the middle.
- `surface()` colours a point: sun, how much sky it can see, windows and lit rooms. The view from above and the `eyes` view both use it.
- `survey()` keeps every cell of the street until a window or the sun moves. `lamp()` adds their own light each tick: a cone that walls stop.
- The usual window shadows are put away while it is on.
- A tick is 80 ms. A 160 by 50 desk with six windows takes about 2 ms a frame.
- Tests: `python3 tests/resident/test_downstairs.py`, about 5 s.

## The page

- `kernel/build-web.sh`, then `python3 kernel/tools/make_page.py downstairs` writes `dist-web/downstairs.html`: walking buttons for a thumb, day and night, and windows that land beside them.
