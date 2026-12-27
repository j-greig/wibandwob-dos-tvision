#!/usr/bin/env python3
"""The wild (docs/wild.md): off by default, words leave and come home, a closed program goes on growing.

Starts its own desktop (tmux -L <name>) and stops it after. Binary: WWDOS_BIN. About 25 s.
"""

import os
import shutil
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, Results  # noqa: E402

R = Results()
NAME = os.environ.get("WILD_TEST_NAME", "wildtest")
NOTE = "the kettle is on and the window sticks\nplease learn the names of birds\nstring butter eleven eggs\n"


def note(desk, home, x=4, y=14, w=50, h=10):
    path = os.path.join(home, "NOTE.TXT")
    with open(path, "w") as f:
        f.write(NOTE)
    return desk.j("create_window", type="text_view", path=path, title="note", x=x, y=y, w=w, h=h)["id"]


def picture(desk):
    time.sleep(0.4)
    return "\n".join(desk.screen()[1:-2])


def main():
    home = tempfile.mkdtemp(prefix="wildhome")
    desk = Desk(NAME, cols=100, rows=40, env={"WWDOS_HOME": home}).start()
    try:
        print("\n[off] nothing happens until it is asked for")
        wid = note(desk, home)
        before = picture(desk)
        time.sleep(1)
        R.check(picture(desk) == before and not desk.j("wild_state")["on"], "the desk is as it was")
        R.check(desk.ipc("wild_loose").startswith("err"), "a word cannot be let go while it is off")

        print("\n[loose] one word leaves a gap, and grows where it was sent")
        desk.ipc("wild", on=1, seed=3, still=9999, sky="clear", date="2026-06-15")
        desk.ipc("wild_loose", word="kettle", to=wid, at=20, **{"as": "flower"})
        s = picture(desk)
        R.check("the kettle is" not in s and "the        is on" in s, "the note has a gap where the word was")
        R.check("the kettle is on" in "\n".join(desk.text(wid)), "the window still holds the word")
        time.sleep(6)
        desk.ipc("wild", skip=1, date="2026-06-15")
        plants = desk.j("wild_state")["plants"]
        k = [p for p in plants if p["word"] == "kettle"]
        R.check(k and k[0]["grown"] == 1 and k[0]["flower"] and k[0]["on"] == "note", f"it is in flower on the window: {k}")
        rows = picture(desk).split("\n")
        col = "".join(rows[y][k[0]["x"]] for y in range(k[0]["y"], k[0]["y"] - 3, -1))
        R.check(col == "ket", f"and is spelled upward from the frame: {col!r}")

        print("\n[move] a plant goes with its window")
        desk.ipc("move_window", id=wid, x=10, y=16)
        m = [p for p in desk.j("wild_state")["plants"] if p["word"] == "kettle"][0]
        R.check((m["x"], m["y"]) == (k[0]["x"] + 6, k[0]["y"] + 2), f"moved by 6, 2: {m['x']}, {m['y']}")

        print("\n[year] a year alone")
        t = time.time()
        desk.ipc("wild", skip=365)
        took = time.time() - t
        st = desk.j("wild_state")
        kinds = {p["kind"] for p in st["plants"]}
        R.check({"tree", "vine"} <= kinds or {"pine", "vine"} <= kinds, f"trees and climbers: {sorted(kinds)}")
        R.check(took < 2, f"worked out in {took:.2f} s")
        R.check(st["gone_home"] > 0 and st["crossed"] > 0, f"words went home ({st['gone_home']}) and crossed ({st['crossed']})")
        windows = len(desk.j("get_state")["windows"])
        flowers = desk.j("wild_harvest", open=0)["flowers"]
        R.check(flowers and all(f["word"] and f["date"] for f in flowers) and len(desk.j("get_state")["windows"]) == windows, f"what has flowered, as data and with no window: {flowers[:1]}")
        R.check("\"path\"" in desk.ipc("wild_harvest") and "in flower" in open(os.path.join(home, "HERBARIUM.TXT")).read(), "the herbarium names what flowered")

        print("\n[home] a word can be sent home")
        desk.ipc("wild_clear")
        R.check(desk.j("wild_state")["date"].startswith("2026-06-15"), "wild_clear goes back to the day it was given")
        desk.ipc("wild_loose", word="kettle", id=wid, now=1)
        R.check("the        is on" in picture(desk), "it is out")
        desk.ipc("wild_home", word="kettle", id=wid)
        R.check(not desk.j("wild_state")["plants"] and "the kettle is on" in picture(desk), "the note is whole and the plant is gone")
        R.check(desk.ipc("wild_home", word="kettle").startswith("err"), "a word that is not out cannot be sent home")

        print("\n[closed] it goes on while the program is shut")
        R.check(desk.ipc("wild_cross", word="kettle", **{"with": "birds"}).startswith("err kettle is not out"), "a word at home crosses with nothing")
        desk.ipc("focus_window", id=wid)
        for w in ("kettle", "birds"):
            desk.ipc("wild_loose", word=w, id=wid, now=1, **{"as": "flower"})
        R.check(any(p.get("parents") == "kettle + birds" and p["word"] == "ketrds" for p in desk.j("wild_cross", word="kettle", now=1, **{"with": "birds"})["plants"]), "two words that are out make a third when asked")
        desk.ipc("wild_clear")
        desk.ipc("wild_loose", word="birds", to=wid, at=5, **{"as": "grass"})
        time.sleep(6)
        desk.stop()
        path = os.path.join(home, "WILD.TXT")
        lines = open(path).read().split("\n")
        head = next(i for i, l in enumerate(lines) if l.startswith("wild\t"))
        f = lines[head].split("\t")
        f[6] = str(int(f[6]) - 40 * 86400)          # closed forty days ago
        lines[head] = "\t".join(f)
        open(path, "w").write("\n".join(lines))
        desk = Desk(NAME, cols=100, rows=40, env={"WWDOS_HOME": home}).start()
        note(desk, home, 10, 16)
        time.sleep(3)
        st = desk.j("wild_state")
        R.check(st["on"] and 39 < st["days_alone"] < 42, f"forty days passed: {st['days_alone']:.1f}")
        R.check(len(st["plants"]) > 20, f"{len(st['plants'])} plants stand on the desk")

        print("\n[off again] the desk comes back")
        desk.ipc("wild", on=0)
        s = picture(desk)
        R.check("the kettle is on and the window sticks" in s, "every word is in its place")
    finally:
        desk.stop()
        shutil.rmtree(home, ignore_errors=True)
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)


if __name__ == "__main__":
    main()
