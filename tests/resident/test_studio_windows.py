#!/usr/bin/env python3
"""Contour Studio and the Generative Lab, as windows: they draw, pause, step and say why not. About 3 s.
The pictures themselves: tests/studios/test_studios.py."""
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from resident_lib import Desk, Results  # noqa: E402

R = Results()


def words(d, wid, until=lambda t: t.strip(), wait=8):
    end = time.time() + wait
    while True:
        text = "\n".join(d.j("window_text", id=wid)["lines"])
        if until(text) or time.time() > end:
            return text
        time.sleep(0.1)


def drawn(text):
    return "╭" in text and "╯" in text


def main():
    d = Desk(f"scripts{os.getpid()}", env={"WWDOS_SOUND_OUT": "null", "PATH": "/usr/bin:/bin"}).start()
    try:
        box = dict(x=1, y=1, w=70, h=24)
        a = d.j("open_contour_map", terrain="caldera", seed=3, **box)
        R.check("not_read" not in a, f"its words are read: {a}")
        one = words(d, a["id"], drawn)
        R.check(drawn(one), f"a contour map is drawn: {one[:200]}")
        same = words(d, d.j("open_contour_map", terrain="caldera", seed=3, **box)["id"], drawn)
        R.check(one == same, "the same seed gives the same map")
        other = words(d, d.j("open_contour_map", terrain="lone peak", seed=3, **box)["id"], drawn)
        R.check(drawn(other) and other != one, "another land another map")
        R.check(d.ipc("open_contour_map", terrain="moon").startswith("err terrain is"), "a land there is not is refused")
        R.check(d.ipc("open_contour_map", mode="moon").startswith("err mode is"), "and a mode")
        plain = words(d, d.j("create_window", type="contour_map", **box)["id"], drawn)
        R.check(drawn(plain), "with no words at all")
        lab = words(d, d.j("create_window", type="generative_lab", **box)["id"])
        R.check(bool(lab.strip()) and "Nothing to draw" not in lab, f"the Generative Lab draws: {lab[:200]}")

        i = d.j("open_generative_lab", preset="tidal", seed=4, **box)["id"]
        def lab_do(action, **kv):
            return d.j("gen_lab", id=i, action=action, **kv)
        tick = lambda: int(re.search(r"tick:(\d+)", lab_do("get_info")["status"]).group(1))
        lab_do("pause")
        a = tick()
        time.sleep(0.4)
        R.check(tick() == a, "paused, it stands still")
        lab_do("step")
        R.check(tick() == a + 1, "and a step is one tick")
        lab_do("resume")
        time.sleep(0.6)
        R.check(tick() > a + 1, "resumed, it goes on")
        lab_do("stamp", path="/tmp/no-such-primer.txt")
        text = words(d, i, lambda t: "Nothing" in t)
        R.check("no-such-primer.txt: No such file" in text, f"a primer that is not there is named: {text[:200]}")
    finally:
        d.stop()
    R.finish()


if __name__ == "__main__":
    main()
