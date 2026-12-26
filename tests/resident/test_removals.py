#!/usr/bin/env python3
"""Pass the kitchen (docs/removals.md): rooms are windows, and one that is asked for ends up beside whoever asked.

Starts its own desktops (tmux -L <name>) and stops them after. Binary: WWDOS_BIN. About 4 min.
"""

import os
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, Results, wait  # noqa: E402

R = Results()
NAME = os.environ.get("REMOVALS_TEST_NAME", "removalstest")
NOON = 1798286400  # 26 Dec 2026, 12:00 UTC


def overlaps(rooms):
    """Pairs of rooms, none of them in the air, that stand on the same cells."""
    out = []
    for i, a in enumerate(rooms):
        for b in rooms[i + 1:]:
            if a["x"] < b["x"] + b["w"] and b["x"] < a["x"] + a["w"] and a["y"] < b["y"] + b["h"] and b["y"] < a["y"] + a["h"]:
                out.append((a["name"], b["name"]))
    return out


def beside(rooms, a, b):
    r = {x["name"]: x for x in rooms}
    a, b = r[a], r[b]
    return a["floor"] == b["floor"] and (a["x"] + a["w"] == b["x"] or b["x"] + b["w"] == a["x"])


def main():
    desk = Desk(NAME, cols=320, rows=90, env={"TZ": "UTC"}).start()
    state = lambda: desk.j("removals_state")
    settled = lambda: (lambda s: s if not s["busy"] and not s["carried"] else None)(state())
    try:
        print("\n[the house] every room is a window of the desk")
        s = desk.j("removals", on=1, at=NOON, seed=3)
        R.check(len(s["rooms"]) == 20 and not overlaps(s["rooms"]), f"{len(s['rooms'])} rooms, none on top of another {overlaps(s['rooms'])}")
        titles = {w["title"] for w in desk.j("get_state")["windows"]}
        R.check({"Kitchen", "Bath", "Boiler"} <= titles, "and the desk lists them")
        desk.ipc("removals_pause", low=600, high=600)

        print("\n[asking] the room comes to whoever asked")
        for room, who in (("bath", "wib"), ("kitchen", "wob"), ("library", "wib"), ("clock", "wob")):
            here = state()[who]
            desk.ipc("removals_ask", room=room, who=who)
            time.sleep(1)
            s = wait(settled, 40)
            R.check(bool(s) and beside(s["rooms"], here, room) and s[who] == here, f"{room} is beside {who}, who has not moved")
            R.check(bool(s) and not overlaps(s["rooms"]), "and every room has a place of its own")

        print("\n[by hand] a room can be picked up and put down")
        s = state()
        top = max(s["rooms"], key=lambda r: (r["floor"], r["x"]))
        x, y = top["x"] + 10, top["y"] + 1
        desk.person_mouse("down", x, y + 1)
        for k in range(1, 12):
            desk.person_mouse("drag", x - k * 6, y + 1)
            time.sleep(0.03)
        desk.person_mouse("up", x - 66, y + 1)
        time.sleep(0.5)
        s = wait(settled, 20)
        now = next(r for r in s["rooms"] if r["name"] == top["name"])
        R.check((now["x"], now["y"]) != (top["x"], top["y"]) and not overlaps(s["rooms"]), f"{top['name']} went from {top['x']} to {now['x']}")

        print("\n[they are windows] shut, plugged with a calculator, all over the desk, rolled up, and a house again after")
        whole = lambda: (lambda s: s if not s["busy"] and not any(r["hand"] or r["shut"] for r in s["rooms"]) and not overlaps(s["rooms"]) else None)(state())
        for shape, half in (("close", lambda s: any(r["shut"] for r in s["rooms"])),
                            ("plug", lambda s: any(r["plugged"] for r in s["rooms"])),
                            ("unplug", lambda s: not any(r["plugged"] for r in s["rooms"])),
                            ("cascade", lambda s: all(r["hand"] == 4 for r in s["rooms"])),
                            ("flat", lambda s: all(r["down"] == 0 for r in s["rooms"]))):
            wait(settled, 30)
            desk.ipc("removals_shape", shape=shape)
            R.check(bool(wait(lambda: half(state()), 40)), f"{shape}: half way through it is one")
            R.check(bool(wait(whole, 60)), f"{shape}: and then it is a whole house")
        desk.ipc("removals", on=0)
        desk.ipc("removals", on=1, at=NOON, seed=3, open=1)
        R.check(all(r["shut"] for r in state()["rooms"]), "open: it starts as an empty desk")
        R.check(bool(wait(whole, 60)), "open: and then it is a whole house")

        print("\n[off] nothing is left")
        desk.ipc("removals", on=0)
        time.sleep(0.4)
        R.check(not desk.j("get_state")["windows"], "every room is gone")
    finally:
        desk.quit()
    small = Desk(NAME + "s", cols=80, rows=50, env={"TZ": "UTC"}).start()
    try:
        print("\n[a small desk] has a small house")
        s = small.j("removals", on=1, at=NOON, seed=3)
        R.check(3 <= len(s["rooms"]) < 12 and not overlaps(s["rooms"]), f"{len(s['rooms'])} rooms")
    finally:
        small.quit()
    return R.finish()


if __name__ == "__main__":
    sys.exit(main())
