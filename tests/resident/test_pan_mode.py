#!/usr/bin/env python3
"""Pan mode tests: socket pan commands, get_state world fields, off-screen windows, the person's gestures.

Starts its own desktop (tmux -L <name>, socket /tmp/wibwob_<name>.sock) and stops it after.
Binary: WWDOS_BIN or build-resident/app/wwdos. Name: PAN_TEST_NAME (default pantest).

Usage:
    python3 tests/resident/test_pan_mode.py
"""

import os
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, Results  # noqa: E402

R = Results()


def pos(desk):
    return {i: (w["x"], w["y"]) for i, w in desk.windows().items()}


def row_has(desk, y, text):
    time.sleep(0.25)   # the screen flushes on the app's next idle
    rows = desk.screen()
    return y < len(rows) and text in rows[y]


def test_socket(desk):
    print("\n[socket] pan, pan_to, pan_home, pan_state")
    desk.ipc("close_all")
    a = desk.editor(2, 1, 30, 8, "PanA")
    b = desk.editor(40, 4, 30, 8, "PanB")
    c = desk.editor(80, 10, 30, 8, "PanC")
    home = pos(desk)
    st = desk.j("pan_state")
    R.check(st["x"] == 0 and st["y"] == 0, f"camera starts at home: {st}")
    R.check(st["world_bounds"] == {"x": 2, "y": 1, "w": 108, "h": 17}, f"world bounds cover the three windows: {st['world_bounds']}")
    R.check(row_has(desk, 2, "PanA"), "PanA's title is on screen row 2 before the pan")

    st = desk.j("pan", dx=10, dy=-3)
    R.check(st["x"] == 10 and st["y"] == -3, f"pan dx=10 dy=-3 sets the offset: {st['x']},{st['y']}")
    moved = pos(desk)
    R.check(all(moved[i] == (home[i][0] - 10, home[i][1] + 3) for i in (a, b, c)), f"every window moved by -dx,-dy: {moved}")
    s = desk.state()
    R.check(s.get("pan") == {"x": 10, "y": -3}, f"get_state carries pan: {s.get('pan')}")
    R.check(all(w["world_x"] == w["x"] + 10 and w["world_y"] == w["y"] - 3 for w in s["windows"]), "get_state world_x/world_y = screen + offset")
    R.check(desk.j("pan_state")["world_bounds"]["x"] == 2, "world bounds do not change when the camera moves")
    R.check(row_has(desk, 5, "PanA") and not row_has(desk, 2, "PanA"), "on screen, PanA's title moved from row 2 to row 5")
    R.check(any("PAN 10,-3" in r for r in desk.screen()[-2:]), "status line shows PAN 10,-3")

    desk.j("pan_home")
    R.check(pos(desk) == home, "pan_home restores every window's position")
    R.check(not any("PAN " in r for r in desk.screen()[-2:]), "status indicator gone at home")

    # A window pushed wholly off screen stays alive and comes back.
    desk.j("pan_to", x=-400, y=0)
    s = desk.windows()
    R.check(len(s) == 3, "all three windows survive with the camera 400 cells away")
    R.check(all(w["x"] >= 160 for w in s.values()), f"every window is off screen to the right: {[w['x'] for w in s.values()]}")
    time.sleep(0.3)
    R.check(not any("PanA" in r or "PanB" in r or "PanC" in r for r in desk.screen()), "no window title is on screen")
    desk.ipc("get_state")
    time.sleep(0.3)
    R.check(desk.alive(), "the desktop runs with every window off screen")
    desk.j("pan_to", x=0, y=0)
    R.check(pos(desk) == home and row_has(desk, 2, "PanA"), "pan_to 0,0 brings them back to their places")


def test_person(desk):
    print("\n[person] Alt+drag, Alt+wheel, Alt-Home, plain drag")
    desk.ipc("close_all")
    a = desk.editor(2, 1, 30, 8, "PanA")
    home = pos(desk)[a]
    # Plain left drag on empty desk: no pan.
    desk.person_mouse("down", 100, 30)
    desk.person_mouse("drag", 90, 25)
    desk.person_mouse("up", 90, 25)
    time.sleep(0.3)
    R.check(desk.j("pan_state")["x"] == 0, "a plain drag on empty desk does not pan")
    # Alt + left drag on empty desk (SGR meta bit = 8): drag left 10, up 4 -> camera moves right 10, down 4.
    desk.person_text("\x1b[<8;101;31M")
    time.sleep(0.05)
    desk.person_text("\x1b[<40;96;29M")
    time.sleep(0.05)
    desk.person_text("\x1b[<40;91;27M")
    time.sleep(0.05)
    desk.person_text("\x1b[<8;91;27m")
    time.sleep(0.3)
    st = desk.j("pan_state")
    R.check((st["x"], st["y"]) == (10, 4), f"Alt+drag pans by the drag distance: {st['x']},{st['y']}")
    R.check(pos(desk)[a] == (home[0] - 10, home[1] - 4), "the window moved with the ground")
    # Alt + wheel down (65 + 8): vertical pan.
    desk.person_text("\x1b[<73;100;30M")
    time.sleep(0.3)
    st2 = desk.j("pan_state")
    R.check(st2["y"] == st["y"] + 3 and st2["x"] == st["x"], f"Alt+wheel down pans down 3: {st2['x']},{st2['y']}")
    # Alt + horizontal wheel right (67 + 8). tmux drops Shift+wheel, so Alt+Shift+wheel is not sent here.
    desk.person_text("\x1b[<75;100;30M")
    time.sleep(0.3)
    st3 = desk.j("pan_state")
    R.check(st3["x"] == st2["x"] + 6, f"Alt+horizontal wheel pans right 6: {st3['x']},{st3['y']}")
    desk.person_keys("M-Home")
    time.sleep(0.3)
    R.check(desk.j("pan_state")["x"] == 0 and pos(desk)[a] == home, "Alt-Home returns home")


def test_resize(desk):
    print("\n[terminal] a resize keeps every window's size and place")
    import subprocess
    desk.ipc("close_all")
    desk.ipc("pan_home")
    desk.editor(2, 1, 30, 8, "KeepA")
    b = desk.editor(90, 20, 40, 12, "KeepB")
    desk.ipc("resize_window", id=b, width=60, height=70)   # taller than the desk
    R.check(desk.windows()[b]["h"] == 70, "a window can be taller than the desk")
    def rects():
        return {i: (w["x"], w["y"], w["w"], w["h"]) for i, w in desk.windows().items()}
    before = rects()
    for cols, rows in ((110, 34), (200, 60), (160, 50)):
        subprocess.run(["tmux", "-L", desk.name, "resize-window", "-t", desk.name, "-x", str(cols), "-y", str(rows)], check=True)
        time.sleep(0.8)
        desk.ipc("pan_state")   # any event after the resize puts the bounds back
        time.sleep(0.3)
        R.check(rects() == before, f"windows unchanged at {cols}x{rows}: {rects()}")


def main():
    desk = Desk(os.environ.get("PAN_TEST_NAME", "pantest")).start()
    try:
        test_socket(desk)
        test_person(desk)
        test_resize(desk)
    except Exception as e:  # noqa: BLE001
        R.check(False, f"exception: {e!r}")
    finally:
        R.check(desk.alive(), "the desktop is still running")
        desk.stop()
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)


if __name__ == "__main__":
    main()
