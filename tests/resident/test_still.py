#!/usr/bin/env python3
"""Still (docs/still.md): the floor only changes where a window has covered it.

Starts its own desktop (tmux -L <name>) and stops it after. Binary: WWDOS_BIN. About 10 s.
"""

import os
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, Results  # noqa: E402

R = Results()
NAME = os.environ.get("STILL_TEST_NAME", "stilltest")


def main():
    desk = Desk(NAME, cols=80, rows=50).start()
    state = lambda: desk.j("still_state")
    floor = lambda: [r for r in desk.screen()[1:] if "Alt-X" not in r]  # the menu bar's face blinks, the status line has news

    def until(what, seconds=8):
        end = time.time() + seconds
        while time.time() < end:
            if what():
                return True
            time.sleep(0.1)
        return False

    try:
        before = floor()
        desk.ipc("still", on=1, auto=0)
        time.sleep(0.4)
        first = floor()

        print("\n[still] nothing moves while it can be seen")
        time.sleep(1.5)
        R.check(floor() == first and any("are we going anywhere?" in r for r in first), "the first picture stays as it is")

        print("\n[a window] only what it covered is different")
        desk.ipc("create_window", type="text_view", path=os.path.abspath(__file__), x=0, y=0, w=20, h=20)
        mine = desk.j("get_state")["windows"][0]["id"]
        time.sleep(0.3)
        desk.ipc("move_window", id=mine, x=50, y=0)
        time.sleep(0.4)
        now = floor()
        s = state()
        R.check(0.2 < s["changed"] < 0.6, f"a jump counts as passing over what is between ({s['changed']:.2f})")
        R.check(now[25:] == first[25:], "the rows it never covered are the same")
        R.check(now[:19] != first[:19], "the ones it covered are not")
        R.check(s["name"] == "field", "they are not there yet")
        desk.ipc("close_window", id=mine)

        print("\n[the bus] covers everything once")
        desk.ipc("still_pass", rate=200)
        R.check(state()["bus"], "it comes")
        R.check(until(lambda: state()["name"] == "dusk" and not state()["bus"]), "and they are in the next picture")
        time.sleep(0.3)
        R.check(any("it's got late." in r for r in floor()), "which says so")
        R.check(desk.j("get_state")["windows"] == [], "and no window is left")

        print("\n[a blink] covers everything at once")
        desk.ipc("still_blink")
        R.check(until(lambda: state()["name"] == "town" and not state()["blinking"]), "one blink, one picture")
        desk.ipc("still", picture=9)
        desk.ipc("still_blink")
        R.check(until(lambda: state()["picture"] == 0), "after the last comes the first")
        time.sleep(0.5)
        R.check(floor() == first, "exactly as it was")

        print("\n[folk, words] the places without anybody in them")
        desk.ipc("still", words=0)
        time.sleep(0.4)
        quiet = floor()
        R.check(not any("are we going anywhere?" in r for r in quiet) and any("◕└─┘◕" in r for r in quiet), "words=0: they are there and say nothing")
        desk.ipc("still", folk=0, words=1)
        time.sleep(0.4)
        R.check(any("are we going anywhere?" in r for r in floor()) and not any("◕└─┘◕" in r for r in floor()), "folk=0: only what they say")
        desk.ipc("still", on=0)
        desk.ipc("still", on=1, auto=0)
        time.sleep(0.4)
        R.check(floor() == first, "off and on again puts them back")

        print("\n[stop] everything goes back")
        desk.ipc("still", on=0)
        time.sleep(0.4)
        R.check(floor() == before, "the desk is the desk")
    finally:
        desk.stop()
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)


if __name__ == "__main__":
    main()
