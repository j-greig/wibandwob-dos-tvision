#!/usr/bin/env python3
"""One command for a film of the desk, from an empty folder to a file you can send.

    python3 tools/film.py new   my-film [--size 80x50]     a folder with film.py, a short script that already plays
    python3 tools/film.py still my-film 0.5 4 9.2          those seconds as pictures, and one sheet of them
    python3 tools/film.py film  my-film [--from 4 --to 9]  my-film/film.mp4, with sound; a piece is my-film/piece.mp4
    python3 tools/film.py check my-film [or a film file]   flashing, words covered by a window or a sprite, length and sound
    python3 tools/film.py join  out.mp4 a.mp4 b.mp4 ...    one after another; a film without sound gets silence

Everything a film makes stays in its folder. film.py there says SIZE, SECONDS and LINES (what is said, when), script(d, f),
called before each frame f, and sound(m). See docs/film-kit.md.
"""
import argparse
import importlib.util
import json
import os
import random
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
try:
    from PIL import Image

    import film_check
    from deskstep import Covered, SteppedDesk, between, film
    from cells_paint import Painter
    from film_bubble import hush, say
    from film_sound import Mix, clip, voices
except ImportError as e:
    sys.exit(f"{e}. The film tools need: python3 -m pip install -r {HERE}/requirements-film.txt (tools/cloud_setup.sh does it)")

FPS = 25


class Line(NamedTuple):
    at: float                       # seconds
    to: float
    who: str                        # wib and wob have voices
    text: str
    x: int                          # the tip of the bubble's tail
    y: int | None = None            # None: where the bubble covers the least when it comes
    ink: int = 0
    paper: int = 15
    big: int = 1
    side: str = "above"             # where the bubble stands: above, below, left or right of the point
    clip: str = ""                  # a recording of the line, in the film's folder
    room: int = 0                   # letters in a row at most; 0 is what there is room for
    face: str = ""                  # a FIGlet face for this line; without one, the film's FACE


SPEAKING = "calvin_s", "mini", "shadow", "slant", "small", "standard"      # line faces that carry a sentence: `new` deals one


START = '''"""{name}. Make it with tools/film.py still|film|check {name}"""
from film import FPS, Line
from film_end import show

SIZE = {cols}, {rows}               # cells, menu bar and status line included
CELL = {cell}                       # pixels a cell is wide; it is twice as high
CARD = 8                        # when the end card comes
SECONDS = 12
SEED = 7
BARS = False                    # the menu bar and the status line
SMOOTH = False                  # True: gliding windows move by pixels and land on the grid of cells
DESK_SOUND = 1                  # how loud the desk's own sound is (synth, voices, drum machine); 0 leaves it out
FACE = "{face}"{gap}# the FIGlet face of the bubbles, dealt by chance: change it to one that suits the film. "" is the plain small letters
VOICE = "voice"                 # the folder of the lines' recordings: 01.wav is the first line's, or give a line clip="name.wav"

LINES = [                       # from, to, who, words, where the tail points
    Line(1.0, 4.0, "wib", "Is it raining?", 20, 22),
    Line(4.4, 7.4, "wob", "Only in here.", 58, 40),
]


def script(d, f):
    """Before frame f. d.do(command, ...) is any command of the desk (docs/)."""
    if f == 0:
        d.my.garden = d.do("open_garden", x=4, y=24)["id"]
    if f == 4 * FPS:
        d.do("glide", line=f"move_window id={{d.my.garden}} x=36 y=8", ms=1500)
    if f >= CARD * FPS:         # every film ends on this card, and something of its own happens to it: move card()'s pieces about
        show(d, f / FPS - CARD, *SIZE, "play")


def sound(m):
    m.tune("C4 E4 G4 - C5 - G4 E4", at=0, beat=.25, wave="triangle", gain=.2)
'''


class Film:
    def __init__(self, folder):
        self.dir = Path(folder).resolve()
        path = self.dir / "film.py"
        if not path.exists():
            sys.exit(f"no {path}. Start with: python3 tools/film.py new {folder}")
        sys.modules.setdefault("film", sys.modules[__name__])
        sys.path.insert(0, str(self.dir))
        spec = importlib.util.spec_from_file_location("this_film", path)
        self.m = sys.modules["this_film"] = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.m)
        missing = [n for n in ("SIZE", "SECONDS", "script") if not hasattr(self.m, n)]
        if missing:
            sys.exit(f"{path} does not say {', '.join(missing)}: it is not a film of this kit (docs/film-kit.md), so run it with its own")
        self.size, self.seconds = self.m.SIZE, self.m.SECONDS
        self.lines, self.cell = getattr(self.m, "LINES", []), getattr(self.m, "CELL", 12)
        self.smooth = getattr(self.m, "SMOOTH", False)
        self.voice = self.dir / getattr(self.m, "VOICE", "voice")
        self.rows = self.size[1] - (2 if getattr(self.m, "BARS", True) else 0)
        apps = self.dir / "apps"
        self.desk = dict(apps=str(apps) if apps.is_dir() else None, cols=self.size[0], rows=self.size[1], fps=FPS, seed=getattr(self.m, "SEED", 1), **getattr(self.m, "DESK", {}))

    def play(self, d, f):
        if f == 0 and not getattr(self.m, "BARS", True):
            d.do("chrome_set", part="menu", show=0)
            d.do("chrome_set", part="status", show=0)
        self.m.script(d, f)
        for i, l in enumerate(self.lines):
            if f == round(l.at * FPS):
                say(d, f"{l.who}{i}", l.text, l.x, l.y, ink=l.ink, paper=l.paper, big=l.big, side=l.side, room=l.room or None, cols=self.size[0], rows=self.rows, face=l.face or getattr(self.m, "FACE", None))
            if f == round(l.to * FPS):
                hush(d, f"{l.who}{i}")

    def sound(self):
        """The track as a file, or None when the film has none."""
        make = getattr(self.m, "sound", None)
        if not make and not any(clip(self.voice, l, n, self.dir) for n, l in enumerate(self.lines, 1)):
            return None
        m = Mix(self.seconds)
        if make:
            make(m)
        m.lines(self.lines, self.voice, self.dir)              # those sound(m) has not placed itself
        return m.save(self.dir / "sound.wav")

    def picture(self, d, paint, got):
        """got: the frame's cells, from d.step()."""
        w, h = self.size[0] * self.cell, self.size[1] * self.cell * 2
        if d.deep and not self.smooth:             # a window shows more than the sixteen colours
            return Image.frombytes("RGB", (w, h), bytes(paint.deep(got[0], *d.deep, cell=self.cell)))
        yuv = paint.layers(d.layers(), cell=self.cell) if self.smooth else bytes(paint.yuv(*got, cell=self.cell))      # what film makes of it
        raw = subprocess.run(["ffmpeg", "-v", "error", "-f", "rawvideo", "-pix_fmt", "yuv420p", "-s", f"{w}x{h}", "-colorspace", "bt709", "-color_range", "tv", "-i", "-",
                              "-vf", "scale=in_color_matrix=bt709:in_range=tv:out_range=pc", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                             input=yuv, capture_output=True, check=True).stdout
        return Image.frombytes("RGB", (w, h), raw)


FILM = None


def play(d, f):                       # at the top of the module, so the processes of deskstep.film can find it
    FILM.play(d, f)


def played(d, first, last):
    for f in range(first, last):
        FILM.play(d, f)
        d.step(look=False)


def new(a):
    folder = Path(a.folder)
    if (folder / "film.py").exists():
        sys.exit(f"{folder}/film.py is there already")
    cols, rows = map(int, a.size.lower().split("x"))
    folder.mkdir(parents=True, exist_ok=True)
    face = random.choice(SPEAKING)
    (folder / "film.py").write_text(START.format(name=folder.name, face=face, gap=" " * (23 - len(face)), cols=cols, rows=rows, cell=max(8, 1440 // cols // 2 * 2)))
    print(f"{folder}/film.py")


def still(a):
    out, pics, at = FILM.dir / "stills", [], 0
    out.mkdir(exist_ok=True)
    paint = Painter()
    times = sorted(a.at or [0, FILM.seconds / 2, FILM.seconds - 1 / FPS])
    if times[0] < 0 or times[-1] > FILM.seconds:
        sys.exit(f"{times[0] if times[0] < 0 else times[-1]} s is not in the film, which is {FILM.seconds} s long")
    (out / "sheet.png").unlink(missing_ok=True)
    with SteppedDesk("still", **FILM.desk) as d:
        for t in times:
            f = min(round(t * FPS), round(FILM.seconds * FPS) - 1)      # the end is its last frame
            if f >= at:
                played(d, at, f)
                FILM.play(d, f)
                at = f + 1
                pic = FILM.picture(d, paint, d.step())
            pics.append(pic)
            pics[-1].save(out / f"{t:07.2f}.png")
            print(out / f"{t:07.2f}.png")
    if len(pics) > 1:
        across = min(len(pics), 4 if pics[0].height > pics[0].width else 3)
        w, h = 480, 480 * pics[0].height // pics[0].width
        sheet = Image.new("RGB", (across * (w + 8) - 8, -(-len(pics) // across) * (h + 8) - 8), (60, 60, 60))
        for i, p in enumerate(pics):
            sheet.paste(p.resize((w, h)), (i % across * (w + 8), i // across * (h + 8)))
        sheet.save(out / "sheet.png")
        print(out / "sheet.png")


def make(a):
    piece = a.first is not None or a.last is not None
    first, last = a.first or 0, min(a.last or FILM.seconds, FILM.seconds)
    if not 0 <= first < last:
        sys.exit("--from must be before --to, inside the film")
    if a.voices:
        voices(FILM.lines, FILM.voice, FILM.dir)
    track, out = FILM.sound(), FILM.dir / ("piece.mp4" if piece else "film.mp4")
    if piece and track:
        cut = FILM.dir / "piece.wav"
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-ss", str(first), "-t", str(last - first), "-i", str(track), str(cut)], check=True)
        track = cut
    film(play, last, str(out), cell=FILM.cell, sound=track and str(track), smooth=FILM.smooth, start=first, crf=a.crf,
         desk_sound=getattr(FILM.m, "DESK_SOUND", 1), used=None if piece else str(FILM.dir / "used.json"), **FILM.desk)
    print(out)


def check(a):
    path, wrong, grid, gliding = Path(a.what), 0, film_check.GRID, {}
    if path.is_dir():
        eye, said = Covered(a.covered), 0
        with SteppedDesk("check", **FILM.desk) as d:
            for f in range(round(FILM.seconds * FPS)):
                played(d, f, f + 1)
                if FILM.smooth and (under := between(d.layers())):
                    gliding[f] = under
                if f % 5 == 0:                    # five times a second
                    for i, words in eye.look(d, f / FPS):
                        said += 1
                        print(f"{f / FPS - a.covered:7.2f} s  covered in {i} for {a.covered:g} s or more: {' '.join(words)}")
        if not said:
            print(f"no words are covered for {a.covered:g} s")
        path, grid = FILM.dir / "film.mp4", FILM.size
        if not path.exists():
            print(f"no {path} yet, so flashing was not looked for")
            return 1
    s = json.loads(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=codec_type,width,height,avg_frame_rate:format=duration,size", "-of", "json", str(path)],
                                  check=True, capture_output=True, text=True).stdout)
    v = next(x for x in s["streams"] if x["codec_type"] == "video")
    print(f"{path}: {v['width']}x{v['height']}, {float(s['format']['duration']):.2f} s, {int(s['format']['size']) / 1e6:.1f} MB")
    if any(x["codec_type"] == "audio" for x in s["streams"]):
        r = subprocess.run(["ffmpeg", "-hide_banner", "-i", str(path), "-vn", "-af", "volumedetect", "-f", "null", "-"], capture_output=True, text=True).stderr
        most = float(r.split("max_volume:")[1].split()[0])
        print(f"sound: loudest {most} dB" + (", silent" if most < -60 else ", it may be cut off" if most > -0.1 else ""))
        wrong |= most < -60
    else:
        print("sound: none")
    return wrong | bool(film_check.your_checks(path)) | film_check.main([str(path)], grid, gliding)


def join(a):
    shapes = {film_check.shape(p) for p in a.films}
    if len(shapes) > 1:
        sys.exit("they differ in size or pace: " + ", ".join(f"{w}x{h} at {r:g}" for w, h, r in shapes))
    with tempfile.TemporaryDirectory() as tmp:
        parts = []
        for i, p in enumerate(a.films):            # each gets a track exactly as long as its picture, or the next one starts late
            s = json.loads(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=codec_type,duration", "-of", "json", p], check=True, capture_output=True, text=True).stdout)["streams"]
            long = next(x["duration"] for x in s if x["codec_type"] == "video")
            heard = any(x["codec_type"] == "audio" for x in s)
            parts.append(f"{tmp}/{i}.mkv")
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", p, *([] if heard else ["-f", "lavfi", "-i", "anullsrc=r=48000:cl=stereo"]), "-map", "0:v:0", "-map", "0:a:0" if heard else "1:a:0",
                            "-c:v", "copy", "-af", f"apad,atrim=0:{long}", "-c:a", "pcm_s16le", "-ar", "48000", "-ac", "2", "-t", long, parts[-1]], check=True)
        Path(f"{tmp}/list").write_text("".join(f"file '{p}'\n" for p in parts))
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", f"{tmp}/list", "-c:v", "copy", "-c:a", "aac", "-b:a", "256k", "-movflags", "+faststart", a.out], check=True)
    print(a.out)
    return int(film_check.your_checks(a.out) > 0)


def main():
    global FILM
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="do", required=True)
    p = sub.add_parser("new")
    p.add_argument("folder")
    p.add_argument("--size", default="80x50")
    p = sub.add_parser("still")
    p.add_argument("folder")
    p.add_argument("at", nargs="*", type=float)
    p = sub.add_parser("film")
    p.add_argument("folder")
    p.add_argument("--from", dest="first", type=float)
    p.add_argument("--to", dest="last", type=float)
    p.add_argument("--voices", action="store_true", help="Wib and Wob speak the lines that have no file yet")
    p.add_argument("--crf", type=int, default=17)
    p = sub.add_parser("check")
    p.add_argument("what")
    p.add_argument("--covered", type=float, default=1, metavar="SECONDS", help="how long words are covered before they are listed (default 1; 0 lists all)")
    p = sub.add_parser("join")
    p.add_argument("out")
    p.add_argument("films", nargs="+")
    a = ap.parse_args()
    folder = getattr(a, "folder", None) or (a.what if a.do == "check" and os.path.isdir(a.what) else None)
    if a.do != "new" and folder:
        FILM = Film(folder)
    return {"new": new, "still": still, "film": make, "check": check, "join": join}[a.do](a)


if __name__ == "__main__":
    sys.exit(main())
