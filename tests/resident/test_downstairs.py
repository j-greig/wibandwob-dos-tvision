#!/usr/bin/env python3
"""Downstairs (docs/downstairs.md): windows are buildings, and the two of them walk in the street between.

Starts its own desktops, stepped by hand, and stops them after. Binary: WWDOS_BIN. About 5 s.
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from deskstep import SteppedDesk  # noqa: E402
from resident_lib import Results  # noqa: E402

R = Results()


def main():
    with SteppedDesk("downstairs", cols=160, rows=50, seed=4) as d:
        state = lambda: d.do("downstairs_state")

        def window(x, y, w, h):
            return d.do("create_window", type="text_editor", x=x, y=y, w=w, h=h)["id"]

        def run(seconds):
            for _ in range(int(seconds * 25)):
                d.step(look=False)

        plain = d.step()
        left, right = window(20, 8, 30, 12), window(110, 8, 30, 12)
        eyes = d.do("create_window", type="eyes", x=40, y=30, w=78, h=16)["id"]

        print("\n[on] the floor is a street, and they are on it")
        d.do("downstairs", on=1)
        run(3)
        s = state()
        ch, ink, paper = d.step()
        R.check(s["on"] and not s["boxed"] and "wib" in s, "they are downstairs and not shut in")
        R.check((ch[1:48] != plain[0][1:48]).sum() > 2000, "the floor is drawn")
        R.check(any(chr(c) == "◕" for c in ch[1:48].ravel()), "they can be seen from above")

        print("\n[walking] never through a wall")
        inside, were = 0, set()
        for _ in range(60):
            run(0.4)
            s = state()
            were.add(tuple(s["wib"]))
            for w in d.do("get_state")["windows"]:
                x, y = s["wib"]
                k = 0.8                                     # a building's foot is nearer the middle than its roof; this is well inside it
                mx, my = 80 + (w["x"] + w["w"] / 2 - 80) * 0.93, 24 + (w["y"] + w["h"] / 2 - 24) * 0.93
                inside += abs(x - mx) < w["w"] / 2 * k and abs(y - my) < w["h"] / 2 * k
        R.check(len(were) > 20, f"Wib gets about ({len(were)} places)")
        R.check(inside == 0, "and is never inside a building")

        print("\n[pen] the same street drawn with characters, and nobody on it")
        d.do("downstairs", walk=0, pen=1, people=0)
        d.do("downstairs_put", x=80, y=14, face=180)        # in the open; the eyes window below shows Wob whatever happens here
        run(0.2)
        ch, ink, paper = d.step()
        bare = ch[1:7]                                      # above both buildings
        R.check(any(chr(c) == "╱" for c in ch[1:48].ravel()), "the shade is strokes")
        R.check(not any(chr(c) in "█▓▒░▀▄" for c in bare.ravel()), "and nothing is a filled block")
        R.check(not any(chr(c) == "◕" for c in ch[1:29].ravel()), "nobody is down there")
        d.do("downstairs", pen=0, people=1)
        run(0.2)
        R.check(any(chr(c) == "◕" for c in d.step()[0][1:29].ravel()), "and both come back")

        print("\n[eyes] what Wib sees is what is there")
        d.do("downstairs", walk=0)
        d.do("downstairs_put", x=80, y=14, face=180)
        run(0.2)
        grey = d.step()[2]
        d.do("downstairs_paint", id=left, colour="red")
        run(0.2)
        red = d.step()[2]
        R.check((red == 4).sum() + (red == 12).sum() > (grey == 4).sum() + (grey == 12).sum() + 20, "a building painted red is red")
        d.do("downstairs_put", x=80, y=14, face=180, wob_x=84.5, wob_y=14)
        try:
            d.do("downstairs_put", wob_x=35, wob_y=14)
            refused = False
        except RuntimeError:
            refused = True
        R.check(refused, "Wob is put on the street and never in a building")
        a = state()["sees"]
        d.do("close_window", id=left)
        run(0.3)
        b = state()["sees"]
        R.check(len(a) == 1 and b == [], f"the window on the left is there until it is closed ({a} then {b})")
        d.do("focus_window", id=eyes)
        x0 = state()["wib"][0]
        d.desk.person_keys("Up", "Up", "Up")
        run(1)
        R.check(state()["wib"][0] < x0, "the up arrow walks forward")
        x1 = state()["wib"][0]
        d.do("downstairs_walk", go=-6)
        R.check(state()["wib"][0] > x1 + 3, "and downstairs_walk does the same, backwards here")

        print("\n[shut in] four windows round them")
        d.do("close_window", id=eyes)
        d.do("close_window", id=right)
        d.do("downstairs", walk=1)
        d.do("downstairs_put", x=80, y=24)
        for r in ((50, 6, 60, 10), (50, 34, 60, 10), (50, 15, 20, 20), (90, 15, 20, 20)):
            window(*r)
        run(3)
        R.check(state()["boxed"], "they are shut in")
        for w in d.do("get_state")["windows"]:
            d.do("close_window", id=w["id"])
        run(1)
        R.check(not state()["boxed"], "and out again when the windows close")

        print("\n[one big window] there is no street")
        big = window(0, 0, 160, 48)
        run(3)
        R.check(state()["indoors"], "indoors")
        d.do("close_window", id=big)
        run(0.5)
        R.check(not state()["indoors"], "and out")

        print("\n[off] the desk is as it was")
        d.do("downstairs", on=0)
        now = d.step()
        R.check((now[0][1:48] == plain[0][1:48]).all() and (now[2][1:48] == plain[2][1:48]).all(), "every cell")
    R.finish()


if __name__ == "__main__":
    main()
