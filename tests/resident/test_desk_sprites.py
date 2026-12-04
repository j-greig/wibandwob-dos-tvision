#!/usr/bin/env python3
"""Desk sprite tests: clipping to a window, air, crossing between two windows, a tween, frames.

Starts its own desktop (tmux -L <name>, socket /tmp/wibwob_<name>.sock) and stops it after.
Binary: WWDOS_BIN or build-resident/app/wwdos.

Usage:
    python3 tests/resident/test_desk_sprites.py
"""

import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from resident_lib import Desk, Results  # noqa: E402
import desk_actors  # noqa: E402

R = Results()


def rows(desk):
    time.sleep(0.4)   # the screen flushes on the app's next idle
    return desk.screen()


def term(desk, title, x, y, w=30, h=10):
    return json.loads(desk.ipc("open_terminal", exec='sh -c "sleep 600"', title=title, x=x, y=y, w=w, h=h))["id"]


def main():
    desk = Desk(os.environ.get("SPRITE_TEST_NAME", "spritetest")).start()
    try:
        a = term(desk, "A", 2, 1)
        b = term(desk, "B", 40, 1)
        time.sleep(1.0)

        print("\n[clip] a bound sprite is cut at its window's frame")
        desk.ipc("sprite", name="s", text="ABCDEFGH", win=a, x=24, y=2, fg=15)
        s = rows(desk)
        R.check("ABCD" in s[5] and "ABCDE" not in s[5], f"4 of 8 cells show inside A: {s[5][:50]!r}")
        R.check("EFGH" not in s[5], "no cell on the frame or the bare desk")

        print("\n[air] air=1 shows on the bare desk, air=2 over another window")
        desk.ipc("sprite", name="s", air=1)
        s = rows(desk)
        R.check("FGH" in s[5][32:40], f"cells past the frame show on the desk: {s[5][:50]!r}")
        desk.ipc("sprite", name="s", air=0)

        print("\n[cross] a figure walks out of A and into B")
        d = desk_actors.Desk(desk.sock)
        act = desk_actors.Actor(d, "walker", {"calm": "WXYZ"}, speed=60)
        act.put(a, 2, 5)
        act.walk(22)
        act.cross(b, "right")
        act.walk(6)
        s = rows(desk)
        R.check("WXYZ" in s[8][41:70] and "WXYZ" not in s[8][:33], f"walker is whole inside B: {s[8][:70]!r}")
        st = json.loads(desk.ipc("sprite_state"))
        names = sorted(x["name"] for x in st["sprites"])
        R.check(names == ["s", "walker"], f"no twin left behind: {names}")

        print("\n[tween] the app moves a sprite and reports it")
        desk.ipc("sprite", name="s", to_x=2, to_y=2, ms=300)
        st = json.loads(desk.ipc("sprite_state"))
        R.check(any(x["name"] == "s" and x["moving"] for x in st["sprites"]), "moving while the tween runs")
        time.sleep(0.6)
        st = json.loads(desk.ipc("sprite_state"))
        me = [x for x in st["sprites"] if x["name"] == "s"][0]
        R.check(not me["moving"] and me["x"] == 2, f"arrived: {me}")

        print("\n[follow] a bound sprite moves with its window and with the pan")
        desk.ipc("move_window", id=a, x=4, y=3)
        s = rows(desk)
        R.check("ABCDEFGH" in s[7], f"sprite followed the window: {s[7][:50]!r}")
        desk.ipc("pan", dx=2, dy=0)
        s2 = rows(desk)
        R.check(any("ABCDEFGH" in r for r in s2) and s2 != s, "sprite followed the pan")
        desk.ipc("pan_home")

        print("\n[clear]")
        desk.ipc("sprite_clear")
        s = rows(desk)
        R.check(not any("ABCDEFGH" in r or "WXYZ" in r for r in s), "no sprite cells after sprite_clear")
    except Exception as e:  # noqa: BLE001
        R.check(False, f"exception: {e!r}")
    finally:
        R.check(desk.alive(), "the desktop is still running")
        desk.stop()
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)


if __name__ == "__main__":
    main()
