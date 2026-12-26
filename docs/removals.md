# Pass the kitchen

A house in cross-section where every room is a real window. Nobody gets up: whoever wants a room asks, and it is carried to them. The shape of the house, the light and the sky follow the clock. Made for a television left on in a room.

## Use on the desk

- Menu: View > Pass the Kitchen. Off until turned on. Drag a room by any part of it; what is in the way moves.
- `removals on=1 seed=N at=UNIXTIME pace=1`; `open=1` starts from an empty desk, as the menu item does. Click a room's [■] to shut it. `at` and `pace` give it another clock (`pace=60` is an hour a minute; people keep their own speed).
- `removals_ask room=kitchen who=wib|wob|scramble`, `removals_shape shape=dawn|work|lunch|sunset|supper|night|mirror|us|tall|long|gap|open|cascade|flat|close|plug|unplug`, `removals_pause low= high=` (seconds between things).
- `removals_state`: JSON of every room, the hour and the camera (`view`: left, top, width in desk cells). `removals_keep` and `removals_restore text=` carry a house from one run to the next; the desk keeps it in `WWDOS_HOME/REMOVALS.TXT`.
- 320 x 90 is the size it is drawn for: 20 rooms, 11 modules by 6. A smaller desk gets fewer rooms.

## Use on a television

- `kernel/build-web.sh`, then `python3 kernel/tools/make_telly.py` writes `dist-web/telly.html`: one file, no network.
- Open it in a browser on whatever feeds the television. The first click starts the sound and fills the screen.
- Keys: `f` whole screen, `s` sound, `c` the camera stays wide, `0` to `9` ask for a room.
- Letters are drawn at the screen's own pixels: 12 x 24 at 3840 x 2160, 6 x 12 at 1920 x 1080. The camera has two sizes and cuts between them.
- Address options: `?at=UNIXTIME&pace=60&seed=5`, `camera=0`, `quiet=1` (no hint), `low=2&high=6`, `open=0` (no empty desk and title at the start).
- The house is kept in localStorage every 20 seconds.

## What happens

- Asks (`app/removals/script.h`): who, which hours, which room, why, what is passed through, what is said after. The sentence is typed as "put Kitchen and List side by side" and read by the desk's own small model (`docs/ask.md`).
- Set hours: dawn, work, lunch, sunset, supper, night. Every 10 to 20 minutes in the day, a shape or a desk move for no reason; the first comes after 4 minutes.
- Between two and three in the afternoon the garden goes to Gary. At half past three at night the house turns round.

## Moves that show they are windows (320 columns only)

- `open`: an empty desk, the title in an About box, the rooms open one by one in a cascade, Window > Tile.
- `cascade`: Window > Cascade by a visible pointer, then Tile.
- `close`: the pointer clicks the [■] of a room with nobody in it; it is opened again from the menu.
- `plug`: the same, but a calculator goes in the hole and stays until `unplug`. It works out four steps for every room moved.
- `flat`: every room rolls up to its title bar, then Tile.
- The menu and the About box are drawn by `House::overs()`, a copy of the desk's Window menu. Change `House::menu()` when that menu changes.

## How it works

- `app/removals/house.*` plans, lights and directs, and knows no Turbo Vision; `draw.cpp` draws a room, the outside or everything into cells. `app/removals.cpp` puts them in windows.
- Rooms are text in `app/removals/rooms.txt`. After an edit: `python3 app/removals/embed.py`.
- Light goes through open doors by a line from the lamp to the cell, so a room carried next to a lit one is lit by it.
- `heardOutside` gets each event as words (`lift kitchen 2`, `dock kitchen 2`, `say wib ...`, `shot pair studio kitchen`).
- `kernel/pages/telly-sound.js`: each room has a part, and you hear the rooms Wib and Wob are next to.

## Test

- `WWDOS_BIN=... python3 tests/resident/test_removals.py` (4 min, own desk).
