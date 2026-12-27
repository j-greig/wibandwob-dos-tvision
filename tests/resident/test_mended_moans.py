#!/usr/bin/env python3
"""Lines that makers typed and that did not do what they expected, typed again (docs/stretch.md). About 10 s."""
import os
import sys
import tempfile
import unicodedata
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
import film_bubble  # noqa: E402
from cells_paint import Painter  # noqa: E402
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
    second()
    R.finish()


def second():
    """Letters, names, sprites, the sun and the rain."""
    with SteppedDesk("mended", cols=120, rows=40) as d:
        def refused(cmd, **kv):
            try:
                return "" if d.do(cmd, **kv) else ""
            except RuntimeError as e:
                return str(e)

        def win(i):
            return next(w for w in d.do("get_state")["windows"] if w["id"] == i)

        def text(y):
            return "".join(chr(c) for c in d.step()[0][y] if c)

        print("\n[letters] big letters without figlet, folded to the window, in its colours")
        f = d.do("open_figlet_text", text="It rained all night", font="letters", x=2, y=2, w=40, h=14, frameless=1)
        d.do("window_colour", id=f["id"], colour="pink", ink=0)
        ch, ink, paper = d.step()
        R.check("not_read" not in f and [win(f["id"])[k] for k in "xywh"] == [2, 2, 40, 14], f"open_figlet_text x y w h: {f}")
        inside = ch[3:17, 2:42], ink[3:17, 2:42], paper[3:17, 2:42]
        marks = np.isin(inside[0], [ord(c) for c in "█▀▄"])
        R.check(marks[:6].any() and marks[6:].any(), "two rows of letters")
        R.check((inside[1][marks] == 0).all() and (inside[2] == PINK).mean() > .9, "black on pink")
        d.do("close_window", id=f["id"])

        print("\n[wide] a character two cells wide is drawn over both, and never half")
        m = d.do("open_monster_verse", x=2, y=2, w=61, h=20)["id"]
        d.do("open_monster_portal", x=64, y=2, w=50, h=20)
        ch, ink, paper = d.step()
        wide = [(y, x) for y in range(4, 22) for x in range(3, 62) if unicodedata.east_asian_width(chr(ch[y, x])) == "W"]
        R.check(len(wide) > 10 and all(ch[y, x + 1] == 0 for y, x in wide), f"{len(wide)} wide ones have their two cells")
        picture = Painter().rgb(ch, ink, paper, cell=12).astype(int)
        y, x = next((y, x) for y, x in wide if chr(ch[y, x]) == "🦇")
        bat = picture[y * 24:(y + 1) * 24, x * 12:(x + 2) * 12].max(2) > 90
        R.check(bat[:, :12].any() and bat[:, 12:].any() and not (bat[:, :12] == bat[:, 12:]).all(), "a bat has a left and a right half")
        d.do("close_window", id=m)

        print("\n[names] a window by its title")
        a, b = (d.do("open_text_editor", title=t, x=x, y=10, w=30, h=8)["id"] for t, x in (("Bank", 5), ("Post", 50)))
        d.do("move_window", id="bank", x=20, y=12)
        R.check((win(a)["x"], win(a)["y"]) == (20, 12), "move_window id=bank")
        d.do("window_title", id=b, title="Bank")
        R.check("not found" in refused("move_window", id="Bank", x=1, y=1), "not when two have it")
        d.do("window_title", id=b, title="")
        R.check("═ " not in text(11)[50:80] and "─ " not in text(11)[50:80], f"no title, no hole in the line: {text(11)[50:80]}")
        d.do("close_all")

        print("\n[sprites] letters on a sprite stand on its paper")
        d.do("open_text_editor", x=5, y=5, w=40, h=10)
        d.do("sprite", name="floor", x=10, y=8, air=2, bg=4, fg=15, solid=1, text="          \n          ")
        d.do("sprite", name="legs", x=12, y=8, air=2, fg=14, text="/ \\")
        _, _, paper = d.step()
        R.check((paper[9, 10:20] == 4).all(), f"no holes: {paper[9, 8:22]}")
        d.do("sprite_clear")
        d.do("pan", dx=7, dy=3)
        film_bubble.say(d, "wib", "hello", 40, 30)
        tip = [text(y)[40] for y in range(28, 34)]
        R.check("╱" in tip or "│" in tip, f"a bubble's tail is where it was asked, under a moved camera: {tip}")
        film_bubble.hush(d, "wib")
        d.do("pan_home")
        d.do("close_all")

        print("\n[sun] it rains on the lit ground, and the shade says whole words")
        d.do("open_text_editor", x=30, y=8, w=40, h=12)
        d.do("sun", on=1, hour=8, label=0)
        dry = d.step()[0].copy()
        d.do("weather", action="rain")
        for _ in range(60):
            d.step(look=False)
        rain = sum(int((d.step()[0] == ord(c)).sum()) - int((dry == ord(c)).sum()) for c in "|/\\")
        R.check(rain > 20, f"{rain} drops")
        d.do("weather", action="clear", now=1)
        d.do("sun", words=0)
        R.check("not_read" not in d.do("sun", words=0) and not any("frog" in text(y) for y in range(1, 39)), "sun words=0")
        d.do("sun", on=0)
        d.do("close_all")

        print("\n[blocks] calm")
        c = d.do("open_blocks", calm=1, x=2, y=2, w=60, h=20)
        _, ink, _ = d.step()
        R.check("not_read" not in c and set(ink[4:20, 4:60].ravel().tolist()) == {2, 3, 12, 13}, f"four colours of one brightness: {sorted(set(ink[4:20, 4:60].ravel().tolist()))}")

        print("\n[whole] nothing torn, nothing cropped, in the place it was asked for")
        for cmd in ("open_cube", "open_torus"):
            w = d.do(cmd, whole=1, x=2, y=2, w=60, h=20)
            most = 0
            for _ in range(12):
                for _ in range(8):
                    d.step(look=False)
                ch, _, paper = d.step()
                inside = (ch[4:22, 3:61] != 32) & (ch[4:22, 3:61] != 0)
                most = max(most, int(inside[0].sum() + inside[-1].sum() + inside[:, 0].sum()))
            R.check("not_read" not in w and most <= 3 and inside.any(), f"{cmd} whole=1 stays inside: {most} cells at the edge")
            d.do("close_window", id=w["id"])
        w = d.do("open_ascii", x=2, y=2, w=60, h=20)
        torn = set()
        for _ in range(12):
            for _ in range(5):
                d.step(look=False)
            torn |= {chr(c) for c in d.step()[0][4:22, 3:61].ravel()} & set("Γûëèôöéàç")
        R.check(not torn, f"open_ascii has no torn characters: {torn}")
        for cmd in ("open_gradient", "open_browser"):
            w = d.do(cmd, x=7, y=3, w=50, h=14)["id"]
            R.check([win(w)[k] for k in "xywh"] == [7, 3, 50, 14], f"{cmd} x y w h")
        d.do("close_all")

        print("\n[tempo] bpm= everywhere")
        d.do("open_tr808"), d.do("open_tracker")
        for cmd, kv in (("tr808", {"action": "tempo"}), ("tracker", {"action": "tempo"}), ("mosh_tempo", {})):
            for key in ("bpm", "value"):
                d.do(cmd, **kv, **{key: 97 if key == "bpm" else 98})
                R.check(f'"tempo":{97 if key == "bpm" else 98}' in str(d.desk.ipc(cmd, **({"action": "state"} if kv else {"bpm": 97 if key == "bpm" else 98}))), f"{cmd} {key}=")
        c = d.do("open_cube", x=2, y=2, w=30, h=10)
        R.check('"scope":"desktop"' in str(d.desk.ipc("mosh_scope", scope="desktop")) and c["id"] in str(d.desk.ipc("mosh_scope", value="window", id=c["id"])), "mosh_scope value=window id=")


if __name__ == "__main__":
    main()
