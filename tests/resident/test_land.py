#!/usr/bin/env python3
"""Land (docs/land.md): block worlds put together from pieces, in five colour modes from before 1993.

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
    with SteppedDesk("land", cols=100, rows=45, seed=4) as d:
        def said(name, **kw):
            """What a command answers, a refusal included."""
            try:
                return str(d.do(name, **kw))
            except Exception as e:  # the desk's refusal arrives as an exception
                return str(e)

        def run(seconds):
            for _ in range(int(seconds * 25)):
                d.step(look=False)

        state = lambda: d.do("land_state")

        print("\n[world] a piece stands on the ground that is there")
        d.do("open_land", text="ground w=60 d=60 h=5|hill x=30 y=30 r=12 h=8", x=0, y=0, w=100, h=43, hour=12)
        d.do("land_put", piece="tree", x=30, y=30)
        n = len(state()["pieces"])
        R.check(n == 3, f"three lines make this world ({n})")
        for bad, why in ((dict(piece="dragon", x=3, y=3), "a piece nobody has drawn"), (dict(piece="tree", x=3, y=3, colour="red"), "a word it does not take")):
            a = said("land_put", **bad)
            R.check("err" in a.lower() or "not" in a, f"{why} is refused: {a[:70]}")
        R.check(len(state()["pieces"]) == n, "and a refusal changes nothing")
        d.do("land_take")
        R.check(len(state()["pieces"]) == n - 1, "a piece can be taken out again")

        print("\n[modes] each shows no more colours than its machine had")
        d.do("land_new", world="hill")
        d.do("land_look", hour=12)
        for mode, most in (("mono", 2), ("cga", 4), ("ega", 16), ("ega64", 16), ("vga", 256)):
            d.do("land_look", mode=mode)
            ch, ink, paper = d.step()
            if d.deep:
                ink, paper, colours = d.deep
                rgb = np.asarray(colours).reshape(-1, 3)
                seen = {tuple(rgb[c]) for c in np.unique(np.concatenate([ink[3:40, 3:96].ravel(), paper[3:40, 3:96].ravel()]))}
            else:
                seen = set(np.unique(np.concatenate([ink[3:40, 3:96].ravel(), paper[3:40, 3:96].ravel()])).tolist())
            R.check(1 < len(seen) <= most, f"{mode}: {len(seen)} colours of {most}")
        R.check(len(seen) > 16, "and vga is past sixteen")
        R.check("err" in said("land_look", mode="truecolour").lower() or "mode is" in said("land_look", mode="truecolour"), "there is no full colour")

        print("\n[walking] they go up the hill, and the camera with them")
        d.do("land_new", world="hill")
        d.do("land_walk", who="wib", x=40, y=34, to="50,50", speed=6)
        d.do("land_camera", follow="wib", dist=24, yaw=0, pitch=25)
        low = state()
        run(4)
        high = state()
        R.check(high["beings"][0]["at"][2] > low["beings"][0]["at"][2] + 5, "Wib is higher up than before")
        R.check(abs(high["camera"]["at"][0] - high["beings"][0]["at"][0]) < 2, "and still in the picture")

        print("\n[moans] it says what would spoil the picture")
        d.do("land_camera", dist=120)
        d.step()
        R.check(any("too small" in m for m in state()["moans"]), "Wib is too small to have a face")
        d.do("land_new", world="edge")
        d.do("land_walk", who="wib", x=80, y=8, to="104,8", speed=12)
        d.do("land_camera", follow="wib", dist=24)
        run(3)
        s = state()
        R.check(any("nothing to stand on" in m for m in s["moans"]), "Wib has walked off the edge")
        R.check(s["beings"][0]["at"][2] > 5, "and has not fallen")
    R.finish()


if __name__ == "__main__":
    main()
