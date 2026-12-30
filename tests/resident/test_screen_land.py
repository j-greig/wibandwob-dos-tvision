#!/usr/bin/env python3
"""A screen that works a place in 3D (docs/screens.md): what `start` runs, quotes in a line, at=now, and one command after another for long.

    WWDOS_BIN=build/app/wwdos python3 tests/resident/test_screen_land.py

Starts its own desktops, stepped, so no real time passes. About 10 s, no model.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
from deskstep import SteppedDesk  # noqa: E402
from resident_lib import Results, run_suite  # noqa: E402

R = Results()
SCREENS = ("where-is-wob", "two-taps-and-a-plug", "say-it-and-it-is")


def screen(d):
    return next(w["id"] for w in d.do("get_state")["windows"] if w["type"] == "app")


def run(d, seconds):
    for _ in range(round(seconds * 25)):
        d.step(look=False)


def reach():
    with SteppedDesk("screenland", cols=80, rows=52) as d:
        text = ('app Hand\nsize 40\ncan desk\nlet n = 0\n'
                'start : run open_land text="length 99|grow flat 0 0 40 40 y=5|being wib 0 0|camera 0 10 -16 look=0,8,0"\n'
                'key a : run land_line line="say wib \\"is it, on?\\" at=now over=2"; run land_line line="weather rain at=now until=now+3"\n'
                'every 0.2 : n = n + 1; run land_line line="sign \\"{n}\\" 3 3"\ntext {n}\n')
        d.do("app_write", called="hand", text=text)
        d.do("open_app", called="hand")
        run(d, 1)
        R.check("being wib 0 0" in d.do("land_state")["lines"], "what start runs is done, though the window has no name yet")
        d.do("app_key", id=screen(d), key="a")
        run(d, 8)
        lines = d.do("land_state")["lines"]
        said = [x for x in lines if x.startswith("say")]
        R.check(said and said[0].startswith('say wib "is it, on?" at=') and .8 < float(said[0].split("at=")[1].split()[0]) < 1.2, f"a quote inside a line arrives, and now is a second: {said}")
        rain = next((x for x in lines if x.startswith("weather")), "")
        at, until = (float(w.split("=")[1]) for w in rain.split()[2:]) if rain else (0, 0)
        R.check(abs(until - at - 3) < .02, f"until=now+3 is three seconds later: {rain}")
        n = int(d.do("app_state", id=screen(d))["values"]["n"])
        got = sum(x.startswith("sign") for x in lines)
        R.check(got >= n - 1, f"five commands a second are all done, for as long as it likes: {got} of {n}")


def shipped():
    for name in SCREENS:
        with SteppedDesk("screenland", cols=80, rows=52) as d:
            d.do("open_screen", called=name)
            run(d, 1)
            s = d.do("app_state", id=screen(d))
            R.check(not s["trouble"] and d.do("land_state")["world"] == "mine", f"{name} opens with its world {s['trouble']}")
            if name == "say-it-and-it-is":
                d.do("app_fill", id=screen(d), what="Then", text="There was a hill with trees, and we came with the cat.")
                d.do("app_key", id=screen(d), key="enter")
                run(d, 3)
                lines = " ".join(d.do("land_state")["lines"])
                R.check(all(w in lines for w in ("grow hill", "grow wood", "being wib", "being scramble", "thread")), "a sentence with four things in it makes all four")


if __name__ == "__main__":
    sys.exit(run_suite(R, {"reach": reach, "shipped": shipped}))
