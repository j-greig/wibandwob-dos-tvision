#!/usr/bin/env python3
"""The film tools: the kit's commands, big letters, the check for flashing, windows between the cells, and what the desk got for films.

    WWDOS_BIN=build/app/wwdos python3 tests/test_film_kit.py [name of a test ...]

Starts its own desktops. About 20 s. Needs tools/requirements-film.txt, ffmpeg and tmux.
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests" / "resident")]
import numpy as np  # noqa: E402
from PIL import Image  # noqa: E402

import film_check  # noqa: E402
from cells_paint import Painter, read_cells, write_cells  # noqa: E402
from deskstep import Covered, SteppedDesk  # noqa: E402
from film import SPEAKING, Line  # noqa: E402
from film_bubble import bubble, figlet, hush, say, words  # noqa: E402
from film_sound import Mix, clip as clip_of  # noqa: E402
from resident_lib import Results  # noqa: E402

R = Results()
TMP = tempfile.mkdtemp(prefix="filmkit-")


def kit(*args):
    return subprocess.run([sys.executable, str(ROOT / "tools/film.py"), *args], capture_output=True, text=True, cwd=TMP)


def refused(f):
    try:
        f()
    except (RuntimeError, ValueError):
        return True
    return False


def test_kit():
    R.check(kit("new", "a").returncode == 0, "new makes a folder")
    R.check(kit("new", "a").returncode != 0, "new does not write over a film")
    f = Path(TMP, "a/film.py")
    f.write_text(f.read_text().replace("SECONDS = 12", "SECONDS = 6"))
    r = kit("still", "a", "0.5", "2")
    R.check(r.returncode == 0 and Path(TMP, "a/stills/sheet.png").exists(), f"still {r.stderr[-300:]}")
    r = kit("film", "a", "--from", "1", "--to", "2")
    R.check(r.returncode == 0 and abs(film_check.shape(f"{TMP}/a/piece.mp4")[2] - 25) < .01, f"a piece {r.stderr[-300:]}")
    r = kit("film", "a")
    R.check(r.returncode == 0, f"film {r.stderr[-300:]}")
    r = kit("check", "a")
    R.check(r.returncode == 0 and "6.0" in r.stdout and "1440x1800" in r.stdout, f"check {r.stdout} {r.stderr[-300:]}")
    r = kit("join", "all.mp4", "a/film.mp4", "a/piece.mp4", "a/film.mp4")
    out = kit("check", "all.mp4").stdout
    R.check(r.returncode == 0 and " 13.0" in out, f"join {out} {r.stderr[-300:]}")


def test_your_checks():
    d = Path(TMP, "checks")
    d.mkdir()
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "lavfi", "-i", "color=s=64x64:r=25:d=1", "-f", "lavfi", "-i", "sine=d=1", f"{TMP}/s.mp4"], check=True)
    os.environ["WWDOS_FILM_CHECKS"] = str(d)
    try:
        R.check(kit("join", "j.mp4", "s.mp4", "s.mp4").returncode == 0, "no checks, no fault")
        (d / "mine").write_text('#!/bin/sh\necho "looked at $1"\nexit 1\n')
        R.check(kit("join", "j.mp4", "s.mp4", "s.mp4").returncode == 0, "a file that is no program is left alone")
        (d / "mine").chmod(0o755)
        for args in (("join", "j.mp4", "s.mp4", "s.mp4"), ("check", "s.mp4")):
            r = kit(*args)
            R.check(r.returncode == 1 and "looked at /" in r.stdout and "check mine" in r.stderr, f"your check stops {args[0]} {r.stdout} {r.stderr[-300:]}")
    finally:
        del os.environ["WWDOS_FILM_CHECKS"]


def test_letters():
    rows, _, _ = bubble("Is it raining? I ask for the plants.", big=1)
    R.check(len({len(r) for r in rows[:-1]}) == 1 and len(rows[0]) <= 80, "the rows of a bubble are as long as each other")
    R.check(" " not in "".join(rows[:-1]), "a bubble covers what is under it")
    big = bubble("Bum.", big=2)[0]
    R.check(len(big) - 2 >= 2 * (len(bubble("Bum.")[0]) - 3) and "▀" not in "".join(big), "big=2 is twice as wide and twice as high")
    R.check(refused(lambda: bubble("incomprehensibilities", big=2)) and refused(lambda: bubble("ᐢ")), "what does not fit, or has no letter, is refused")


def test_faces():
    for face in SPEAKING:
        rows, _, _ = bubble("Is it raining? I ask for the plants.", face=face)
        R.check(len({len(r) for r in rows[:-1]}) == 1 and len(rows[0]) <= 80 and " " not in "".join(rows[:-1]), f"{face}: a bubble is whole and solid")
    own = Path(TMP, "own.flf")
    own.write_text(f"flf2a$ 1 1 4 -1 0\n" + "".join(f"{chr(c) if c != 64 else 'a'}{chr(c) if c != 64 else 'a'}@@\n" for c in range(32, 127)))
    R.check(words("Hi", str(own)) == ("HHii",), "a face can be a file")
    R.check(refused(lambda: bubble("Hi", face="no-such-face")) and refused(lambda: bubble("ᐢ", face="small")), "no such face, or no such letter, is refused")
    os.environ["WWDOS_FACES"] = "small,slant"
    figlet.cache_clear(), words.cache_clear()
    R.check(words("Hi", "slant") and refused(lambda: words("Hi", "larry3d")) and refused(lambda: words("Hi", str(own))), "WWDOS_FACES names the only faces there are")
    with SteppedDesk("held", cols=80, rows=50) as d:
        R.check(d.do("open_figlet_text", text="eel", font="small", x=0, y=0) and refused(lambda: d.do("open_figlet_text", text="eel", font="larry3d", x=0, y=0)), "and the desk's own windows keep to them")
        d.do("sprite", name="plain", x=1, y=1, text="a plain word")
    del os.environ["WWDOS_FACES"]
    figlet.cache_clear(), words.cache_clear()
    R.check(refused(lambda: bubble("incomprehensibilities", face="larry3d")), "a word wider than the screen is refused")
    with SteppedDesk("faces", cols=80, rows=50) as d:
        w = d.do("open_figlet_text", text="eel", font="larry3d", x=0, y=0)
        got = d.do("preview_figlet", text="eel", font="larry3d", width=80)
        R.check("/\\_" in str(got), f"the desk's own FIGlet windows know the faces of pyfiglet {w} {got}")


def test_bubble_sides():
    with SteppedDesk("sides", cols=80, rows=50, texture="░") as d:
        for side in ("above", "below", "left", "right"):
            say(d, "wib", "Is it here?", 40, 22, side=side, rows=48)
            d.step()
            ch, _, paper = d.step()
            white = np.argwhere(paper[1:-1] == 15)
            (y0, x0), (y1, x1) = white.min(0), white.max(0)
            tip = {"above": y1 == 22, "below": y0 == 22, "left": x1 == 40, "right": x0 == 40}[side]
            R.check(tip and paper[23, 40] == 15, f"{side}: the tail ends at the point {x0, y0, x1, y1}")
            hush(d, "wib")
        R.check(refused(lambda: say(d, "wib", "Raining", 5, 22, side="left")), "no room on that side is refused")
        R.check(refused(lambda: say(d, "wib", "Raining", 5, 46, side="below", rows=48)), "a bubble does not hang out of the desk")
        say(d, "wib", "It slides up here", 40, 44, side="left")
        d.step()
        ch, _, paper = d.step()
        white = np.argwhere(paper[1:-1] == 15)
        R.check(white.max(0)[0] == 47 and paper[45, 40] == 15 and paper[44, 40] != 15, f"beside a low point it stands higher, its tail on the point {white.min(0), white.max(0)}")
        R.check(refused(lambda: say(d, "wib", "Raining", 5, 46, side="below")), "and the desk's height is known")


def test_a_free_place():
    with SteppedDesk("free", cols=80, rows=50, texture="░") as d:
        for y, h in ((0, 30), (38, 10)):
            w = d.do("open_text_editor", x=0, y=y, w=80, h=h)
            d.do("send_text", id=w["id"], content="\n".join(["words " * 12] * (h - 3)))
        d.step()
        say(d, "wib", "Is it here?", 40, None, rows=48)
        d.step()
        ch, _, paper = d.step()
        rows = np.argwhere((paper[1:-1] == 15).sum(1) > 20)
        R.check(30 <= rows.min() and rows.max() < 38, f"a line with no y goes between the two windows {rows.min(), rows.max()}")
        R.check(Line(0, 1, "wib", "Hello", 3).y is None, "Line(from, to, who, words, x)")


def test_a_line_is_placed_once():
    folder = Path(TMP, "once")
    folder.mkdir()
    one = Mix(.2)
    one.note("C4", 0, .2)
    one.save(folder / "1.wav")
    lines, m = [Line(.1, 1, "pat", "Hello", 1, 1)], Mix(1)
    m.lines(lines, folder)
    loud = float(abs(m.a).max())
    m.lines(lines, folder)
    R.check(loud > 0 and float(abs(m.a).max()) == loud, "the film's sound(m) and the kit do not lay a voice over itself")


def test_own_clips():
    folder = Path(TMP, "clips")
    folder.mkdir()
    for n in ("01 wib.wav", "10.wav", "only-in-here.wav", "door.wav"):
        Mix(.1).save(folder / n)
    line = lambda text, clip="": Line(0, 1, "pat", text, 1, 1, clip=clip)
    got = [clip_of(folder, l, n, TMP) for n, l in ((1, line("Hello")), (2, line("Only in here.")), (3, line("Third")), (10, line("Ten")), (4, line("x", "clips/door.wav")))]
    R.check([g and g.name for g in got] == ["01 wib.wav", "only-in-here.wav", None, "10.wav", "door.wav"], f"each line finds its recording {got}")
    Mix(.1).save(folder / "1.mp3.wav")
    R.check(refused(lambda: clip_of(folder, line("Hello"), 1)), "two for one line are refused")


def test_covered_for_a_second():
    class Fake:
        def __init__(self, *frames):
            self.frames = list(frames)

        def covered(self):
            return self.frames.pop(0)
    long, brief = [("w1", ["a", "b"])], [("w1", ["a"])]
    d, eye = Fake(long, brief, brief, brief, [], brief), Covered(1)
    got = [eye.look(d, k * .5) for k in range(6)]
    R.check(got == [[], [], [("w1", ["a"])], [], [], []], f"only what stays covered for a second is said, and once {got}")


def test_move_ends_a_glide():
    with SteppedDesk("moves", cols=80, rows=30) as d:
        r = d.do("open_garden", x=2, y=8)
        again = d.do("open_garden", x=30, y=8)
        R.check("already_open" not in r and again["already_open"] and again["id"] == r["id"], "a second open_garden says that there is one garden")
        d.do("glide", id=r["id"], x=2, y=0, ms=400)
        d.step()
        d.do("move_window", id=r["id"], x=5, y=-20)
        for _ in range(15):
            d.step()
        w = d.do("get_state")["windows"][0]
        R.check((w["x"], w["y"]) == (5, -20), f"a window that is moved in the middle of a glide stays there {w['x'], w['y']}")


def clip(name, pictures, check=film_check.flashes):
    h, w = pictures[0].shape[:2]
    ff = subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{w}x{h}", "-r", "25", "-i", "-", "-pix_fmt", "yuv420p", f"{TMP}/{name}.mp4"], stdin=subprocess.PIPE)
    ff.communicate(b"".join(p.astype(np.uint8).tobytes() for p in pictures))
    return check(f"{TMP}/{name}.mp4")


def test_flashes():
    def lit(on, colour=(255, 255, 255), part=1.0):
        a = np.zeros((180, 320, 3))
        a[:round(180 * part), :round(320 * part)] = np.array(colour) * on
        return a
    R.check(clip("fast", [lit(f // 3 % 2) for f in range(75)]), "four light flashes a second are found")
    R.check(not clip("slow", [lit(f // 6 % 2) for f in range(75)]), "two a second are not")
    R.check(not clip("small", [lit(f // 3 % 2, part=.12) for f in range(75)]), "a small corner is not")
    R.check(any(k == "red" for _, k, _, _ in clip("red", [lit(f // 3 % 2, (255, 0, 0)) for f in range(75)])), "red is found")
    R.check(not clip("fade", [lit(f / 75) for f in range(75)]), "a slow fade is not")


def test_wide_letters():
    """The face in the menu bar and Japanese: a letter in two cells is on the grid."""
    with SteppedDesk("wide", cols=80, rows=50) as d:
        d.do("open_text_editor", x=4, y=4, w=60, h=12, text="\u3064 \u65e5\u672c \u0f3c \u3064 \u25d5\u203f\u25d5 \u0f3d\u3064")
        for _ in range(4):
            d.step()
        picture = Painter().rgb(*d.step(), cell=16)
        off = clip("wide", [picture] * 30, film_check.off_grid)
        R.check(off == [], f"wide letters pass {off}")
        picture = picture.copy()
        picture[640:672, 200:712] = picture[165:197, 85:597].copy()
        R.check(any(15 < x < 45 for b in clip("laid", [picture] * 30, film_check.off_grid) for x, y in b[3]), "a line laid over it is found, and where it is")


def test_between():
    P = Painter()
    with SteppedDesk("between", cols=80, rows=30, texture="░") as d:
        a = d.do("open_garden", x=2, y=2)["id"]
        write_cells(f"{TMP}/b", np.full((8, 30), 32, np.uint32), np.full((8, 30), 7, np.uint8), np.zeros((8, 30), np.uint8))
        d.do("open_cells", path=f"{TMP}/b", x=34, y=12, w=32, h=10, title="Over it")
        d.do("glide", line=f"move_window id={a} x=21 y=6", ms=1000)
        for _ in range(9):
            d.step()
        d.do("desk_frame", file=f"{TMP}/f")
        whole = P.yuv(*read_cells(f"{TMP}/f"), cell=12)
        layers = d.layers()
        R.check(any(l.id == a and l.x % 1 for l in layers), f"a gliding window stands between the cells {[(l.id, l.x) for l in layers]}")
        R.check(P.layers([l._replace(x=round(l.x), y=round(l.y)) for l in layers], cell=12) == whole, "on whole cells the layers are the screen, shadows too")
        R.check(P.layers(layers, cell=12) != whole, "between them they are not")
        for _ in range(30):
            d.step()
        R.check(len(d.layers()) == 1, "at rest there is one picture")
        R.check(d.covered() == [(a, ["nothing", "yet"])], f"covered words are named {d.covered()}")

        table = np.zeros((256, 3), np.uint8)
        table[1:, 0], table[1:, 2] = np.arange(1, 256), 200
        many = (np.arange(240) % 120 * 2 + 1).astype(np.uint8).reshape(8, 30)
        write_cells(f"{TMP}/many", np.full((8, 30), ord("x"), np.uint32), many[::-1], many, table)
        d.do("close_all")
        i = d.do("open_cells", path=f"{TMP}/many", x=34, y=2, w=32, h=10, title="Many")["id"]
        d.do("glide", line=f"move_window id={i} x=41 y=9", ms=1000)
        for _ in range(9):
            d.step()
        whole = P.deep(d.step()[0], *d.deep, cell=12, yuv=True)
        layers = d.layers()
        flat = P.layers([l._replace(x=round(l.x), y=round(l.y)) for l in layers], cell=12)
        R.check(any(l.x % 1 for l in layers) and flat == whole, "a window of 256 colours keeps them between the cells")


def test_glides_and_lands():
    """A film whose window glides from 1 to 3 s is right; a line laid over it between the cells is found, at rest and beside the glide."""
    folder = Path(TMP, "glides")
    folder.mkdir()
    (folder / "film.py").write_text("""SIZE, CELL, SECONDS, SMOOTH, BARS = (80, 50), 16, 4, True, False
def script(d, f):
    if f == 0:
        d.my.w = d.do("open_text_editor", x=3, y=3, w=40, h=12, text="somebody is at the door and it is raining")["id"]
    if f == 25:
        d.do("glide", id=d.my.w, x=30, y=10, ms=2000)
""")
    r = kit("film", "glides")
    R.check(r.returncode == 0, f"it is filmed {r.stderr[-300:]}")
    made = folder / "film.mp4"
    R.check(film_check.off_grid(made) != [], "its letters do stand between the cells on the way")
    r = kit("check", "glides")
    R.check(r.returncode == 0 and "but for windows on their way" in r.stdout, f"and check lets them {r.stdout} {r.stderr[-500:]}")
    clean = folder / "clean.mp4"
    made.rename(clean)
    line = np.array([[ord(c) for c in "a line laid over the picture"]], np.uint32)
    strip = Painter().rgb(line, np.full(line.shape, 15, np.uint8), np.zeros(line.shape, np.uint8), cell=16)
    Image.fromarray(np.asarray(strip)).save(folder / "line.png")
    for when, a, b in (("at rest", 3.4, 4), ("beside the glide", 1.4, 2.4)):
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(clean), "-i", str(folder / "line.png"), "-filter_complex",
                        f"[0][1]overlay=71:1415:enable='between(t,{a},{b})'", "-crf", "17", str(made)], check=True)
        r = kit("check", "glides")
        R.check(r.returncode == 1 and "film.mp4: " in r.stderr and "44" in r.stderr, f"a line laid over it {when} is found {r.stdout} {r.stderr[-500:]}")


def test_desk():
    with SteppedDesk("fordesk", cols=80, rows=30) as d:
        write_cells(f"{TMP}/c", np.full((6, 20), ord("x"), np.uint32), np.full((6, 20), 7, np.uint8), np.zeros((6, 20), np.uint8))
        a, b = (d.do("open_cells", path=f"{TMP}/c", x=x, y=5, w=22, h=8, title="Title")["id"] for x in (2, 40))
        d.do("window_colour", id=a, colour="brown")

        def screen():
            d.do("desk_frame", file=f"{TMP}/f")
            return read_cells(f"{TMP}/f")
        ch, ink, paper = screen()
        R.check(paper[6, 10] == 6 and ink[6, 12] == 0, "the title of a brown window behind another is black")
        R.check(chr(ch[8, 2]) == "│", "a window behind has a single frame")
        d.do("window_frame", id=a, lines="double", ink=8)
        ch, ink, _ = screen()
        R.check(chr(ch[8, 2]) == "║" and ink[8, 2] == 8, "it can have a double one, in dark grey")
        d.do("window_frame", id=a, lines="auto", ink="auto")
        R.check(chr(screen()[0][8, 2]) == "│", "and its own again")
        R.check(d.do("get_state")["desk_row"] == 1, "desk_row is 1 under the menu bar")
        for part in ("menu", "status"):
            d.do("chrome_set", part=part, show=0)
        d.step()
        ch, _, _ = screen()
        R.check(d.do("get_canvas_size")["desk_row"] == 0 and "File" not in "".join(map(chr, ch[0])) and "Exit" not in "".join(map(chr, ch[-1])), "the bars are gone, and desk_row is 0")
        R.check(chr(ch[5, 40]) == "╔", "a window's row is now the screen's row")
        d.do("chrome_set", part="reset")
        d.step()
        ch, _, _ = screen()
        R.check("File" in "".join(map(chr, ch[0])) and "Exit" in "".join(map(chr, ch[-1])) and [w["h"] for w in d.do("get_state")["windows"]] == [8, 8], "reset brings them back, and no window changed its size")
        d.do("close_window", id=b)


def test_app_goes_on():
    text = 'app t\nlet n = 0\nlet other = {}\nevery 1 : n = n + 1\ntext "n {{n}} {{other}}"'
    with SteppedDesk("goeson", cols=80, rows=30) as d:
        d.do("app_write", called="t", text=text.format(1))
        i = d.do("open_app", called="t")["id"]

        def says():
            d.step()
            return " ".join(d.do("window_text", id=i)["lines"])
        for _ in range(25 * 3 + 12):
            d.step()
        R.check("n 3 1" in says(), f"the timer ran {says()!r}")
        d.do("app_write", called="t", text=text.format(5))
        R.check("n 3 5" in says(), f"a change keeps the value and takes the new line {says()!r}")
        for _ in range(12):
            d.step()
        R.check("n 4 5" in says(), f"and the timer keeps its second {says()!r}")
        d.do("app_write", called="t", text=text.format(5), fresh=1)
        R.check("n 0 5" in says(), f"fresh=1 begins again {says()!r}")


def test_app_foot():
    with SteppedDesk("foot", cols=80, rows=30) as d:
        d.do("app_write", called="t", text="app t\nsize 30 8\ntext top\nat 2 6\nart\n  one\n  two\n  three\n  four\nend\nfoot the foot")
        i = d.do("open_app", called="t")["id"]
        d.do("resize_window", id=i, width=32, height=10)
        d.step()
        w = d.do("get_state")["windows"][0]
        d.do("desk_frame", file=f"{TMP}/f")
        rows = ["".join(map(chr, r[w["x"]:w["x"] + w["w"]])) for r in read_cells(f"{TMP}/f")[0][w["y"] + 1:][:w["h"]]]
        R.check(any("the foot" in r for r in rows), f"a drawing placed low leaves the foot in the window {rows}")


def test_find_on_the_desks_clock():
    with SteppedDesk("finds", cols=100, rows=40) as d:
        i = d.do("open_find", text="put the windows side by side")["id"]

        def answered():
            d.step()
            return any(r.startswith("do ") for r in d.do("window_text", id=i)["lines"])
        R.check(not answered() and any(answered() for _ in range(9)), "the small model answers after 300 ms of the desk's clock, with no waiting")


def test_wait():
    with SteppedDesk("waits", cols=80, rows=30, env={"WWDOS_RATE": "1"}) as d:
        i = d.do("open_notebook", x=2, y=2)["id"]
        r = d.do("resident_key", id=i, keys="Down Up", wait=1)
        R.check(r["count"] == 2 and r["delivered"] + r["refused"] == 2 and r["ok"] == (r["refused"] == 0), f"wait=1 says what became of the keys {r}")


TESTS = {k[5:]: v for k, v in list(globals().items()) if k.startswith("test_")}
if __name__ == "__main__":
    import traceback
    for name in sys.argv[1:] or TESTS:
        print(f"-- {name}")
        try:
            TESTS[name]()
        except Exception:
            traceback.print_exc()
            R.check(False, f"{name} ran to its end")
    sys.exit(R.finish())
