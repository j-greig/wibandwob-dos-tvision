#!/usr/bin/env python3
"""Looks for letters that are off the grid, and for flashing that could harm people with photosensitive epilepsy.

    python3 tools/film_check.py film.mp4 [more.mp4]        # exit 1 when one of them has either
    python3 tools/film_check.py --grid 80x71 film.mp4       # another grid than 80 x 50: 80x71 is 9:16

The grid is James's rule, 27 Dec 2026: every character sits in one cell of the one grid, 80 x 50. No letter between two cells, none of
another size, no caption or title laid over the picture. Each cell of the picture is held against every character we can draw.

The rule for flashing is WCAG 2.3.1's: no more than three flashes in any one second. A flash is a pair of opposite changes of a tenth or more
of full light where the darker side is under 0.8, or a pair to and from saturated red, over a quarter or more of any part of
the screen a third as wide and a third as high. Each picture is looked at 192 pixels wide. It is a help and no
certificate: a broadcaster asks for a test with approved equipment.
"""
import json
import os
import subprocess
import sys
import unicodedata
from collections import deque
from pathlib import Path

import numpy as np

WIDE = 192
LINEAR = np.where(np.arange(256) / 255 <= 0.04045, np.arange(256) / 255 / 12.92, ((np.arange(256) / 255 + 0.055) / 1.055) ** 2.4).astype(np.float32)


class Swings:
    """Every point's last high and low. turn() says how much of the fullest part of the screen has just swung up, and down."""

    def __init__(self, first, least, dark=None):
        self.low, self.high, self.way = first.copy(), first.copy(), np.zeros(first.shape, np.int8)
        self.least, self.dark = least, dark
        h, w = first.shape
        self.part = max(1, h // 3), max(1, w // 3)

    def _fullest(self, hit):
        if not hit.any():
            return 0.0
        s = np.pad(hit.astype(np.int32).cumsum(0).cumsum(1), ((1, 0), (1, 0)))
        h, w = self.part
        return (s[h:, w:] - s[:-h, w:] - s[h:, :-w] + s[:-h, :-w]).max() / (h * w)

    def turn(self, now):
        np.minimum(self.low, now, out=self.low)
        np.maximum(self.high, now, out=self.high)
        up = (now - self.low >= self.least) & (self.way <= 0)
        down = (self.high - now >= self.least) & (self.way >= 0)
        if self.dark is not None:
            up &= self.low < self.dark
            down &= now < self.dark
        self.way[up], self.way[down] = 1, -1
        self.low[up | (self.way < 0)] = now[up | (self.way < 0)]
        self.high[down | (self.way > 0)] = now[down | (self.way > 0)]
        return self._fullest(up), self._fullest(down)


def shape(path):
    s = json.loads(subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height,avg_frame_rate", "-of", "json", path],
                                  check=True, capture_output=True, text=True).stdout)["streams"][0]
    a, b = map(int, s["avg_frame_rate"].split("/"))
    return s["width"], s["height"], a / b


def flashes(path):
    """[(second, "light" or "red", flashes in the second that ends there)]: the worst moment of each stretch that breaks the rule."""
    w, h, fps = shape(path)
    size = WIDE, max(2, round(WIDE * h / w / 2) * 2)
    ff = subprocess.Popen(["ffmpeg", "-v", "error", "-i", path, "-vf", f"scale={size[0]}:{size[1]}:flags=area", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], stdout=subprocess.PIPE)
    eyes, turns, bad, n = {}, {"light": deque(), "red": deque()}, [], 0
    while len(raw := ff.stdout.read(size[0] * size[1] * 3)) == size[0] * size[1] * 3:
        r, g, b = np.moveaxis(LINEAR[np.frombuffer(raw, np.uint8).reshape(size[1], size[0], 3)], 2, 0)
        red = np.where(r >= 0.8 * (r + g + b), np.maximum(0, r - g - b) * 320, 0)
        for kind, now, least, dark in (("light", 0.2126 * r + 0.7152 * g + 0.0722 * b, 0.1, 0.8), ("red", red, 20, None)):
            if n == 0:
                eyes[kind] = Swings(now, least, dark)
                continue
            for way, much in zip((1, -1), eyes[kind].turn(now)):
                q = turns[kind]
                if much >= 0.25 and (not q or q[-1][1] != way):
                    q.append((n, way))
            while q and q[0][0] <= n - fps:
                q.popleft()
            if len(q) > 7 - 1:                     # a fourth flash has begun: the seventh change
                at, count = n / fps, (len(q) + 1) // 2
                if bad and bad[-1][1] == kind and at - bad[-1][3] < 1:
                    first, _, most, _ = bad[-1]
                    bad[-1] = (first, kind, max(most, count), at)
                else:
                    bad.append((at, kind, count, at))
        n += 1
    if ff.wait() or not n:
        raise RuntimeError(f"ffmpeg could not read {path}")
    return bad


GRID = 80, 50
LIKE, STRAY, LOUD = 0.9, 5, 60            # how like a character a cell must be; how many cells may fail; how much light counts as drawn (less is
                                          # what the film's compression leaves where something has just been)
LEFT = 10                                 # and how much light no character explains: at crf 23 compression leaves up to 9 round a faint blade of grass, a faint
                                          # letter between two cells leaves 13 and more


def _alphabet(cell):
    """Every character the tools can draw at this size, each as a row of numbers with no mean and length one."""
    from cells_paint import _Atlas
    here = Path(__file__).resolve().parents[1]
    chars = {chr(c) for a, b in ((33, 127), (161, 384), (0x2B0, 0x400), (0x2010, 0x2040), (0x2190, 0x2300), (0x2500, 0x2700)) for c in range(a, b)}
    for q in [*here.glob("app/land/cards/*.card"), *here.glob("app/land/*.txt"), *here.glob("app/land/worlds/*.land"), here / "app/land/picture.cpp", here / "app/land/paint.cpp"]:
        chars |= {c for c in q.read_text() if ord(c) > 126 and ord(c) < 0x1FFFF}
    for q in here.glob("app/**/*.cpp"):        # the faces, and all else the desk says
        chars |= {c for c in q.read_text(errors="ignore") if ord(c) > 126 and ord(c) < 0x1FFFF}
    atlas = _Atlas(cell)
    drawn = []
    for c in sorted(c for c in chars if unicodedata.category(c)[0] not in "CMZ"):
        try:
            drawn.append(atlas.draw(c))
            if unicodedata.east_asian_width(c) in "WF":      # it has two cells: each holds half of it
                both = atlas.draw(c, 2)
                drawn += [both[:, :cell], both[:, cell:]]
        except (IndexError, RuntimeError):     # a character that leaves no mark, or that no font here has
            pass
    m = np.stack(drawn).reshape(len(drawn), -1).astype(np.float32)
    m -= m.mean(1, keepdims=True)
    size = np.linalg.norm(m, axis=1, keepdims=True)
    m = m[size[:, 0] > 1] / size[size[:, 0] > 1]
    return m


def off_grid(path, cols=80, rows=50, every=0.25, gliding=None):
    """[(first second, last second, the most cells that hold no whole character, where they are)]: the stretches where something is off the
    grid. Where: (column, row) of each at the worst moment.
    gliding: {frame: [(left, top, right, foot)]}, the cells under windows that are on their way there (deskstep.between): those are not looked at."""
    w, h, fps = shape(path)
    if w % cols or h % rows or h // rows != 2 * (w // cols):
        return [(0.0, 0.0, cols * rows, [])]
    cell, step = w // cols, max(1, round(fps * every))
    known = _alphabet(cell)
    # setpts closes the gaps select leaves, or ffmpeg fills them with copies. (-fps_mode would do, but Ubuntu 22.04's ffmpeg 4.4 has no such option.)
    ff = subprocess.Popen(["ffmpeg", "-v", "error", "-i", str(path), "-vf", f"select=not(mod(n\\,{step})),setpts=N/FRAME_RATE/TB,format=gray", "-f", "rawvideo", "-"], stdout=subprocess.PIPE)
    bad, n = [], 0
    while len(raw := ff.stdout.read(w * h)) == w * h:
        a = np.frombuffer(raw, np.uint8).reshape(rows, 2 * cell, cols, cell).transpose(0, 2, 1, 3).reshape(rows * cols, -1)
        loud = np.flatnonzero(np.ptp(a, axis=1) > LOUD)
        a = a[loud].astype(np.float32)
        a -= a.mean(1, keepdims=True)
        size = np.linalg.norm(a, axis=1, keepdims=True)
        a = a / np.maximum(size, 1e-6)
        like = np.abs(a @ known.T).max(1) if len(a) else np.zeros(0)
        left = np.sqrt(np.maximum(0, 1 - like ** 2)) * size[:, 0] / np.sqrt(a.shape[1])
        where = [(int(i % cols), int(i // cols)) for i in loud[(like < LIKE) & (left > LEFT)]]
        under = (gliding or {}).get(n * step, ())
        where = [(x, y) for x, y in where if not any(l <= x < r and t <= y < b for l, t, r, b in under)]
        stray = len(where)
        t = n * step / fps
        if stray > STRAY:
            if bad and t - bad[-1][1] < 2 * step / fps + 1e-6:
                bad[-1] = bad[-1][0], t, *max((stray, where), bad[-1][2:])
            else:
                bad.append((t, t, stray, where))
        n += 1
    if ff.wait() or not n:
        raise RuntimeError(f"ffmpeg could not read {path}")
    return bad


def on_grid(path, cols=80, rows=50, name=None, gliding=None):
    """Says where the film leaves the grid. -> True when it never does"""
    bad = off_grid(path, cols, rows, gliding=gliding)
    for a, b, k, where in bad:
        print(f"{name or path}: {a:.2f} to {b:.2f} s: up to {k} cells hold something that is not a character in its cell. Every letter goes in the {cols} x {rows} grid. "
              f"At column, row: {'  '.join(f'{x},{y}' for x, y in where[:8])}{' ...' if k > 8 else ''}", file=sys.stderr)
    return not bad


def your_checks(path):
    """Runs your own programs on a finished film or sound: each program in WWDOS_FILM_CHECKS (~/.cache/wibwob/film-checks) gets the
    file's path, and anything but exit 0 is a fault. A tool that makes sound can leave a check there. -> how many found a fault"""
    folder, bad = Path(os.environ.get("WWDOS_FILM_CHECKS") or Path.home() / ".cache/wibwob/film-checks"), 0
    for c in sorted(folder.glob("*")) if folder.is_dir() else []:
        if c.is_file() and os.access(c, os.X_OK):
            try:
                code = subprocess.run([str(c), str(Path(path).resolve())], timeout=180).returncode
            except (OSError, subprocess.TimeoutExpired) as e:
                code = f"it did not finish: {e}"
            if code:
                bad += 1
                print(f"{path}: the check {c.name} found a fault ({code})", file=sys.stderr)
    return bad


def calm(path):
    """Says where the film flashes too fast. -> True when it never does"""
    bad = flashes(path)
    for first, kind, count, last in bad:
        print(f"{path}: {first:.2f} to {last:.2f} s: {count} flashes of {kind} in a second (3 is the most)")
    if not bad:
        print(f"{path}: no second has more than 3 flashes")
    return not bad


def main(paths, grid=GRID, gliding=None):
    """grid: columns and rows. gliding: see off_grid"""
    wrong = 0
    for p in paths:
        fine = on_grid(p, *grid, gliding=gliding)
        wrong += not fine
        if fine:
            print(f"{p}: every character is in the {grid[0]} x {grid[1]} grid" + (", but for windows on their way" if gliding else ""))
        wrong += not calm(p)
    return 1 if wrong else 0


if __name__ == "__main__":
    args, grid = sys.argv[1:], GRID
    if args[:1] == ["--grid"] and len(args) > 2:
        grid, args = tuple(map(int, args[1].split("x"))), args[2:]
    if not args or args[0].startswith("-"):
        sys.exit(__doc__)
    sys.exit(main(args, grid))
