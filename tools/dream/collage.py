#!/usr/bin/env python3
"""A made-up desk whose windows are pieces of other screens: colourful practice for the dream, as fast as numpy can go.

    python3 tools/dream/collage.py SCREENS.npz OUT.npz --episodes 400 --steps 40
    python3 tools/dream/collage.py --gather TUIFORGE_FOLDER SCREENS.npz        # every 25 x 80 screen in its renders, as cells

The background is one screen. "Open" cuts a rectangle out of another and lays it down with a shadow, "drag" by any part of a window
carries it, "click" raises it or, one time in four, shuts it. A key repeats a letter over a few cells of the front window. Same actions
and file as record.py, so the same nets learn from both.
"""
import argparse
import sys
from pathlib import Path

import numpy as np

ROWS, COLS = 25, 80
TICK, KEY, CLICK, DRAG, OPEN = range(5)


def gather(folder, out):
    screens, names, seen = [], [], set()
    for f in sorted(Path(folder, "renders").rglob("*.fg")):
        t, b = f.with_suffix(".txt"), f.with_suffix(".bg")
        if not t.exists() or not b.exists():
            continue
        try:
            grid = [[line for line in p.read_text(errors="replace").split("\n")] for p in (t, f, b)]
            rows = min(len([x for x in g if x]) for g in grid)
            if rows < ROWS or max(map(len, grid[0])) != COLS:
                continue
            ch = np.array([[ord(c) for c in line[:COLS].ljust(COLS)] for line in grid[0][:rows]], "u4")
            ink, paper = (np.array([[int(c, 16) if c in "0123456789abcdefABCDEF" else 0 for c in line[:COLS].ljust(COLS, "0")] for line in g[:rows]], "u1") for g in grid[1:])
        except (ValueError, UnicodeError):
            continue
        ch[(ch > 0x2FFF) | (ch < 32)] = 32                 # wide characters: one cell here is one character
        for y in range(0, rows - ROWS + 1, ROWS):
            s = ch[y:y + ROWS], ink[y:y + ROWS], paper[y:y + ROWS]
            key = b"".join(v.tobytes() for v in s)
            if len(np.unique(s[2])) >= 3 and key not in seen:         # colourful ones only, each once
                seen.add(key)
                screens.append(s), names.append(f"{f.parent.relative_to(folder)}:{y}")
    np.savez_compressed(out, ch=np.stack([s[0] for s in screens]), ink=np.stack([s[1] for s in screens]), paper=np.stack([s[2] for s in screens]), names=np.array(names))
    print(len(screens), "screens")


class Collage:
    def __init__(self, screens, rnd):
        self.all, self.r, self.wins = screens, rnd, []
        self.ground = self.pick()

    def pick(self):
        i = self.r.integers(len(self.all[0]))
        return [v[i].copy() for v in self.all]

    def draw(self):
        out = [v.copy() for v in self.ground]
        for x, y, piece in self.wins:
            h, w = piece[0].shape
            for dx, dy, shade in ((2, 1, True), (0, 0, False)):
                y0, y1, x0, x1 = max(1, y + dy), min(ROWS - 1, y + dy + h), max(0, x + dx), min(COLS, x + dx + w)
                if y0 >= y1 or x0 >= x1:
                    continue
                if shade:
                    out[1][y0:y1, x0:x1], out[2][y0:y1, x0:x1] = 8, 0
                else:
                    for o, p in zip(out, piece):
                        o[y0:y1, x0:x1] = p[y0 - y:y1 - y, x0 - x:x1 - x]
        return out

    def hit(self, x, y):
        for i in range(len(self.wins) - 1, -1, -1):
            wx, wy, p = self.wins[i]
            if wx <= x < wx + p[0].shape[1] and wy <= y < wy + p[0].shape[0]:
                return i
        return None

    def act(self):
        """One thing done; what it was, as record.py writes it (rows from under the menu bar)."""
        r, q = self.r, self.r.random()
        if q < .4 and len(self.wins) < 6 or not self.wins:
            w, h = int(r.integers(12, 52)), int(r.integers(5, 17))
            x, y = int(r.integers(0, COLS - 10)), int(r.integers(1, ROWS - 5))
            w, h = min(w, COLS - x), min(h, ROWS - 1 - y)
            sx, sy, s = int(r.integers(0, COLS - w + 1)), int(r.integers(0, ROWS - h + 1)), self.pick()
            self.wins.append([x, y, [v[sy:sy + h, sx:sx + w] for v in s]])
            return (OPEN, 0, 1 + int(r.integers(6)), x, y - 1, x + w - 1, y + h - 2)
        i = int(r.integers(len(self.wins)))
        wx, wy, p = self.wins[i]
        h, w = p[0].shape
        x, y = min(COLS - 1, max(0, wx + int(r.integers(w)))), min(ROWS - 2, max(1, wy + int(r.integers(h))))
        i = self.hit(x, y)
        if q < .8 and i is not None:
            x2, y2 = int(np.clip(x + r.integers(-35, 36), 0, COLS - 1)), int(np.clip(y + r.integers(-9, 10), 1, ROWS - 2))
            win = self.wins.pop(i)
            win[0], win[1] = win[0] + x2 - x, win[1] + y2 - y
            self.wins.append(win)
            return (DRAG, 0, 0, x, y - 1, x2, y2 - 1)
        if q < .9 and i is not None:
            win = self.wins.pop(i)
            if r.random() > .25:
                self.wins.append(win)
            return (CLICK, 0, 0, x, y - 1, 0, 0)
        k = 1 + int(r.integers(26))
        p = self.wins[-1][2]
        p[0] = p[0].copy()
        yy, xx = int(r.integers(p[0].shape[0])), int(r.integers(p[0].shape[1]))
        p[0][yy, xx:xx + int(r.integers(1, 9))] = 96 + k
        return (KEY, k, 0, 0, 0, 0, 0)


def main():
    if sys.argv[1] == "--gather":
        return gather(sys.argv[2], sys.argv[3])
    ap = argparse.ArgumentParser()
    ap.add_argument("screens")
    ap.add_argument("out")
    ap.add_argument("--episodes", type=int, default=400)
    ap.add_argument("--steps", type=int, default=40)
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    z = np.load(a.screens)
    screens, rnd = (z["ch"], z["ink"], z["paper"]), np.random.default_rng(a.seed)
    keep, acts = ([], [], []), []
    for _ in range(a.episodes):
        c = Collage(screens, rnd)
        frames, done = [c.draw()], []
        for _ in range(a.steps):
            done.append(c.act())
            frames.append(c.draw())
        for k, i in zip(keep, range(3)):
            k.append(np.stack([f[i] for f in frames]))
        acts.append(done)
    np.savez_compressed(a.out, ch=np.stack(keep[0]), ink=np.stack(keep[1]), paper=np.stack(keep[2]), act=np.array(acts, "i2"))
    print(a.out, np.stack(keep[0]).shape)


if __name__ == "__main__":
    main()
