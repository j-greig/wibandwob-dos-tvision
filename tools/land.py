#!/usr/bin/env python3
"""3D worlds of blocks from one text file, with no desk. First page: docs/land.md

  tools/land.py words                              the language of a world file
  tools/land.py new NAME.land                      a small world to change
  tools/land.py still NAME.land OUT.png 0 12 30    pictures at these seconds (none: a sheet of the whole film)
  tools/land.py check NAME.land                    what is written wrong, and what a viewer would miss
  tools/land.py film NAME.land OUT.mp4 [--sound song.wav] [--fps 24] [--from 0] [--to 20]
  tools/land.py lines NAME.land                    who says what and when, for the sound

From Python:  import land; world = land.World(open("a.land").read()); f = world.frame(12.5)
f.ch, f.ink, f.paper are 50 x 80 arrays (characters, 0xRRGGBB colours) to draw your own things over; land.picture(f) is
an RGB array; f.seen says where each face is.
"""
import argparse, concurrent.futures, ctypes, hashlib, json, os, pathlib, re, shutil, subprocess, sys, tempfile, threading
from dataclasses import dataclass

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
PARTS = HERE.parent / "app" / "land"
START = PARTS / "worlds" / "small.land"


def library():
    """The parts compiled for this machine; again only when one of them changed."""
    files = sorted([*PARTS.glob("*.cpp"), *PARTS.glob("*.h")])
    key = hashlib.sha1(b"".join(f.read_bytes() for f in files)).hexdigest()[:12]
    keep = pathlib.Path(os.environ.get("XDG_CACHE_HOME", pathlib.Path.home() / ".cache")) / "wwdos-land"
    out = keep / f"land-{key}.so"
    if not out.exists():
        keep.mkdir(parents=True, exist_ok=True)
        cxx = os.environ.get("CXX") or shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
        if not cxx:
            sys.exit("land: a C++ compiler is needed (apt-get install g++, or xcode-select --install)")
        with tempfile.TemporaryDirectory(dir=keep) as tmp:
            jobs = [subprocess.Popen([cxx, "-std=c++17", "-O3", "-fPIC", "-c", str(f), "-o", f"{tmp}/{f.stem}.o"]) for f in files if f.suffix == ".cpp"]
            if any([j.wait() for j in jobs]):
                sys.exit("land: app/land does not compile")
            subprocess.run([cxx, "-shared", "-o", f"{tmp}/land.so", *map(str, pathlib.Path(tmp).glob("*.o"))], check=True)
            os.replace(f"{tmp}/land.so", out)
    lib = ctypes.CDLL(str(out))
    lib.land_open.restype = ctypes.c_void_p
    lib.land_open.argtypes = [ctypes.c_char_p]
    lib.land_close.argtypes = [ctypes.c_void_p]
    lib.land_length.restype = ctypes.c_double
    lib.land_length.argtypes = [ctypes.c_void_p]
    for name, more in (("line", [ctypes.c_char_p]), ("moans", []), ("check", [ctypes.c_int] * 2), ("lines", []),
                       ("frame", [ctypes.c_double, ctypes.c_int, ctypes.c_int, ctypes.c_void_p])):
        f = getattr(lib, "land_" + name)
        f.restype, f.argtypes = ctypes.c_char_p, [ctypes.c_void_p, *more]
    lib.land_eye.restype, lib.land_eye.argtypes = None, [ctypes.c_void_p, ctypes.c_double, ctypes.c_int, ctypes.c_int, ctypes.c_void_p]
    lib.land_language.restype = ctypes.c_char_p
    return lib


_lib = None


def lib():
    global _lib
    _lib = _lib or library()
    return _lib


@dataclass
class Frame:
    ch: np.ndarray
    ink: np.ndarray
    paper: np.ndarray
    seen: list


class World:
    """One world. Use one per thread: it remembers where it was."""

    def __init__(self, text):
        if isinstance(text, pathlib.Path):
            text = text.read_text()
        self.text = text
        self.door = lib().land_open(text.encode())

    def __del__(self):
        if getattr(self, "door", None):
            lib().land_close(self.door)

    @property
    def length(self):
        return lib().land_length(self.door)

    @property
    def moans(self):
        """Lines that could not be read: [line, what is wrong]."""
        return json.loads(lib().land_moans(self.door))

    def line(self, text):
        """One more line; "" or what is wrong with it."""
        return lib().land_line(self.door, text.encode()).decode()

    def check(self, w=80, h=50):
        return json.loads(lib().land_check(self.door, w, h))

    def lines(self):
        """[(start, seconds, who, "say" or "sing", words)]"""
        out = []
        for l in lib().land_lines(self.door).decode().splitlines():
            a, b, who, how, words = l.split(" ", 4)
            out.append((float(a), float(b), who, how, words))
        return out

    def rays(self, t, w=80, h=50):
        """Where the camera is, and which way each cell looks (h x w x 3): what a light of your own needs. at + ways * n is n blocks off."""
        n = np.empty(14)
        lib().land_eye(self.door, t, w, h, n.ctypes.data)
        at, ahead, right, up = n[:12].reshape(4, 3)
        x, y = (np.arange(w) + .5 - w / 2) / n[12], (np.arange(h) + .5 - h / 2) / n[13]
        d = ahead + right * x[None, :, None] - up * y[:, None, None]
        return at, d / np.linalg.norm(d, axis=2, keepdims=True)

    def frame(self, t, w=80, h=50):
        a = np.empty((h, w, 3), np.uint32)
        seen = lib().land_frame(self.door, t, w, h, a.ctypes.data)
        return Frame(a[..., 0].copy(), a[..., 1].copy(), a[..., 2].copy(), json.loads(seen.decode()))


_glyphs, _lock = {}, threading.Lock()


COLS = 80


def put(f, x, y, words, ink=None, paper=None):
    """Words into the grid from cell x, y: one character a cell. What falls outside is left out. No paper: the colour that is there."""
    if x != int(x) or y != int(y):
        raise ValueError(f"{words!r} at {x}, {y}: a character sits in a cell, so x and y are whole numbers")
    h, w = f.ch.shape
    for i, c in enumerate(words):
        at = int(y), int(x) + i
        if 0 <= at[0] < h and 0 <= at[1] < w:
            f.ch[at] = ord(c)
            if ink is not None:
                f.ink[at] = ink
            if paper is not None:
                f.paper[at] = paper


def put_big(f, x, y, words, ink, paper=None):
    """The same in letters three cells wide and five high, each made of block characters. A space is left as it is, unless there is a paper."""
    from film_bubble import letters
    for r, row in enumerate(letters(words)):
        for i, c in enumerate(row):
            if c != " " or paper is not None:
                put(f, x + i, y + r, c, ink, paper)


def picture(f, cell=16):
    """The frame as RGB pixels, each character cell wide and twice as tall. It draws the whole grid and nothing else: there is no way to
    draw a letter by itself, or larger, and lay it over a picture. Words go in the grid first (put, put_big)."""
    if f.ch.shape[1] < COLS:
        raise ValueError(f"{f.ch.shape[1]} columns: a picture is one grid of {COLS} x 50 characters (James, 27 Dec 2026). Go nearer with the camera, "
                         "and write words into the grid with land.put or land.put_big")
    with _lock:
        if cell not in _glyphs:
            sys.path.insert(0, str(HERE))
            from cells_paint import _Atlas
            _glyphs[cell] = _Atlas(cell)
        atlas = _glyphs[cell]
        index = atlas.index(f.ch)
        masks = atlas.masks
    h, w = f.ch.shape
    cover = masks[index].transpose(0, 2, 1, 3).reshape(h * cell * 2, w * cell).astype(np.uint16)
    cover += cover >> 7                                 # 0 to 256
    out = np.empty((h * cell * 2, w * cell, 3), np.uint8)
    for k, shift in enumerate((16, 8, 0)):
        ink, paper = ((c >> shift & 255).repeat(cell * 2, 0).repeat(cell, 1) for c in (f.ink, f.paper))
        out[..., k] = (ink * cover + paper * (256 - cover)) >> 8
    return out


def frames(text, times, w=80, h=50, cell=16, draw=None):
    """RGB pictures in order, drawn on every core. text: a world, or [(until this second, world), ...] for a film of several.
    draw(f, t): changes the characters of a frame before it is drawn."""
    mine = threading.local()
    scenes = text if isinstance(text, list) else [(float("inf"), text)]

    def one(t):
        if not hasattr(mine, "worlds"):
            mine.worlds = {}
        k = next((i for i, s in enumerate(scenes) if t < s[0] - 1e-6), len(scenes) - 1)
        if k not in mine.worlds:
            mine.worlds[k] = World(scenes[k][1])
        f = mine.worlds[k].frame(t, w, h)
        if draw:
            draw(f, t)
        return picture(f, cell)

    n = os.cpu_count() or 2
    with concurrent.futures.ThreadPoolExecutor(n) as pool:
        waiting = []
        for t in times:
            waiting.append(pool.submit(one, float(t)))
            if len(waiting) > 3 * n:
                yield waiting.pop(0).result()
        for f in waiting:
            yield f.result()


def film(text, out, sound=None, fps=24, start=0., end=None, w=80, h=50, cell=16, draw=None):
    """Makes the film and looks at it. One with a letter off the grid is not given its name: it stays beside it as NAME.refused.mp4."""
    from film_check import on_grid, your_checks
    end = end or World(text[-1][1] if isinstance(text, list) else text).length
    out = pathlib.Path(out)
    made, refused = out.with_suffix(".part" + out.suffix), out.with_suffix(".refused" + out.suffix)
    times = np.arange(round(start * fps), round(end * fps)) / fps
    cmd = ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{w * cell}x{h * cell * 2}", "-r", str(fps), "-i", "-"]
    if sound:
        cmd += ["-ss", str(start), "-i", str(sound), "-c:a", "aac", "-b:a", "256k", "-shortest"]
    cmd += ["-vf", "scale=out_color_matrix=bt709:out_range=tv", "-c:v", "libx264", "-preset", "medium", "-crf", "16", "-pix_fmt", "yuv420p",
            "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-movflags", "+faststart", str(made)]
    p = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    for a in frames(text, times, w, h, cell, draw):
        p.stdin.write(a.tobytes())
    p.stdin.close()
    if p.wait():
        sys.exit("land: ffmpeg could not make the film")
    if not on_grid(made, w, h, out):
        made.replace(refused)
        sys.exit(f"land: refused, {out} is not made. To see it: {refused}")
    made.replace(out)
    if sound:
        if your_checks(out):
            sys.exit(f"land: {out} is made, and it is not right yet: see above")


def told(moans, name):
    for line, what in moans:
        print(f"{name}:{line}: {what}" if line else f"{name}: {what}")


def note(moans):
    """Words of the language that somebody got wrong are counted with the desk's own moans (tools/moans.py)."""
    sys.path.insert(0, str(HERE))
    from moans import say
    for line, what in moans:
        if line:
            say(what, "land")


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("do", choices=["words", "new", "still", "check", "film", "lines"])
    a.add_argument("world", nargs="?")
    a.add_argument("out", nargs="?")
    a.add_argument("seconds", nargs="*", type=float)
    a.add_argument("--sound")
    a.add_argument("--fps", type=int, default=24)
    a.add_argument("--from", dest="start", type=float, default=0)
    a.add_argument("--to", dest="end", type=float)
    a.add_argument("--size", default="80x50", help="cells, 80x50 is a 4:5 picture, 80x71 is 9:16")
    a.add_argument("--cell", type=int, default=16, help="pixels across one character")
    a.add_argument("--mode", help="another display for the same world: ega ega64 vga cga green amber")
    o = a.parse_args()
    if o.do == "words":
        return print(lib().land_language().decode())
    if not o.world:
        a.error("which world file?")
    path = pathlib.Path(o.world)
    if o.do == "new":
        if path.exists():
            sys.exit(f"{path} is there already")
        path.write_text(START.read_text())
        return print(f"{path}: change it, then tools/land.py still {path} out.png")
    text = path.read_text()
    if o.mode:                                          # in place of what the file says, and every line keeps its number
        text = re.sub(r"(?m)^\s*mode\b.*$", "", text) + f"\nmode {o.mode}"
    w, h = map(int, o.size.split("x"))
    world = World(text)
    if o.do == "check":
        moans = world.check(w, h)
        told(moans, path.name)
        note(world.moans)
        print(f"{len(moans)} to look at, {world.length:.1f} s")
        return sys.exit(1 if moans else 0)
    if o.do == "lines":
        for l in world.lines():
            print("%.2f\t%.2f\t%s\t%s\t%s" % l)
        return None
    if not o.out:
        a.error("where should it go?")
    told(world.moans, path.name)
    note(world.moans)
    if o.do == "film":
        return film(text, o.out, o.sound, o.fps, o.start, o.end, w, h, o.cell)
    from PIL import Image
    times = o.seconds or list(np.linspace(0.2, world.length - .2, 12))
    cell = o.cell if len(times) == 1 else max(4, o.cell // 2)
    all_ = list(frames(text, times, w, h, cell))
    across = 1 if len(all_) == 1 else min(4, len(all_))
    ph, pw = all_[0].shape[:2]
    gap = 0 if len(all_) == 1 else 8
    sheet = np.zeros((-(-len(all_) // across) * (ph + gap) - gap, across * (pw + gap) - gap, 3), np.uint8)
    for i, p in enumerate(all_):
        y, x = i // across * (ph + gap), i % across * (pw + gap)
        sheet[y:y + ph, x:x + pw] = p
    Image.fromarray(sheet).save(o.out)


if __name__ == "__main__":
    main()
