#!/usr/bin/env python3
"""The sun (docs/sun.md): shade follows the windows and the hour, and the snowman keeps to it.

Starts its own desktop (tmux -L <name>) and stops it after. Binary: WWDOS_BIN. About 15 s.
"""

import os
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, Results  # noqa: E402

R = Results()
NAME = os.environ.get("SUN_TEST_NAME", "suntest")


def wait(check, seconds=8):
    end = time.time() + seconds
    while time.time() < end:
        if check():
            return True
        time.sleep(0.2)
    return False


def main():
    desk = Desk(NAME, cols=100, rows=50).start()
    state = lambda: desk.j("sun_state")
    shade = lambda x, y: (desk.ipc("sun_put", who="wib", x=x, y=y), state()["wib"]["shade"])[1]
    try:
        before = desk.screen()
        desk.ipc("create_window", type="text_view", path=os.path.abspath(__file__), x=40, y=10, w=20, h=10)
        wid = desk.j("get_state")["windows"][-1]["id"]

        print("\n[shade] it goes round with the hour")
        desk.ipc("sun", on=1, hour=8, rate=0, walk=0)
        R.check(shade(34, 20) == 1 and shade(66, 20) == 0, "in the morning it lies to the left")
        desk.ipc("sun", hour=18)
        R.check(shade(34, 20) == 0 and shade(66, 20) == 1, "in the evening to the right")
        desk.ipc("move_window", id=wid, x=10, y=10)
        R.check(shade(66, 20) == 0 and shade(36, 20) == 1, "it goes where the window goes")
        desk.ipc("sun", hour=22)
        R.check(shade(90, 45) == 1, "at night it is everywhere")

        print("\n[sun] the snowman drips in it, and that comes up as flowers")
        desk.ipc("sun_put", who="wib", gone=1)
        desk.ipc("sun", hour=12, walk=0)
        desk.ipc("sun_put", who="snowman", x=80, y=40, water=100)
        desk.ipc("sun_put", who="snowman", water=60, drip=1)
        s = state()
        R.check(s["flowers"] == 20 and s["water"] == 60, "40 of his water is 20 flowers")

        print("\n[walk] he makes for the shade, and then for home")
        desk.ipc("move_window", id=wid, x=60, y=24)
        desk.ipc("sun", hour=12, walk=1, home_x=70, home_y=28)
        R.check(wait(lambda: state()["home"], 25), "he gets home under the window")
        R.check(state()["water"] < 60, "and lost some on the way")
        desk.ipc("sun_put", who="snowman", says="")
        R.check(state()["snowman"] is None, "and stays there when only spoken to")

        print("\n[cat] she wants the sun")
        desk.ipc("sun_put", who="cat", x=70, y=30)
        R.check(wait(lambda: state()["cat"]["shade"] == 0), "she leaves the shade")

        print("\n[off] the desktop is as it was")
        desk.ipc("sun", on=0)
        desk.ipc("close_window", id=wid)
        floor = lambda rows: [r for r in rows[1:] if "Alt-X" not in r]  # the menu bar's face blinks, the status line has news
        R.check(wait(lambda: floor(desk.screen()) == floor(before), 3), "nothing is left on the floor")
    finally:
        desk.stop()
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)


if __name__ == "__main__":
    main()
