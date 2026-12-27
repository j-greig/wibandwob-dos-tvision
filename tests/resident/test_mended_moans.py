#!/usr/bin/env python3
"""Lines that makers typed and that did not do what they expected, typed again (docs/stretch.md). About 5 s."""
import os
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
from deskstep import SteppedDesk  # noqa: E402
from resident_lib import Results  # noqa: E402

R = Results()
PINK, YELLOW = 13, 14


def main():
    with SteppedDesk("mended", cols=120, rows=40) as d, tempfile.TemporaryDirectory() as tmp:
        def win(i):
            return next(w for w in d.do("get_state")["windows"] if w["id"] == i)

        def refused(cmd, **kv):
            try:
                return "" if d.do(cmd, **kv) else ""
            except RuntimeError as e:
                return str(e)

        def shown(i):
            """The cells of a window: characters, ink, paper."""
            w, (ch, ink, paper) = win(i), d.step()
            at = slice(w["y"] + 1, w["y"] + 1 + w["h"]), slice(w["x"], w["x"] + w["w"])
            return ch[at], ink[at], paper[at]

        def row(cells):
            return "".join(chr(c) for c in cells if c)

        print("\n[glide] the place a window goes to is a place on the desk, also while the camera moves")
        a = d.do("open_text_editor", x=10, y=10, w=30, h=8)
        R.check("not_read" not in a and [win(a["id"])[k] for k in "xywh"] == [10, 10, 30, 8], f"open_text_editor x y w h: {a} {win(a['id'])}")
        d.do("glide", id=a["id"], x=90, y=10, ms=400, ease="linear")
        for _ in range(12):
            d.do("pan", dx=4)
            d.step(look=False)
        w = win(a["id"])
        R.check((w["world_x"], w["x"]) == (90, 90 - 48), f"it ends where it was sent: {w['world_x']} in the world, {w['x']} on the screen")
        d.do("pan_home")
        d.do("close_window", id=a["id"])

        print("\n[text] lines are measured in cells, not bytes")
        room = ["│" * 3 + " " * 20 + "│", "╭" + "─" * 26 + "╮", "│ a room with a bed in it  │", "日本語 and more words than fit in one line here"]
        path = Path(tmp) / "room.txt"
        path.write_text("\n".join(room) + "\n")
        t = d.do("open_text_view", path=path, x=2, y=2, w=34, h=12)["id"]
        ch, _, _ = shown(t)
        for k in range(3):
            R.check(row(ch[k + 1]).find(room[k]) == row(ch[1]).find(room[0]) >= 0, f"line {k + 1} is whole and in its place: {row(ch[k + 1])}")
        R.check("日本語 and more words" in row(ch[4]), f"and a long one is folded between words: {row(ch[4])}")
        d.do("close_window", id=t)

        print("\n[primer] opening one answers with its window")
        p = d.do("open_primer", path=path, x=4, y=2, w=40, h=12, title="room", colour="cyan")
        R.check(win(p["id"])["title"] == "room", f"open_primer: {p}")

        print("\n[colour] pink and yellow, and any window takes one")
        cube = d.do("open_cube", x=50, y=2, w=40, h=14)["id"]
        for i, kind in ((p["id"], "a primer"), (cube, "a cube")):
            for name, n in (("pink", PINK), ("yellow", YELLOW), ("red", 4)):
                d.do("window_colour", id=i, colour=name)
                _, ink, paper = shown(i)
                R.check((paper[0] == n).all() and paper[5, 0] == n, f"{kind} {name}: its frame")
                R.check(win(i)["colour"] == name, f"{kind} {name}: get_state says so")
                if i == p["id"]:
                    R.check((paper[3, 2:-2] == n).all(), f"{kind} {name}: inside too")
        d.do("window_colour", id=cube, colour="blue")
        _, _, paper = shown(cube)
        R.check((paper[0] == 1).all(), "and back to blue")
        d.do("window_colour", id=p["id"], colour="pink")
        d.do("roll", id=p["id"], ms=0)
        for _ in range(2):
            d.step(look=False)
        R.check((shown(p["id"])[2][0] == PINK).all(), "rolled up it is still pink")
        R.check("pink" in refused("window_colour", id=cube, colour="puce"), "a colour there is not is refused with the list")
        d.do("close_window", id=p["id"])

        print("\n[title] all of it in a small window")
        d.do("move_window", id=cube, x=50, y=2, w=18, h=8)
        d.do("window_title", id=cube, title="2 seconds old")
        d.do("window_frame", id=cube, icons=0)
        R.check(" 2 seconds old " in row(shown(cube)[0][0]), f"without the icons: {row(shown(cube)[0][0])}")

        print("\n[letters] what is not ASCII is one character, not its bytes")
        s = d.do("open_deep_signal", x=2, y=2, w=80, h=30)["id"]
        text = "\n".join(row(r) for r in shown(s)[0])
        R.check("v1.0 — Probe deployed" in text, "Deep Signal's first line")
        d.do("close_window", id=s)

        print("\n[shadow] none on the whole desk, in one line")

        def shadowed(i):
            w, (_, ink, paper) = win(i), d.step()
            y, x = w["y"] + 1 + w["h"], slice(w["x"] + 3, w["x"] + w["w"])
            return bool((paper[y, x] != paper[-3, 1]).any() or (ink[y, x] != ink[-3, 1]).any())
        d.do("desktop_texture", char=".")
        R.check(shadowed(cube), "a window has one")
        d.do("window_shadow", id="all", on=0)
        R.check(not shadowed(cube), "not any more")
        later = d.do("open_torus", x=5, y=5, w=30, h=10)["id"]
        R.check(not shadowed(later), "nor one that opens later")
        d.do("window_shadow", id="all", on=1)
        R.check(shadowed(cube) and shadowed(later), "and back")

        print("\n[lab] a picture of the lab by its name")
        lab = d.do("open_generative_lab", preset="aurora", seed=3, x=2, y=2, w=70, h=24)
        R.check("not_read" not in lab and '"preset":"aurora"' in str(d.desk.ipc("gen_lab", id=lab["id"], action="get_info")), f"aurora: {lab}")
        R.check("aurora" in refused("open_generative_lab", preset="fog"), "one there is not is refused with the list")
    R.finish()


if __name__ == "__main__":
    main()
