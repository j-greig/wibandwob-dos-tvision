#!/usr/bin/env python3
"""Windows made of glass (docs/glass.md): what comes through one pane, two panes and a mirror."""
import os
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
from resident_lib import DEFAULT_BIN  # noqa: E402
from widefilm import Pane, WideDesk  # noqa: E402

SAYS = (("please", 0), ("don't", 4), ("sing", 1), ("(feed)", 0), ("猫", 0))


def note(says=SAYS, w=40, h=6):
    ch, ink, paper = np.full((h, w), 32, "u4"), np.zeros((h, w), "u1"), np.full((h, w), 15, "u1")
    x = 2
    for word, colour in says:
        for c in word:
            ch[2, x], ink[2, x] = ord(c), colour
            x += 1
            if ord(c) > 0x3000:
                ch[2, x] = 0
                x += 1
        x += 1
    return ch, ink, paper


def main():
    d = WideDesk(f"glass{os.getpid()}", os.environ.get("WWDOS_BIN", DEFAULT_BIN), cols=80, rows=30)

    def row(y=10, x=11, w=40):              # the note's one line of text, and its papers
        ch, _, paper = d.frame()
        return "".join(chr(c) for c in ch[y, x:x + w] if c).rstrip(), set(paper[y, x:x + w].tolist())

    def pane(**kv):
        return d.desk.j("open_glass", **kv)["id"]

    try:
        d.show({"note": Pane(10, 6, note(), "note")})
        plain = "  please don't sing (feed) 猫"
        assert row() == (plain, {15}), row()

        a = pane(x=8, y=4, w=46, h=12, colour=14, hide="4,12")
        assert row() == ("  please       sing (feed) 猫", {14}), row()
        b = pane(x=9, y=5, w=44, h=10, colour=11, hide="1,9")
        assert row() == ("  please            (feed) 猫", {10}), row()     # both at once
        d.do("sprite", name="dot", x=30, y=11, win="", air=2, fg=0, bg=-1, text="o")
        d.do("glass", id=b, colour=13)
        assert d.frame()[2][12, 30] == 12, "a sprite over the glass keeps its old paper"
        d.do("sprite_clear", name="dot")
        d.do("glass", id=b, colour=11)
        d.do("move_window", id=b, x=9, y=17)
        assert row()[1] == {14}, "a pane that has gone still colours"

        d.show({"note": Pane(10, 6, note((("gone", 4), ("here", 1))), "note")})  # what is behind changes
        d.do("focus_window", id=a)
        assert row() == ("       here", {14}), row()

        d.show({"note": Pane(10, 6, note(), "note")})
        d.do("focus_window", id=a)
        d.do("glass", id=a, colour="clear", hide="", flip="x")
        seen = row(w=42)[0]
        assert "猫 (beef) gnis t'nob esaelq" in seen, seen
        d.do("glass", id=a, flip="", keep="1", ink=12)
        ch, ink, _ = d.frame()
        assert row()[0].split() == ["sing"] and ink[10, 26] == 12, (row(), ink[10])

        said = d.desk.j("glass", id=a)
        assert said["ink"] == 12 and 1 not in said["hide"] and 0 in said["hide"], said
        for bad in ({"colour": "16"}, {"hide": "red"}, {"flip": "z"}, {"id": "w1"}):
            assert d.desk.ipc("glass", **{"id": a, **bad}).startswith("err"), bad
        d.do("resize_window", id=a, width=20, height=5)      # smaller, then off the edge of the desk
        d.do("move_window", id=a, x=-8, y=20)
        d.frame()
        d.do("close_window", id=a)
        d.do("close_window", id=b)
        d.do("focus_window", id=d.ids["note"])
        assert row() == (plain, {15}), row()
        assert d.desk.ipc("glass").startswith("err"), "no pane is left"

        d.show({})                                                     # a drawing on the bare desk comes through too
        d.ground(note(w=80, h=29))
        a = pane(x=0, y=0, w=50, h=9, colour=14, hide="4")
        assert row(y=3, x=1) == (" please       sing (feed) 猫", {14}), row(y=3, x=1)
        d.do("close_window", id=a)
        d.do("desk_cells")

        pane(x=3, y=3, w=30, h=8, colour=11, hide="1,9", flip="y")     # a saved desk brings a pane back as it was
        was, path = d.desk.j("glass"), f"/tmp/glass{os.getpid()}.json"
        try:
            assert d.desk.ipc("export_state", path=path) == "ok"
            d.do("glass", colour=14, hide="", flip="")
            assert d.desk.ipc("import_state", path=path) == "ok"
        finally:
            os.unlink(path)
        now = d.desk.j("glass")
        same = [k for k in was if k not in ("id", "window")]
        assert same and all(now[k] == was[k] for k in same), (was, now)
    finally:
        d.close()
    print("glass: ok")


if __name__ == "__main__":
    main()
