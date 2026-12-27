#!/usr/bin/env python3
"""The two windows that a Python script draws, Contour Studio and the Generative Lab, really draw. About 6 s."""
import os
import sys
import tempfile
import time
from pathlib import Path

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
        R.check(bool(lab.strip()) and "drew nothing" not in lab, f"the Generative Lab draws: {lab[:200]}")
    finally:
        d.stop()

    with tempfile.TemporaryDirectory() as tmp:                       # a script that breaks says so in its window
        (Path(tmp) / "tools").mkdir()
        (Path(tmp) / "tools/contour_stream.py").write_text("import no_such_part\n")
        d = Desk(f"scripts2{os.getpid()}", env={"WWDOS_SOUND_OUT": "null", "PATH": "/usr/bin:/bin", "WIBWOB_REPO_ROOT": tmp}).start()
        try:
            text = words(d, d.j("open_contour_map")["id"], lambda t: "drew nothing" in t)
            R.check("drew nothing" in text and "no_such_part" in text, f"a broken script says what is wrong: {text[:200]}")
        finally:
            d.stop()
    R.finish()


if __name__ == "__main__":
    main()
