#!/usr/bin/env python3
"""Carry (docs/carry.md): the windows have weight, and what falls off decides who can see whom.

Starts its own desktop (tmux -L <name>) and stops it after. Binary: WWDOS_BIN. About 10 s.
"""

import os
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, Results  # noqa: E402

R = Results()
NAME = os.environ.get("CARRY_TEST_NAME", "carrytest")


def main():
    desk = Desk(NAME, cols=80, rows=50).start()
    state = lambda: desk.j("carry_state")
    step = lambda n: desk.j("carry_step", n=n)
    windows = lambda: {w["id"]: w for w in desk.j("get_state")["windows"]}
    try:
        before = desk.screen()
        for i in range(3):
            desk.ipc("create_window", type="text_view", path=os.path.abspath(__file__), x=5 + 20 * i, y=3 + i, w=18, h=8)
        home = windows()
        ids = list(home)

        print("\n[weight] they come down on the plank")
        desk.ipc("carry", on=1, pace=0, auto=0, wib=3, wob=3)
        step(200)
        s, w = state(), windows()
        bottoms = {w[i]["y"] + w[i]["h"] for i in ids}
        R.check(all(b["is"] == "carried" for b in s["windows"]) and len(s["windows"]) == 3, "all three are carried")
        R.check(max(bottoms) < 48 and s["sees"] is False, "above the floor, and in the way")
        step(100)
        R.check({i: (v["x"], v["y"]) for i, v in windows().items()} == {i: (v["x"], v["y"]) for i, v in w.items()}, "level, nothing slides")

        print("\n[slope] one end up, and they go to the other")
        desk.ipc("carry", wib=14, wob=0)
        step(40)
        R.check(sum(v["x"] for v in windows().values()) > sum(v["x"] for v in w.values()), "they slide right")
        step(400)
        R.check(any(b["is"] == "ahead" for b in state()["windows"]), "and off the end, ahead")

        print("\n[level] over the hills with the plank flat")
        desk.ipc("carry", level=1)
        slopes, feet = [], set()
        for _ in range(12):
            desk.ipc("carry", at=state()["at"] + 9)
            step(3)
            slopes.append(abs(state()["slope"]))
            feet.add((state()["wib"], state()["wob"]))
        R.check(max(slopes) < .02 and len(feet) > 2, f"level, though the ground is not: {max(slopes):.3f}, {len(feet)} heights")
        desk.ipc("carry", level=0, at=0)

        print("\n[off] with nothing between them they see each other")
        desk.ipc("carry", wib=3, wob=3)
        for i in ids:
            desk.ipc("carry_push", id=i, vx=0, vy=-10, drop=1)
        step(100)
        R.check(state()["sees"] is True, "they do")

        print("\n[mouth] moves, and the heads can be bright")
        desk.ipc("carry_say", who="wib", mouth="O")
        time.sleep(0.3)
        R.check(any("│  O  " in r for r in desk.screen()), "Wib's mouth is open")
        R.check(desk.ipc("carry_say", who="wib", mouth="OO").startswith("err"), "a mouth is one character")
        R.check(desk.ipc("carry_say", who="cat", mouth="O").startswith("err"), "and the cat keeps hers")

        print("\n[there] the walk ends at the house")
        desk.ipc("carry", pace=60)
        step(1000)
        R.check(state()["there"] is True, "they get there")

        print("\n[stop] everything goes back")
        desk.ipc("carry", on=0)
        now = windows()
        R.check(all((now[i]["x"], now[i]["y"]) == (home[i]["x"], home[i]["y"]) for i in ids), "each window is where it was")
        for i in ids:
            desk.ipc("close_window", id=i)
        time.sleep(0.5)
        floor = lambda rows: [r for r in rows[1:] if "Alt-X" not in r]  # the menu bar's face blinks, the status line has news
        R.check(floor(desk.screen()) == floor(before), "nothing is left on the floor")
    finally:
        desk.stop()
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)


if __name__ == "__main__":
    main()
