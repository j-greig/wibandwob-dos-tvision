#!/usr/bin/env python3
"""Looks for flashing in a film that could harm people with photosensitive epilepsy.

    python3 tools/film_check.py film.mp4 [more.mp4]        # exit 1 when one of them flashes too much

The rule is WCAG 2.3.1's: no more than three flashes in any one second. A flash is a pair of opposite changes of a tenth or more
of full light where the darker side is under 0.8, or a pair to and from saturated red, over a quarter or more of any part of
the screen a third as wide and a third as high. Each picture is looked at 192 pixels wide. It is a help and no
certificate: a broadcaster asks for a test with approved equipment.
"""
import json
import os
import subprocess
import sys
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


def main(paths):
    wrong = 0
    for p in paths:
        bad = flashes(p)
        wrong += bool(bad)
        for first, kind, count, last in bad:
            print(f"{p}: {first:.2f} to {last:.2f} s: {count} flashes of {kind} in a second (3 is the most)")
        if not bad:
            print(f"{p}: no second has more than 3 flashes")
    return 1 if wrong else 0


if __name__ == "__main__":
    if len(sys.argv) < 2 or sys.argv[1].startswith("-"):
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1:]))
