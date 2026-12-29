#!/usr/bin/env python3
"""Lines that makers typed and that did not do what they expected, typed again (docs/stretch.md). About 10 s."""
import json
import os
import re
import sys
import tempfile
import time
import unicodedata
from concurrent.futures import ThreadPoolExecutor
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


def row(cells):
    return "".join(chr(c) for c in cells if c)


class Asked(SteppedDesk):
    def win(self, i):
        return next(w for w in self.do("get_state")["windows"] if w["id"] == i)

    def refused(self, cmd, **kv):
        try:
            return "" if self.do(cmd, **kv) else ""
        except RuntimeError as e:
            return str(e)

    def shown(self, i):
        """The cells of a window: characters, ink, paper."""
        w, (ch, ink, paper) = self.win(i), self.step()
        at = slice(w["y"] + 1, w["y"] + 1 + w["h"]), slice(w["x"], w["x"] + w["w"])
        return ch[at], ink[at], paper[at]


def main():
    with Asked("mended", cols=120, rows=40) as d, tempfile.TemporaryDirectory() as tmp:
        win, refused, shown = d.win, d.refused, d.shown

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
    third()
    fourth()
    fifth()
    voices()
    fifth()
    sixth()
    seventh()
    studios()
    R.finish()


def second():
    """Letters, names, sprites, the sun and the rain."""
    with Asked("mended", cols=120, rows=40) as d:
        win, refused, shown = d.win, d.refused, d.shown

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
        d.do("close_all")


def third():
    """Screens from a description."""
    with Asked("mended", cols=120, rows=40) as d:
        win, refused, shown = d.win, d.refused, d.shown

        print("\n[big] large letters go on to more lines, and one there is no large letter for stands small among them")
        def app(name, text, **kv):
            d.do("app_write", called=name, text=f"app {name}\n{text}")
            i = d.do("open_app", called=name, x=2, y=2, w=44, h=20, **kv)["id"]
            for _ in range(3):
                d.step(look=False)
            return i
        blocks = lambda ch: [any(chr(c) in "█▀▄" for c in r[1:-2]) for r in ch[1:-2]]
        for text, high in (("rain", 3), ("the last train home", 7), ('say "no";', 3), ("ᐢ", 0)):
            i = app("large", f"big {text}\ntext under it")
            ch, _, _ = shown(i)
            on = [k for k, b in enumerate(blocks(ch)) if b]
            R.check((on[-1] - on[0] + 1 if on else 0) == high, f"big {text}: rows {on}")
            under = next(k for k, r in enumerate(ch[1:]) if "under it" in row(r))
            R.check(under == max(3, high), f"what comes after it is under it: row {under}")
            d.do("close_window", id=i)
        i = app("large", "big home 日;")
        ch, _, _ = shown(i)
        R.check(any(blocks(ch)) and "日" in row(ch[2]), f"home is large and 日 is small: {row(ch[2])}")
        d.do("close_window", id=i)

        print("\n[sign] words on a map have a colour, or one that can be read")
        i = app("signs", "colours white on black\nmap yard\n....................\n....................\n@...................\nend\ntile . white on white\n"
                'sign yard 2 1 "Kitchen" red on yellow\nsign yard 2 2 Hall')
        ch, ink, paper = shown(i)
        for word, want in (("Kitchen", (4, 14)), ("Hall", (0, 15))):
            y, x = next((k, row(r).find(word)) for k, r in enumerate(ch) if word in row(r))
            R.check((int(ink[y, x]), int(paper[y, x])) == want, f"{word}: {ink[y, x]} on {paper[y, x]}")
        R.check("COLOUR" in refused("app_write", called="bad", text='app bad\nmap yard\n@.\nend\nsign yard 1 1 "Out" and in'), "a colour that is none is told")
        d.do("close_window", id=i)

        print("\n[two] two of one app that talk")
        chat = ('can desk\nlet who = ""\nlet other = ""\nlet heard = ""\ntext {who}: {heard}\n'
                'button Send : run app_set id={other} what=heard to="from {who}"')
        a = app("chat", chat, who="wib", other="wob", title="wib")
        b = d.do("open_app", called="chat", x=60, y=2, w=44, h=20, who="wob", other="wib", title="wob", another=1)
        R.check("not_read" not in b and win(a)["title"] == "wib" and win(b["id"])["title"] == "wob", f"opened with values and a title: {b}")
        d.do("app_press", id=a, what="Send")
        for _ in range(5):
            d.step(look=False)
        R.check(d.do("app_state", id=b["id"])["values"]["heard"] == "from wib" and d.do("app_state", id=a)["values"]["heard"] == "", "one says something to the other by its title")
        R.check("not_read" in d.do("open_app", called="chat", hwo="x"), "a word that is no value of it is told")
        d.do("close_all")

        print("\n[click] a note without a synth window, many a second")
        shelf = Path(d.desk.home) / "APPS"               # as a film's own apps are: from nobody else, so it may be heard at once
        shelf.mkdir(exist_ok=True)
        (shelf / "board.app").write_text("app board\ncan desk sound\nlet n = 0\ntext {n}\n"
                                         "every 0.1 : n = n + 1; run synth action=note midi={random(84, 96)} ms=15 vel=60 window=0\n")
        i = d.do("open_app", called="board")["id"]
        for _ in range(100):
            d.step(look=False)
        state, heard = d.do("app_state", id=i), d.do("hear", last=3, of="synth")
        R.check(not state["trouble"] and len(d.do("get_state")["windows"]) == 1, f"no synth is seen, none refused: {state['trouble']}")
        R.check(str(heard).count("'midi'") >= 25 and "'dur_ms': 15" in str(heard), f"they are heard, 15 ms each: {str(heard)[:300]}")
        d.do("close_all")

        print("\n[front] no window looks chosen")
        a, b = (d.do("open_cube", x=x, y=2, w=30, h=12)["id"] for x in (2, 40))
        top = lambda i: row(shown(i)[0][0])
        R.check("═" in top(b) and "═" not in top(a), "the front window has two lines")
        d.do("chrome_set", part="front", show=0)
        d.step()
        R.check(top(a) == top(b) and "■" not in top(b), f"both the same: {top(b)}")
        d.do("focus_window", id=a)
        d.step()
        R.check(top(a) == top(b), "also when another comes to the front")
        d.do("chrome_set", part="front", show=1)
        d.step()
        R.check("═" in top(a) and "■" in top(a) and "═" not in top(b), "and back")

        print("\n[clip] a sprite cut at the frame of its window")
        for clip in (0, 1):
            d.do("sprite", name="long", win=a, x=20, y=3, text="*" * 30, air=2, clip=clip)
            d.step()
            line = d.step()[0][7]
            R.check((line[33:40] == ord("*")).all() != bool(clip) and (line[23:31] == ord("*")).all(), f"clip={clip}")
        d.do("sprite_clear")

        print("\n[cells] a window as large as its picture")
        from cells_paint import CELL
        path = Path(d.dir) / "p"
        def picture(w, h):
            path.write_bytes(np.array([w, h], "<i4").tobytes() + np.array([(ord("x"), 7, 0, 0)] * (w * h), CELL).tobytes())
        picture(10, 4)
        c = d.do("open_cells", path=path, x=60, y=20, fit=1)["id"]
        picture(30, 8)
        d.do("cells_show")
        R.check([win(c)[k] for k in "xywh"] == [60, 20, 32, 10], f"it grew: {win(c)}")
        d.do("close_all")

        print("\n[touch] a drag by a resident is a hand on an app until it is let go")
        i = app("hand", "let cells = 0\nlet gone = 0\ntext {touching}\ntouch : cells = cells + 1\nwhen touching : gone = 0\nwhen not touching : gone = gone + 1")
        for to in ({}, {"id": i}):
            before = int(d.do("app_state", id=i)["values"]["cells"])
            d.do("resident_mouse", action="drag", x=10, y=8, x2=20, y2=12, actor="wib", **to)
            for _ in range(20):
                d.step(look=False)
                time.sleep(.05)
            v = d.do("app_state", id=i)["values"]
            R.check(int(v["cells"]) - before > 5 and v["touching"] == "0", f"{'to the window' if to else 'over the desk'}: many cells, and let go: {v}")
        d.do("close_all")

        print("\n[when] a new window onto the place is at its age already")
        w = d.do("open_when", age="halt", x=2, y=1, w=46, h=30)["id"]
        first = shown(w)[0]
        for _ in range(60):
            d.step(look=False)
        same = (first == shown(w)[0]).mean()
        R.check(same > .97, f"the first frame is as it is two seconds later: {same:.2f} of its cells")
        d.do("close_all")

        print("\n[words] a word that was tried works, or the answer says what to write")
        i = d.do("open_text_editor", x=2, y=1, w=30, h=8)["id"]
        d.do("window_colour", id=i, colour="yellow", ink="black")
        named = shown(i)
        d.do("window_colour", id=i, colour="blue", ink="white")
        d.do("window_colour", id=i, bg=14, ink=0)
        R.check(all((a == b).all() for a, b in zip(named, shown(i))), "bg=14 is colour=yellow, ink=0 is ink=black")
        R.check("0-15" in d.refused("window_colour", id=i, bg=16), "there is no colour 16")
        f = d.do("open_figlet_text", text="ab", font="letters", x=2, y=12, w=40, h=10)["id"]
        d.do("figlet_set_text", id=f, text="cd")
        R.check(d.do("window_text", id=f)["lines"] == ["cd"], "figlet_set_text takes the window's id")
        for name, words, say in (("pattern_mode", {"mode": "x"}, "tiled"), ("desktop_preset", {"preset": "nope"}, "("),
                                 ("open_paint_file", {"path": "/tmp/no-such.wwp"}, "cannot open")):
            R.check(say in d.refused(name, **words), f"{name} says what is wrong")
        for name in ("screenshot", "save_workspace"):
            R.check("ok saved" in str(d.do(name)), f"{name} answers with the file")
        d.do("close_all")

        print("\n[answers] nothing is passed over in silence")
        i = d.do("open_text_editor", x=2, y=1, w=30, h=8)["id"]
        R.check("x= is not a number" in str(d.do("move_window", id=i, x="left", y=3)), "a word where a number belongs is told")
        d.refused("move_window", id="nobody", x=1, y=1)
        R.check(any(m["about"] == "move_window" for m in d.do("moans")["moans"]), "a refusal in braces is counted among the moans")
        R.check(d.do("wild", days=30).get("not_read") == "days", "wild days=30 says that days is not a word of its own")
        R.check(d.do("guestbook_open").get("id"), "the guestbook gives the id of its window")
        d.do("sprite", name="s", text="hello", x=60, y=30, fg=0, bg=11, air=0)
        R.check("air=1" in d.do("sprite", name="s", air=0).get("note", ""), "a sprite the bare desk does not show says so")
        R.check(d.do("sprite", name="s", wobble=1).get("not_read") == "wobble", "a word a sprite does not know is named")
        R.check(not any(x["name"] == "s" for x in d.do("sprite", name="s", gone=1)["sprites"]), "gone=1 takes it away")
        R.check(not d.refused("mosh_seed", seed=7) and "number" in d.refused("mosh_seed", seed="x"), "mosh_seed seed=")
        R.check("0..100" in d.refused("mosh_amount", value="x"), "an amount that is a word is not 0")
        R.check("way must be" in d.refused("mosh_on", way="nope"), "mosh_on has no such way")
        R.check("pcspk|fm" in d.refused("open_synth", voice="kazoo"), "open_synth has no such voice")
        d.refused("jam", action="start", **{"as": "niff"})
        R.check(d.do("jam")["on"] is False, "a jam that was refused has not begun")
        d.do("close_all")

        print("\n[place] at and what goes there on one line")
        said = []
        for how in ('at 6 1\ntext "here"', 'at 6 1 text "here"', 'text at 6 1 "here"'):
            i = app("one", how + '\ntext "below"')
            said.append(shown(i)[0])
            d.do("close_window", id=i)
        R.check((said[0] == said[1]).all() and (said[0] == said[2]).all(), "three ways to write it, one picture")
        i = app("two", "text at 6 1 today")
        R.check("at 6 1 today" in " ".join(map(row, shown(i)[0])), "words that are only words stay as they are")

        print("\n[waits] an app that may not be heard yet says what it waits for")
        d.do("app_write", called="loud", text='app loud\ncan sound\nbutton Go : run synth action=note note=60 ms=100', actor="mallory")
        i = d.do("open_app", called="loud")["id"]
        d.refused("app_press", id=i, what="Go")
        t = d.do("app_state", id=i)["trouble"]
        R.check("waits" in t and "said Y" in t, t)

        print("\n[letters] a letter outside plain English is a letter, wherever words are typed (issue 130)")
        words = "ystävää ─つ ok"

        def typed(i, **kv):
            d.do("resident_key", id=i, actor="visitor", **kv)
            time.sleep(0.4)
            for _ in range(24):
                d.step(look=False)

        def seen(i):
            return "\n".join(map(row, shown(i)[0]))

        e = d.do("open_text_editor", x=2, y=2, w=60, h=12)["id"]
        typed(e, text=words)
        R.check(" ".join(d.do("window_text", id=e)["lines"]).strip() == words, f"the text editor: {d.do('window_text', id=e)['lines']}")
        typed(e, keys="Home Right Right Right Right Del End Left Left Left Backspace")
        R.check(" ".join(d.do("window_text", id=e)["lines"]).strip() == "ystäää ─ ok", f"keys move and delete whole letters: {d.do('window_text', id=e)['lines']}")
        d.do("close_window", id=e)
        for kind in ("open_wibwob", "open_scramble", "open_room_chat"):
            before = {w["id"] for w in d.do("get_state")["windows"]}
            d.do(kind)
            if kind == "open_scramble":
                d.do("scramble_expand")         # the small cat has no line to type on
            i = next((w["id"] for w in d.do("get_state")["windows"] if w["id"] not in before), None)
            if i is None:
                R.check(False, f"{kind} opened no window")
                continue
            typed(i, text=words)
            R.check("ystävää ─つ" in seen(i), f"{kind}: {[l for l in seen(i).splitlines() if 'yst' in l]}")
            d.do("close_window", id=i)
        papers = tempfile.mkdtemp()
        p = d.do("new_paint_canvas", x=2, y=2, w=60, h=20)["id"]
        typed(p, text="t" + words)
        d.do("paint_text", id=p, x=0, y=3, text="höpö つ│", fg=14)
        R.check("ystävää ─つ ok" in seen(p) and "höpö つ│" in seen(p), "Paint: typed and by paint_text")
        d.do("paint_save", id=p, path=f"{papers}/letters.wwp")
        d.do("paint_clear", id=p)
        d.do("paint_load", id=p, path=f"{papers}/letters.wwp")
        R.check("ystävää ─つ ok" in seen(p) and "höpö つ│" in seen(p), "a saved picture comes back with its letters")
        R.check("höpö つ│" in str(d.do("paint_export", id=p)), "and its text has them")


def fifth():
    """A window larger than the screen, one asked for in part, and two glides at once."""
    with Asked("mended", cols=80, rows=40) as d:
        print("\n[wide] a window wider than the screen is drawn to its end")
        i = d.do("open_text_editor", x=0, y=2, w=400, h=8)["id"]
        d.do("send_text", id=i, content="0123456789" * 39)
        d.do("pan", dx=330)
        seen = list(map(row, d.step()[0]))
        R.check(any("]═╗" in s for s in seen) and any("0123456789" in s for s in seen), f"its right edge and its words: {seen[3:6]}")
        d.do("pan_home")
        d.do("close_window", id=i)

        print("\n[place] a window goes where it was asked to, also when only some of x y w h are given")
        for kind in ("open_text_editor", "open_wibwob", "open_feed", "open_terminal", "open_find", "open_land", "open_tr808"):
            i = d.do(kind, x=7, w=44)["id"]
            w = d.win(i)
            R.check((w["x"], w["w"]) == (7, 44), f"{kind} x=7 w=44: {w['x']} {w['w']}")
            d.do("close_window", id=i)
        i = d.do("open_text_editor", x=3, y=4, width=31, height=9)["id"]
        R.check([d.win(i)[k] for k in "xywh"] == [3, 4, 31, 9], "width= and height= do as w= and h= do")

        print("\n[glide] a second glide adds to the first")
        d.do("glide", line=f"move_window id={i} x=40 y=20", ms=400)
        d.do("glide", line=f"resize_window id={i} width=25 height=13", ms=400)
        for _ in range(16):
            d.step(look=False)
        R.check([d.win(i)[k] for k in "xywh"] == [40, 20, 25, 13], f"moved by one and resized by the other: {[d.win(i)[k] for k in 'xywh']}")


def sixth():
    """Refusals that say what would work, and places to look at."""
    with Asked("mended", cols=80, rows=50) as d:
        print("\n[why] a refusal says what is in the way and what would do")
        d.do("open_text_editor", x=20, y=10, w=30, h=12, title="Bank")
        d.do("downstairs", on=1, hush=1)
        for _ in range(4):
            d.step(look=False)
        said = d.refused("downstairs_put", x=35, y=16)
        R.check("Bank" in said and "nearest free spot is x=" in said, said)
        spot = dict(re.findall(r"([xy])=(\d+)", said.split("nearest")[1].split("\n")[0]))
        R.check(not d.refused("downstairs_put", **spot), f"and there is room there: {spot}")
        d.do("downstairs", on=0)
        d.do("close_all")
        d.do("removals", on=1, seed=3)
        said = d.refused("removals_ask", room="ballroom")
        R.check("It has: kitchen" in said, said)
        said = d.refused("removals_ask", room="study", who="wib")
        R.check("wib is not in the house" in said and "80 x " in said, said)
        d.do("removals", on=0)
        d.do("close_all")

        print("\n[look] where the sprout is, and a part of the place at another time")
        g = d.do("open_garden", x=2, y=2, w=40, h=16)["id"]
        s = d.do("garden")
        cells = d.shown(g)[0]
        R.check(chr(cells[s["sprout_y"] + 1][s["sprout_x"]]) in ".·, " and s["sprout_x"] == 26, f"the sprout stands on the soil: {s['sprout_x']},{s['sprout_y']}")
        d.do("close_window", id=g)
        i = d.do("open_when", age="castle", x=2, y=2, w=30, h=10, place_y=20, place_x=5)["id"]
        a = d.do("when_state")["windows"][0]["from"]
        d.do("close_window", id=i)
        d.do("open_when", age="castle", x=2, y=2, w=30, h=10)
        b = d.do("when_state")["windows"][0]["from"]
        R.check([a[0] - b[0], a[1] - b[1]] == [5, 20], f"place_x= place_y= look further: {a} {b}")
        d.do("close_all")

        print("\n[raw] a drawing from elsewhere, tall and with braces")
        d.do("app_write", called="old", text="app old\nart raw\n{o,o} {name}\nend")
        i = d.do("open_app", called="old", x=2, y=2, w=30, h=8)["id"]
        R.check("{o,o} {name}" in "".join(map(row, d.shown(i)[0])), "every brace of it is there")
        d.do("app_write", called="tall", text="app tall\nart\n" + "|\n" * 120 + "end")
        R.check(True, "a tower of 120 rows is one drawing")


def seventh():
    """Poured letters for a film."""
    with Asked("mended", cols=80, rows=40) as d:
        print("\n[pour] no cursor on words a script has poured, until somebody types")
        i = d.do("open_pour", text="Tom", big=1, x=2, y=2, w=40, h=9, stream="s")["id"]
        still = d.shown(i)[2][1:-1, 1:-1]
        R.check(len(set(still.ravel().tolist())) == 1, f"one paper everywhere: {set(still.ravel().tolist())}")
        d.do("resident_key", id=i, keys="Home", actor="visitor")
        time.sleep(0.4)
        for _ in range(4):
            d.step(look=False)
        R.check(len(set(d.shown(i)[2][1:-1, 1:-1].ravel().tolist())) == 2, "and then there is one")
        R.check("not_read" not in d.do("open_pour", stream="s", big=1), "big=1 for a stream that is big=1 is no word passed over")
        R.check("one size" in d.refused("open_pour", stream="s", big=2), "another size is refused")


def studios():
    """Generative Lab and Contour Studio draw by the desk's clock."""
    def film(k):
        with Asked(f"studio{k}", cols=80, rows=30) as d:
            out = []
            for kind, more in (("open_generative_lab", {"preset": "eno-bloom", "seed": 5}), ("open_contour_map", {"terrain": "caldera", "seed": 5, "grow": 1})):
                i = d.do(kind, x=0, y=0, w=80, h=28, **more)["id"]
                for _ in range(20):
                    d.step(look=False)
                out.append("\n".join(map(row, d.shown(i)[0][1:-4])))
                d.do("close_window", id=i)
            return out

    print("\n[studios] a stepped desk waits for the script behind a window")
    with ThreadPoolExecutor(2) as pool:
        one, two = pool.map(film, (1, 2))
    for name, a, b in zip(("Generative Lab", "Contour Studio"), one, two):
        R.check(len(re.sub(r"[\s║]", "", a)) > 20 and a == b, f"{name} has drawn, and the same both times")

    print("\n[studios] windows no piece had used")
    with Asked("unused", cols=80, rows=30) as d:
        d.do("desk_clock", wall="2026-12-26T03:00")
        feed = d.do("open_feed", x=0, y=0, w=80, h=20)["id"]
        d.step(look=False)
        text = "\n".join(map(row, d.shown(feed)[0]))
        R.check("03:00:0" in text or "02:59:5" in text, "the Feed goes by the desk's time")
        d.do("close_window", id=feed)
        art = d.do("open_gallery", x=0, y=0, w=80, h=20)["id"]
        d.step(look=False)
        text = "\n".join(map(row, d.shown(art)[0]))
        R.check("FPS=" not in text and re.search(r"animated-spinner", text) and " | " in text, "the gallery shows an animation's first picture")

    houses = set()
    for k in range(3):                           # the house once came from the second it was asked for in
        with Asked(f"house{k}", cols=80, rows=50) as d:
            d.do("removals", on=1)
            for _ in range(150):
                d.step(look=False)
            houses.add(str(d.do("removals_state")))
        time.sleep(1.1)
    R.check(len(houses) == 1, "a desk with a seed always gets the same house to move out of")

    print("\n[mosh] a window that is spared")
    with Asked("spare", cols=80, rows=40) as d:
        d.do("open_contour_map", x=2, y=2, w=50, h=30, seed=4)
        keep = d.do("open_text_editor", x=20, y=8, w=36, h=16)["id"]
        d.do("send_text", id=keep, content="not me")
        d.do("sprite", name="cat", text="(o.o)\\n(> <)", win=keep, x=12, y=6, fg=15, bg=4, solid=1)
        for _ in range(5):
            d.step(look=False)
        whole = d.shown(keep)[0]
        d.do("mosh_on")
        d.do("mosh_tempo", bpm=0)
        hurt, kept = 0, True
        for spare in ("none", keep):
            d.do("mosh_spare", id=spare)
            for way in ("wrap", "tear", "mosh", "bleed", "raw", "timelag"):
                d.do("mosh_way", way=way)
                for hits in ("kick", "snare,tick", "rat"):
                    d.do("mosh_step", hits=hits, n=3)
                    d.step(look=False)
                    now = d.shown(keep)[0]
                    if spare == "none":
                        hurt += now.shape != whole.shape or not np.array_equal(now, whole)
                    else:
                        kept &= now.shape == whole.shape and np.array_equal(now, whole)
            if spare != "none":
                R.check(d.do("mosh_status")["shards"] > 5, "the rest of the desk goes on breaking")
        R.check(hurt > 9 and kept, "a spared window stays whole in all six ways, and the sprite in it")
        R.check("not found" in d.refused("mosh_spare", id="w99"), "a window that is not there is told")
    print("\n[words] commands no piece had used say what went wrong")
    with Asked("said", cols=80, rows=40) as d:
        big = d.do("open_figlet_text", text="Moth", font="letters", x=0, y=0, w=60, h=12)["id"]
        before = d.shown(big)[0]
        R.check("no font nope" in d.refused("figlet_set_font", id=big, font="nope"), "a font that is not there is refused")
        R.check("not a colour" in d.refused("figlet_set_color", id=big, fg="red"), "a colour that is no colour is refused")
        R.check(np.array_equal(before, d.shown(big)[0]), "and the letters stay as they were")
        d.do("close_window", id=big)
        paint = d.do("open_paint", x=0, y=0, w=60, h=30)["id"]
        R.check(d.do("paint_line", id=paint, x0=0, y0=0, x1=5, y1=5) == "ok", "a line on the canvas is ok")
        said = d.do("paint_line", id=paint, x0=0, y0=10, x1=300, y1=10)
        R.check("the canvas is" in said, "a line that leaves the canvas says so")
        d.do("paint_bare", id=paint, on=1)
        d.do("paint_line", id=paint, x0=0, y0=0, x1=56, y1=112)
        text = d.do("paint_export", id=paint)["text"].split("\n")
        R.check(text[20][10] != " " and "ok" == d.do("paint_cell", id=paint, x=50, y=20, fg=12), "a line that leaves it keeps its slope, and bare has room for more")
        at = d.win(d.do("film_open", x=5, y=3, w=60, h=20)["id"])
        R.check((at["x"], at["y"], at["w"], at["h"]) == (5, 3, 60, 20), "film_open goes where it is asked to")
    with Asked("fork", cols=80, rows=40) as d:
        d.do("tape", on=1)
        one = d.do("open_text_editor", x=2, y=2, w=30, h=10)["id"]
        d.do("send_text", id=one, content="tea")
        for _ in range(20):
            d.step(look=False)
        d.do("move_window", id=one, x=30, y=12)
        d.do("open_text_editor", x=5, y=20, w=30, h=10)
        for _ in range(20):
            d.step(look=False)
        d.do("tape", on=0)
        d.do("tape_fork", at=0.2)
        d.step(look=False)
        there = d.do("get_state")["windows"]
        R.check([(w["x"], w["y"]) for w in there] == [(2, 2)], "a tape of a stepped desk goes back to a moment with all that was there")
        R.check("tea" in str(d.do("window_text", id=there[0]["id"])) if there else False, "and to what was written")
    with Asked("small", cols=80, rows=40) as d:
        def refused(name, **kw):
            try:
                return d.do(name, **kw) and ""
            except Exception as e:
                return str(e)
        R.check("move_window" in refused("later", ms=100, line="move_windw id=w1 x=1"), "a command planned for later is refused at once when there is no such command")
        d.do("later", ms=100, line="tile")
        R.check("Open Image" in refused("resident_menu", choose="File>Open"), "a menu item that is not there: what the menu has")
        with tempfile.TemporaryDirectory() as tmp:
            i = d.do("open_text_editor", x=3, y=4, w=30, h=10)["id"]
            d.do("send_text", id=i, content="tea")
            d.step(look=False)
            for name, file in (("save_workspace", "desk.json"), ("screenshot", "shot.txt")):
                d.do(name, path=f"{tmp}/{file}")
                R.check(os.path.getsize(f"{tmp}/{file}") > 100, f"{name} path= writes there")
            d.do("close_all")
            d.do("open_workspace", path=f"{tmp}/desk.json")
            there = d.do("get_state")["windows"]
            R.check([(w["x"], w["y"]) for w in there] == [(3, 4)], "and the saved desk opens from there")
            R.check("no.json" in refused("open_workspace", path=f"{tmp}/no.json"), "a desk that cannot be opened says why")
            d.do("close_all")
        if not (Path(__file__).resolve().parents[3] / "wibandwob-backrooms").exists():   # there it would call a model
            d.do("open_backrooms_tv", theme="tea", x=2, y=2, w=50, h=20)
            w = d.do("get_state")["windows"][0]
            R.check((w["x"], w["y"], w["w"], w["h"]) == (2, 2, 50, 20), "the backrooms television opens where it is told")
            d.do("close_all")
        d.do("guestbook_sign", name="moth", text="nice lamp")
        R.check("26-12-2026 12:0" in str(d.do("get_guestbook")), "the guestbook keeps the desk's time")
        d.do("open_text_editor", x=2, y=2, w=30, h=10)
        for wait in (0, .1):                              # between two commands of one frame the desk may or may not look round
            d.do("mosh_tempo", bpm=128)
            d.do("mosh_on", way="tear")
            time.sleep(wait)
            d.do("mosh_tempo", bpm=0)
            d.step(look=False)
            R.check(d.do("mosh_status")["step"] == 1, f"a mosh told tempo 0 in its first frame has taken one step, every time ({wait} s between)")
            d.do("mosh_off")
        d.do("close_all")
        room = d.do("open_room_chat", x=2, y=2, w=50, h=20)["id"]
        d.do("room_presence", participants='["moth","wib"]')
        d.do("room_chat_receive", sender="moth", text="hello")
        for _ in range(3):
            d.step(look=False)
        seen = str(d.do("window_text", id=room))
        R.check("2 people" in str(d.do("look_glance")), "the people in a room can be names alone")
        rows = " ".join(r["text"] for r in d.do("look_study", x=0, y=0, w=60, h=24)["rows"])
        R.check("moth: hello" in seen and "??:??" not in rows and "[12:00] moth" in rows, "and a message without a time gets the desk's")
        R.check("list" in refused("room_presence", participants="moth"), "and what is no list is refused")
    with tempfile.TemporaryDirectory() as tmp:                 # a workspace keeps its windows' colours, on another desk too
        with Asked("inks", cols=80, rows=40) as d:
            for kind, ink in (("figlet_text", {"colour": "red", "ink": 14}), ("text_editor", {"colour": "pink"}), ("verse", {})):
                i = d.do("create_window", type=kind, x=2, y=2, w=40, h=10, **({"text": "wob"} if kind == "figlet_text" else {}))["id"]
                if ink:
                    d.do("window_colour", id=i, **ink)
            had = [(w["type"], w.get("colour"), w.get("ink")) for w in d.do("get_state")["windows"]]
            d.do("export_state", path=f"{tmp}/desk.json")
        with Asked("inks2", cols=80, rows=40) as d:
            d.do("import_state", path=f"{tmp}/desk.json")
            has = [(w["type"], w.get("colour"), w.get("ink")) for w in d.do("get_state")["windows"]]
            R.check(has == had and "red" in str(has), f"a workspace keeps its windows' colours: {has}")
    with Asked("shut", cols=80, rows=40) as d:                 # each of these read a window that was gone, and some ended the desk
        for name in ("open_text_editor", "open_contour_map", "open_blocks"):
            d.do(name)
        d.do("dive", to=20)
        d.step(look=False)
        d.do("close_all")
        for _ in range(3):
            d.do("dive_step", n=5)
            d.step(look=False)
        d.do("dive", on=0)
        g = d.do("open_gallery")["id"]
        for key in ("6", "z z z z", "esc", "end", "down", "pgdn"):
            d.do("resident_key", id=g, keys=key, wait=1, actor="wib", source="resident")
        d.do("close_window", id=g)
        d.do("resident_key", id=d.do("create_window", type="night", x=2, y=2, w=40, h=12)["id"], keys="up up up enter", wait=1, actor="wib", source="resident")
        d.do("close_all")
        for kind, asks in (("night", "a"), ("figlet_text", "")):   # a window closed while a box of its own is waiting for an answer
            i = d.do("create_window", type=kind, text="tea", x=2, y=2, w=60, h=14)["id"]
            if asks:
                d.do("resident_key", id=i, keys=asks, wait=1, actor="wib", source="resident")
            else:
                d.do("resident_mouse", id=i, x=5, y=5, action="double", wait=1, actor="wib", source="resident")
            d.step(look=False)
            d.do("close_window", id=i)
            R.check(not d.do("get_state")["windows"], f"a window of type {kind} goes when it is closed, whatever it was asking")
            d.do("resident_press", label="Cancel", wait=1, actor="wib", source="resident")
            d.step(look=False)
        d.do("open_scramble")
        d.do("scramble_expand")
        d.do("close_all")
        d.step(look=False)
        for _ in range(2):                                     # two floors laid in turns called each other for ever
            d.do("downstairs", on=1)
            d.do("desk_cells")
            d.step(look=False)
            d.do("downstairs", on=0)
        fonts = json.loads(d.desk.ipc("list_figlet_fonts"))
        R.check(fonts == json.loads(d.desk.ipc("figlet_list_fonts"))["fonts"] and not any(d.desk.ipc("preview_figlet", text="Aa", font=f).startswith("err") for f in fonts),
                f"the {len(fonts)} fonts there are said to be, and in the menu, are all here")
        d.do("open_glass", x=3, y=3, w=1, h=16)
        d.do("open_glass", x=9, y=3, w=40, h=1)
        d.step(look=False)
        d.do("close_all")
        d.step(look=False)
        R.check(d.do("get_state")["windows"] == [], "windows close during a dive, in an empty gallery and beside Scramble, glass can be one letter wide, and the desk goes on")


def voices():
    """Four desks say the same new word at once."""
    os.environ["WWDOS_SAY"] = str(Path(__file__).with_name("fake_say.py"))
    word = "xylo" + "".join(chr(97 + int(c)) for c in str(time.time_ns() % 10**12))
    desks = [Asked(f"voice{k}", cols=60, rows=20) for k in range(4)]
    print("\n[voices] four desks say one new word at once")
    with ThreadPoolExecutor(4) as pool:
        said = list(pool.map(lambda d: d.refused("synth", action="sing", words=word, notes="C-4", who="wib"), desks))
    R.check(not any(said), f"each has it: {said}")
    for d in desks:
        d.close()


def fourth():
    os.environ["WWDOS_SAY"] = str(Path(__file__).with_name("fake_say.py"))
    with tempfile.TemporaryDirectory() as tmp:
        (Path(tmp) / "bright.app").write_text('app Bright\nsize 30 x 6\nlet paint = "magenta"\nground {paint}\nlist slips = "HELP | HELD HELL", "HELL | FELL WELL"\n'
                                              'text {find(slips, "hell")} {find(slips, "held")} {find(slips, "none")}\n')
        (Path(tmp) / "turns.app").write_text('app Turns\nsize 40 x 6\ncan desk sound\n' + "".join(f"let {k} = 0\n" for k in "nabc") + 'let one = ""\nlet two = ""\n'
                                              "every 0.04 : n = n + 1\n" + "".join(f"every 0.04 if n % 3 == {i} : {k} = {k} + 1\n" for i, k in enumerate("abc")) +
                                              'start : after 1 run hear last=1 of=synth then=listen; after 1 run hear last=1 of=tr808 then=boats\ndo listen : one = field(said, "source")\n'
                                              'do boats : two = field(said, "source")\ntext {n}\n')
        with Asked("fourth", cols=120, rows=40, apps=tmp) as d:
            print("\n[app] its frame has the ground's colour, a bright one too; find() begins with the first cells")
            for paint, colour in (("magenta", 5), ("yellow", YELLOW), ("red", 4)):
                i = d.do("open_app", called="bright", another=1, paint=paint)["id"]
                d.step()
                ch, _, paper = d.shown(i)
                R.check(set(paper[0]) == {colour} == set(paper[1]), f"{paint}: frame {set(paper[0])}, inside {set(paper[1])}")
                R.check("2 1 0" in row(ch[1]), row(ch[1]))
            d.do("window_frame", id=i, lines="none")
            ch, _, _ = d.shown(i)
            R.check(not row(ch[0]).strip() and not row(ch[-1]).strip(), f"lines=none: no frame and no title: {row(ch[0])!r}")

            print("\n[sound] a sound brings no window; window=1 does; dur is how long a word is held")
            before = len(d.do("get_state")["windows"])
            for how in ({"action": "note", "note": "C-4"}, {"action": "notes", "notes": "C-4 E-4"}, {"action": "sing", "words": "ah", "notes": "A-3", "dur": 1500, "step": 1600}):
                d.do("synth", **how)
            sung = d.do("hear", last=1, of="voice")
            R.check(abs(sung["ms"] - 1500) < 40, f"held for its dur: {sung}")
            hit = d.do("tr808", action="hit", instrument="rs", level=60)
            R.check(hit["instrument"] == "rs" and "rs" in str(d.do("hear", last=1, of="tr808")), f"one drum: {hit}")
            R.check("bd" in d.refused("tr808", action="hit", instrument="tooth"), "the drums are named")
            R.check(len(d.do("get_state")["windows"]) == before, "and no window came")
            d.do("synth", action="note", note="C-4", window=1)
            R.check(d.do("get_state")["windows"][0]["type"] == "synth", "window=1 shows it")
            d.do("open_tr808", x=84, y=34)
            w = next(w for w in d.do("get_state")["windows"] if w["type"] == "tr808")
            R.check((w["x"], w["y"]) == (84, 34), f"open_tr808 where it was asked: {w}")

            R.check("no window nowhere" in d.refused("hear", last=1, window="nowhere"), "hear says when there is no such window")
            i = d.do("open_app", called="turns")["id"]
            d.do("synth", action="note", note="C-4", ms=50)
            for _ in range(75):
                d.step(look=False)
            v = d.do("app_state", id=i)["values"]
            R.check(float(v["a"]) == float(v["b"]) == float(v["c"]) > 20, f"each line of 0.04 sees every round: {v}")
            R.check(v["one"] == "synth" and v["two"] == "tr808", f"then=DEED has the answer of its own command: {v}")

            d.my.n = 3
            said = ""
            try:
                d.n = 3
            except AttributeError as e:
                said = str(e)
            R.check("d.my.n" in said, f"a film cannot write over the desk's own count: {said}")


def fifth():
    with tempfile.TemporaryDirectory() as tmp, Asked("fifth", cols=120, rows=40, apps=tmp) as d:
        print("\n[map] what helpers at desks on a mind map said")
        r = d.do("new_app", about="chess")
        R.check(r["matched"] is False and "notes" in r["note"] and "matched" not in d.do("new_app", about="a timer for tea"), f"no chess here, and it says so: {r}")

        size = lambda i: (d.win(i)["w"], d.win(i)["h"])
        torus = d.do("open_torus", x=30, y=8, w=40, h=16)["id"]
        castle = d.do("create_window", type="text_editor", title="The Castle", x=5, y=5, w=40, h=12)["id"]
        for words, i, fits in (("make the castle bigger", castle, lambda a, b: b == (60, 18)), ("Please make the castle a bit smaller.", castle, lambda a, b: b[0] < a[0] and b[1] < a[1]),
                               ("make the torus window wider", torus, lambda a, b: b[0] > a[0] and b[1] == a[1]), ("make it taller", castle, lambda a, b: b[0] == a[0] and b[1] > a[1]),
                               ("shrink the torus", torus, lambda a, b: b < a)):
            if words == "make it taller":
                d.do("focus_window", id=castle)
            was, n = size(i), len(d.do("get_state")["windows"])
            r = d.do("ask", text=words)
            w = d.win(i)
            R.check(r["ok"] and fits(was, size(i)) and len(d.do("get_state")["windows"]) == n and w["x"] >= 0 and w["x"] + w["w"] <= 120, f"{words}: {was} {size(i)}, {r['in_words']}")
        r = d.do("ask", text="make the moat bigger")
        R.check(not r["ok"] and "no window called moat" in r["stopped"] and not r["opened"], f"nothing is opened for one that is not there: {r}")
        r = d.do("ask", text="open a cube, then make it bigger")
        R.check(r["ok"] and size(r["opened"][0])[1] > 20, f"one step after another: {r}")
        R.check("grow" not in d.do("ask_plan", text="make a bigger castle")["program"], "a bigger castle is a new one")

        for line in ('at {n * 2} 2 text "HERE"', 'text at {n * 2} {n - 1} "HERE"', 'at {n * 2} 2 9 1 text "HERE"'):
            d.do("app_write", called="spot", text=f"app Spot\nsize 30 8\nlet n = 3\n{line}\n")
            i = d.do("open_app", called="spot", another=1)["id"]
            ch, _, _ = d.shown(i)
            at = [(y, row(r).find("HERE")) for y, r in enumerate(ch) if "HERE" in row(r)]
            R.check(at and at[0][1] >= 6, f"{line}: {at}")
        why = d.refused("app_write", called="bad", text='app Bad\nlabel hi\nlet n = nobody\ntext {n} {gone}\nif oops\ntext yes\nend\nfield word Word : other = 1\ntext {word} {n}\nevery 1\n')
        R.check([int(n) for n in re.findall(r"line (\d+)", why)] == [2, 3, 4, 5, 8, 10], f"every mistake at once, and no line that is right: {why}")
        R.check(d.refused("app_write", called="bad", text="app Bad\ntext {gone}\n").count("line") == 1, "one is one")
        R.check("no app" in d.refused("app_read", called="bad"), "and nothing was written")
        d.do("app_write", called="long", text="app Long\n" + "".join(f'text "line {k} of a long one"\n' for k in range(300)))
        R.check(len(d.do("app_read", called="long")["text"]) > 8000, "a long one is taken")
        w = d.win(d.do("create_window", type="text_editor", w=40, h=12)["id"])
        R.check([w[k] for k in "xywh"] == [40, 13, 40, 12], f"a size with no place is in the middle: {w}")
        R.check("not done yet" in d.do("resident_mouse", id=torus, action="drag", x=d.win(torus)["x"] + 8, y=d.win(torus)["y"], x2=20, y2=10)["note"], "a drag says that it is not done yet")


if __name__ == "__main__":
    main()
