#!/usr/bin/env python3
"""Windows onto one place at different times (docs/when.md): what is left early is known later, and never before.

Starts its own desktop (tmux -L <name>) and stops it after. Binary: WWDOS_BIN. About 8 s.
"""

import os
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, Results  # noqa: E402

R = Results()
NAME = os.environ.get("WHEN_TEST_NAME", "whentest")


def picture(desk):
    time.sleep(1.2)                                     # a window takes 9 frames of 80 ms to turn
    return "\n".join(desk.screen()[1:-1])


def ids(desk):
    return [w["id"] for w in desk.j("get_state")["windows"] if w["type"] == "when"]


def main():
    desk = Desk(NAME, cols=100, rows=50).start()
    try:
        print("\n[open] a window onto the place")
        R.check(desk.ipc("open_when", age="never").startswith("err") and not ids(desk), "an age there is not opens nothing")
        desk.ipc("open_when", age="castle", x=10, y=4, w=60, h=40)
        wid = ids(desk)[0]
        s = picture(desk)
        R.check("900 years ago" in s and "ﻌ" in s, "it shows its date, and Scramble")

        print("\n[leave] a word is known from then on")
        desk.ipc("when_leave", word="Kettle", age="neck")
        R.check("KETTLE" in picture(desk), "the castle flies it")
        desk.ipc("when_turn", id=wid, age="halt")
        R.check("KETTLE HALT" in picture(desk), "the railway stops at it")
        desk.ipc("when_turn", id=wid, age="swamp")
        R.check("kettle" not in picture(desk).lower(), "nobody had heard of it before")
        desk.ipc("when_leave", word="soup", age="castle")
        desk.ipc("when_turn", id=wid, age="halt")
        R.check("SOUP HALT" in picture(desk), "a later word takes over")
        desk.ipc("when_turn", by=-1)
        R.check("900 years ago" in picture(desk), "by= turns the window in front")

        print("\n[move] the window moves and the place does not")
        col = lambda s: next(l.index("ﻌ") for l in s.split("\n") if "ﻌ" in l)
        a = col(picture(desk))
        desk.ipc("move_window", id=wid, x=20, y=6)
        R.check(col(picture(desk)) == a, "Scramble is where she was")

        print("\n[meet] two at the same spot at different times")
        desk.ipc("when_turn", id=wid, age="halt")
        desk.ipc("resize_window", id=wid, width=34, height=30)
        desk.ipc("move_window", id=wid, x=0, y=8)
        desk.ipc("open_when", age="flood", x=40, y=8, w=50, h=34)
        desk.ipc("when_put", who="wib", age="halt", says="you said here.")
        desk.ipc("when_put", who="wob", age="flood")
        time.sleep(0.5)
        R.check(not desk.j("when_state")["met"], "they have not met")
        desk.ipc("move_window", id=wid, x=48, y=8)
        time.sleep(0.5)
        R.check(desk.j("when_state")["met"] and "you said here." in picture(desk), "one window over the other and they have")
    finally:
        desk.stop()
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)


if __name__ == "__main__":
    main()
