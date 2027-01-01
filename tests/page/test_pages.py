#!/usr/bin/env python3
"""Pages, open_windows, half-tone paper, shadows on the desktop alone, and tools/picture_desk.py (docs/picture-desk.md).

Starts its own desk and stops it. A few seconds. Needs numpy. Binary: WWDOS_BIN or build/app/wwdos. Name: PAGE_TEST_NAME (pagetest).

    python3 tests/page/test_pages.py
"""
import json
import os
import sys
import tempfile

import numpy as np

REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(REPO, "tools"))
import picture_desk  # noqa: E402
from rexdesk import Desk  # noqa: E402

bad = []


def check(ok, what, got=""):
    print("  ok  " if ok else "  BAD ", what, "" if ok else got)
    if not ok:
        bad.append(what)


with tempfile.TemporaryDirectory() as tmp, Desk(os.environ.get("PAGE_TEST_NAME", "pagetest"), cols=80, rows=50) as d:
    def cells():
        said = d.ipc("desk_frame", file=f"{tmp}/f")
        assert said == "ok", said
        return picture_desk.read(f"{tmp}/f")

    def at(x, y):
        """Character, ink and paper at a cell of the desktop (the menu bar is hidden)."""
        return tuple(int(g[y, x]) for g in now)

    d.ipc("desktop_gallery", on=1)
    d.ipc("desktop_texture", char=".")
    d.ipc("desktop_color", fg=7, bg=1)

    print("[page] text, inks and papers in the command")
    a = json.loads(d.ipc("open_page", text="héllo\nつx", x=3, y=2, colour="red", ink="yellow", inks="a....", papers="..2", bare=1))
    now = cells()
    check(at(3, 2) == (ord("h"), 10, 4) and at(4, 2) == (ord("é"), 14, 4) and at(5, 2) == (ord("l"), 14, 2), "each cell has its colours", (at(3, 2), at(4, 2), at(5, 2)))
    check(at(3, 3)[0] == ord("つ") and at(5, 3)[0] == ord("x"), "a wide letter takes two cells")
    check(at(8, 2)[0] == ord(".") and at(3, 4)[0] == ord("."), "it is as big as its text")
    check(d.ipc("window_text", id=a["id"]).find("llo") >= 0 or "llo" in d.ipc("look_read", id=a["id"]), "its text can be read back")
    for kw, why in ((dict(text="x", inks="zz"), "inks"), (dict(text="x", colour="mauve"), "colour"), (dict(text="x", w=1, h=1), "3 by 3"), (dict(text="x", shade="ab"), "shade")):
        r = d.ipc("open_page", **kw)
        check(r.startswith("err") and why in r, f"refused: {why}", r)
    check(d.ipc("page_set", id=a["id"], text="bye") == "ok" and (now := cells()) and at(3, 2)[0] == ord("b"), "page_set changes the text")
    check("not_read" in d.ipc("open_page", text="x", wobble=1), "a word nobody reads is named")
    d.ipc("close_all")

    print("[half-tone] two colours in one paper")
    a = json.loads(d.ipc("create_window", type="page", text="A", x=3, y=2, w=6, h=3, bare=1, colour="blue", **{"with": "pink", "shade": "light"}))
    now = cells()
    check(at(4, 2) == (0x2591, 13, 1) and at(3, 2)[0] == ord("A"), "blank cells mix, letters do not", at(4, 2))
    check(d.ipc("window_colour", id=a["id"], shade="dark", **{"with": "white"}) == "ok" and (now := cells()) and at(4, 2) == (0x2593, 15, 1), "window_colour mixes too", at(4, 2))
    check(d.ipc("window_colour", id=a["id"], shade="off") == "ok" and (now := cells()) and at(4, 2)[0] == 32, "and stops")
    e = json.loads(d.ipc("create_window", type="text_editor", x=30, y=2, w=20, h=6))["id"]
    check("open_page" in d.ipc("window_colour", id=e, **{"with": "white"}), "another window says what can")
    d.ipc("close_all")

    print("[shadow] on the desktop and on no window")
    two = [dict(text=[], x=5, y=5, w=20, h=8, colour="cyan", bare=1), dict(text=[], x=10, y=7, w=8, h=3, colour="red", bare=1), dict(text=[], x=22, y=10, w=10, h=8, colour="green", bare=1)]
    r = json.loads(d.ipc("open_windows", list=json.dumps(two)))
    check(r["ok"] and len(r["ids"]) == 3, "three windows from one command", r)
    now = cells()
    check(at(18, 8)[2] != 3, "the usual shadow cuts through the window behind", at(18, 8))
    check(d.ipc("window_shadow", id="all", on="desk") == "ok", "on=desk")
    now = cells()
    check(at(18, 8)[2] == 3 and at(12, 10)[2] == 3, "now it does not", (at(18, 8), at(12, 10)))
    check(at(25, 8)[2] == 0 and at(33, 14)[2] == 0 and at(40, 14)[2] == 1, "and the desktop still has it", (at(25, 8), at(33, 14)))
    d.ipc("move_window", id=r["ids"][2], x=50, y=20)
    now = cells()
    check(at(33, 14)[2] == 1 and at(61, 24)[2] == 0, "it goes where the window goes", (at(33, 14), at(61, 24)))
    d.ipc("window_shadow", id=r["ids"][2], on=0)
    now = cells()
    check(at(61, 24)[2] == 1 and at(25, 8)[2] == 0, "one window can have none")
    d.ipc("window_shadow", id="all", on="desk")
    was = cells()
    d.ipc("save_workspace", path=f"{tmp}/w.json")
    d.ipc("window_shadow", id="all", on=0)
    d.ipc("open_workspace", path=f"{tmp}/w.json")
    check(all((g == h).all() for g, h in zip(was, cells())), "a saved desk comes back the same, shadows and small windows too")
    d.ipc("window_shadow", id="all", on=1)
    d.ipc("close_all")

    print("[list] what is wrong is said")
    for text in ("", "nonsense", '[{"text":"x"', '[{"text":{"a":1}}]'):
        check(d.ipc("open_windows", list=text).startswith("err"), f"refused: {text!r}")
    r = json.loads(d.ipc("open_windows", list='[{"text":"fine","x":1,"y":1},{"type":"nosuch"},{"text":"q","wobble":3,"x":1,"y":9}]'))
    check(not r["ok"] and [t["n"] for t in r["trouble"]] == [1, 2] and r["ids"][1] is None and r["ids"][2], "the rest open all the same", r)
    check("err may" in d.ipc("open_windows", list="[]", may="desk"), "no pass reaches it: it can open any window")
    d.ipc("close_all")

    print("[picture] a picture becomes windows and looks the same")
    dice = np.random.default_rng(3)
    paper = np.full((50, 80), 3)
    for _ in range(25):
        x, y = dice.integers(0, 70), dice.integers(0, 44)
        paper[y:y + dice.integers(3, 15), x:x + dice.integers(5, 30)] = dice.integers(0, 16)
    ch = np.where(dice.random((50, 80)) < .5, 32, dice.choice([ord(c) for c in "ab╔░█7"], (50, 80)))
    ink = dice.integers(0, 16, (50, 80))
    np.savez(f"{tmp}/p.npz", ch=ch, ink=ink, paper=paper)
    for most in (48, 5):
        desk, windows = picture_desk.fit(ch, ink, paper, most)
        d.ipc("close_all")
        d.ipc("chrome_set", part="kaomoji", text=" ")
        r = json.loads(d.ipc("open_windows", timeout=20, list=json.dumps(dict(desk=desk, shadow=0, windows=windows))))
        d.ipc("desk_frame", file=f"{tmp}/f")
        same = picture_desk.shown(f"{tmp}/f", (ch, ink, paper))
        check(r["ok"] and same == (1.0, 1.0) and len(windows) <= most + 1, f"{len(windows)} windows, every cell the same", same)

print(f"{len(bad)} bad" if bad else "all good")
sys.exit(bool(bad))
