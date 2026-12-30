#!/usr/bin/env python3
"""Dive (docs/dive.md): the room keeps Boyle's law, and what they say is cut to fit it.

Starts its own desktop (tmux -L <name>) and stops it after. Binary: WWDOS_BIN. About 6 s.
"""

import os
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, Results  # noqa: E402

R = Results()
NAME = os.environ.get("DIVE_TEST_NAME", "divetest")
SAYS = "it's ever so nice to be going somewhere with you for once"


def main():
    desk = Desk(NAME, cols=80, rows=50).start()
    state = lambda: desk.j("dive_state")
    area = lambda: state()["room"][2] * state()["room"][3]
    floor = lambda rows: [r for r in rows[1:] if "Alt-X" not in r]  # the menu bar's face blinks, the status line has news
    try:
        before = floor(desk.screen())
        desk.ipc("create_window", type="text_view", path=os.path.abspath(__file__), x=2, y=2, w=30, h=16)
        mine = desk.j("get_state")["windows"][0]
        desk.ipc("dive", on=1, auto=0)
        desk.ipc("dive_say", who="wib", says=SAYS, keep="you with")

        print("\n[law] half the room at ten metres, a third at twenty")
        top = area()
        said = {}
        for metres, part in ((10, 2), (20, 3), (30, 4), (90, 10)):
            desk.ipc("dive", at=metres)
            R.check(abs(area() * part / top - 1) < 0.12, f"{metres} m: 1/{part}")
            said[metres] = state()["wib"]

        print("\n[words] fewer of them, and the right ones last")
        R.check(len(said[10].split()) == 12, "all twelve words fit at ten metres")
        R.check(len(said[90].split()) < 8, "not at ninety")
        desk.ipc("dive", at=270)
        R.check(state()["wib"] == "you", "at the bottom there is one")
        small = [w for w in desk.j("get_state")["windows"] if w["id"] == mine["id"]][0]
        R.check(small["w"] < 30 and small["h"] < 16, "the other window is squeezed too")

        print("\n[up] more air, more room")
        desk.ipc("dive", to=0, rate=60, air=6)
        desk.ipc("dive_step", n=900)
        R.check(state()["depth"] == 0 and area() > 5 * top, "the room is bigger than the desk")
        R.check(len(state()["wib"].split()) == 12, "and every word is back")

        print("\n[big] letters of 3 by 5 cells, one of them speaking at a time")
        desk.ipc("dive", at=0, air=1.2, big=1, light=15)
        desk.ipc("dive_step", n=400)
        desk.ipc("dive_say", who="wib", says="i love you but you left the oven on", keep="you love i oven left the")
        R.check(len(state()["wib"].split()) == 9 and not state()["wob"], "all nine words at the top, and Wob is quiet")
        desk.ipc("dive", at=45)
        R.check(state()["wib"] == "love you", f"two at 45 metres: {state()['wib']}")
        desk.ipc("dive", at=62)
        R.check(state()["wib"] == "you", "one at 62")
        desk.ipc("dive_say", who="wib", mouth="O")
        R.check(state()["wib"] == "you", "a mouth moves and the words stay")
        R.check(desk.ipc("dive_say", who="wib", mouth="OO").startswith("err"), "a mouth is one character")

        print("\n[stop] everything goes back")
        desk.ipc("dive", on=0)
        now = desk.j("get_state")["windows"]
        R.check([(w["x"], w["y"], w["w"], w["h"]) for w in now] == [(mine["x"], mine["y"], mine["w"], mine["h"])], "one window, where it was")
        desk.ipc("close_window", id=mine["id"])
        time.sleep(0.5)
        R.check(floor(desk.screen()) == before, "and no sea")
    finally:
        desk.stop()
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)


if __name__ == "__main__":
    main()
