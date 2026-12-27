#!/usr/bin/env python3
"""The land window (docs/land.md): a world plays, its camera can be turned by hand, and no display shows more than its machine could.

Starts its own desktop, stepped by hand, and stops it after. Binary: WWDOS_BIN. About 5 s.
"""

import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from deskstep import SteppedDesk  # noqa: E402
from resident_lib import Results  # noqa: E402

R = Results()


def main():
    with SteppedDesk("land", cols=84, rows=52, seed=4) as d:
        def refused(name, **kw):
            try:
                d.do(name, **kw)
            except RuntimeError as e:
                return str(e).split("}: ", 1)[-1]
            return ""

        def run(seconds):
            for _ in range(int(seconds * 25)):
                d.step(look=False)

        def state():
            return d.do("land_state")

        print("\n[lines] | ends a line on a command line, and is a sign where it is meant to be one")
        for text in ("stuff granite G #D8D0C0 #B4AA98 _.__ ___\\|___|grow flat 0 0 40 40 y=5", "stuff granite G #D8D0C0 #B4AA98 _.__ ___|___\ngrow flat 0 0 40 40 y=5"):
            R.check(not refused("open_land", text=text, x=0, y=0, w=40, h=20), text[:52])
        d.do("close_all")

        print("\n[play] the world goes on by the desk's clock")
        d.do("open_land", world="hill", x=0, y=0, w=82, h=50)
        a = state()
        run(2)
        b = state()
        R.check(1.5 < b["t"] - a["t"] < 2.5, f"two seconds on ({a['t']} to {b['t']})")
        d.do("land_show", play=0, t=20)
        run(1)
        R.check(state()["t"] == 20, "held where it was put")

        print("\n[displays] no more colours than each had")
        for mode, most in (("amber", 4), ("cga", 4), ("ega", 16), ("ega64", 16), ("vga", 256)):
            d.do("land_show", mode=mode)
            ch, ink, paper = d.step()
            if d.deep:
                ink, paper, colours = d.deep
            inside = np.unique(np.concatenate([a[3:48, 3:78].ravel() for a in (ink, paper)]))
            R.check(1 < len(inside) <= most, f"{mode}: {len(inside)} of {most}")
        R.check("mode is" in refused("land_show", mode="full"), "there is no full colour")

        print("\n[drawings] what stands there is typed")
        d.do("land_show", t=36)
        ch, *_ = d.step()
        typed = "".join(chr(c) for c in ch[2:48].ravel())
        R.check("|;|_|;|_|;|" in typed, "the tower's battlements can be read")
        R.check(all(any(s["who"] == w and s["wide"] >= 7 for s in state()["seen"]) for w in ("wib", "wob")), "both have faces")

        print("\n[lines] a line can be added while it plays, and a wrong one changes nothing")
        n = len(state()["lines"])
        R.check("did you mean" in refused("land_line", line="put twer 0 0"), "a wrong name is answered with the nearest")
        R.check(len(state()["lines"]) == n, "and nothing changed")
        d.do("land_line", line="put castle 0 9")
        R.check(len(state()["lines"]) == n + 1, "a right one is there")
        R.check("does not know" in refused("land_show", colour="red"), "a word a command does not take is refused")

        print("\n[camera] turned by hand and given back")
        d.do("land_camera", turn=90, away=70)
        s = state()
        R.check(s["camera"] != "film" and s["moans"], f"far off, it moans: {s['moans'][:1]}")
        d.do("land_camera", film=1)
        R.check(state()["camera"] == "film", "the film has its camera again")
        print("\n[view] a place to stand")
        d.do("land_new", text='grow flat 0 0 40 40 y=5|being wib 0 0|view wib "me" around=0|view wib "still me" around=0|view wib "up here" up=88|camera 20 14 -20 look=0,8,0|length 60')
        d.do("land_show", play=1)
        R.check(state()["views"] == [0, 2], "nothing is found by the film's own camera")
        d.do("land_camera", turn=38)
        for _ in range(40):
            d.step(look=False)
        s = state()
        R.check(s["view"] == "me" and s["views"] == [1, 2] and abs(s["camera"]["turned"]) < 1, f"near a view they are drawn to it: {s['view']} {s['camera']}")
        d.do("land_camera", turn=60)
        for _ in range(10):
            d.step(look=False)
        d.do("land_camera", turn=-60)
        for _ in range(15):
            d.step(look=False)
        R.check(state()["view"] == "still me" and state()["views"] == [1, 2], "the next time there is another line")

        print("\n[your own] a world in one command")
        d.do("land_new", text="grow flat 0 0 40 40 y=5|put tower 6 6|being wib 0 0|camera 0 10 -16 look=0,8,0|length 5")
        R.check(state()["world"] == "mine" and not d.do("land_check")["moans"], "it plays and there is nothing to moan about")
        R.check("line 2" in refused("land_new", text="grow flat 0 0 40 40|put nothing 0 0"), "a wrong one says which line")
    R.finish()


if __name__ == "__main__":
    main()
