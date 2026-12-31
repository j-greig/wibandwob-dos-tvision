#!/usr/bin/env python3
"""Record a real desk being used, as practice for the dream desk (docs/dream-desk/IDEAS.md).

    python3 tools/dream/record.py OUT.npz --episodes 1500 --steps 80 --first 0

One episode is one desk of 80 x 25 on a stopped clock with a seed. At each step one thing is done (a key, a click, a
drag, a window opened, or nothing) and the desk moves on 40 ms. The typing caret is part of the screen. Kept: every screen as cells, and what was done.
The same seed gives the same episode.
"""
import argparse
import random
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

COLS, ROWS = 80, 25
KINDS = ["text_editor", "life", "notebook", "when", "gallery", "gradient"]
LETTERS = list("abcdefghijklmnopqrstuvwxyz") + ["space", "enter", "backspace"]
SPECIAL = ["f6", "alt+f3", "up", "down", "left", "right", "tab", "esc"]
KEYS = ["none"] + LETTERS + SPECIAL                       # the number of a key is its place here
TICK, KEY, CLICK, DRAG, OPEN = range(5)                  # what was done
BY = {"wait": 1, "actor": "wib", "source": "resident"}


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def choose(r, wins, typing):
    """One thing to do: (what, key, kind, x1, y1, x2, y2). Leans towards what a person does: title bars, close boxes, runs of typing."""
    q = r.random()
    editing = any(w["focused"] and w["type"] == "text_editor" for w in wins)
    if editing and q < (.75 if typing else .35) or typing and q < .6:
        return (KEY, 1 + r.randrange(len(LETTERS)), 0, 0, 0, 0, 0)
    if q < .15 or (not wins and q < .5):
        return (TICK, 0, 0, 0, 0, 0, 0)
    if q < .30 and len(wins) < 4 or not wins:
        w, h = r.randint(12, 44), r.randint(6, 16)
        x, y = r.randint(0, COLS - 10), r.randint(1, ROWS - 6)
        return (OPEN, 0, 1 + r.randrange(len(KINDS)), x, y, clamp(x + w - 1, 0, COLS - 1), clamp(y + h - 1, 0, ROWS - 2))
    if q < .50:
        return (KEY, 1 + r.randrange(len(LETTERS)), 0, 0, 0, 0, 0)
    if q < .56:
        return (KEY, 1 + len(LETTERS) + r.randrange(len(SPECIAL)), 0, 0, 0, 0, 0)
    w = r.choice(wins)
    x, y, ww, hh = w["x"], w["y"], w["w"], w["h"]
    if q < .78:                                          # a drag
        p = r.random()
        if p < .7:                                       # by the title bar: a move
            x1, y1 = x + r.randint(6, max(6, ww - 7)), y
        elif p < .88:                                    # by the corner: a new size
            x1, y1 = x + ww - 1, y + hh - 1
        else:
            x1, y1 = r.randint(0, COLS - 1), r.randint(1, ROWS - 2)
        far = r.random() < .3
        x2 = clamp(x1 + r.randint(-40, 40) if far else x1 + r.randint(-8, 8), 0, COLS - 1)
        y2 = clamp(y1 + r.randint(-12, 12) if far else y1 + r.randint(-4, 4), 1, ROWS - 2)
        return (DRAG, 0, 0, clamp(x1, 0, COLS - 1), clamp(y1, 1, ROWS - 2), x2, y2)
    p = r.random()                                       # a click
    if p < .45:
        x1, y1 = x + r.randint(0, ww - 1), y + r.randint(0, hh - 1)
    elif p < .65:
        x1, y1 = x + 3, y                                # the close box of the window in front
    elif p < .75:
        x1, y1 = x + ww - 4, y                           # its zoom box
    else:
        x1, y1 = r.randint(0, COLS - 1), r.randint(1, ROWS - 2)
    return (CLICK, 0, 0, clamp(x1, 0, COLS - 1), clamp(y1, 1, ROWS - 2), 0, 0)


def do(d, a):
    what, key, kind, x1, y1, x2, y2 = a
    if what == KEY:
        d.desk.ipc("resident_key", keys=KEYS[key], **BY)
    elif what == CLICK:
        d.desk.ipc("resident_mouse", action="click", x=x1, y=y1, **BY)
    elif what == DRAG:
        d.desk.ipc("resident_mouse", action="drag", x=x1, y=y1, x2=x2, y2=y2, **BY)
    elif what == OPEN:
        d.desk.ipc("create_window", type=KINDS[kind - 1], x=x1, y=y1, w=x2 - x1 + 1, h=y2 - y1 + 1)


def episode(job):
    """One episode. A click on "Alt-X Exit" in the status line ends the desk, as it should: that episode is left out and another seed is taken."""
    seed, steps = job
    for again in range(20):
        try:
            return _episode(seed + again * 10_000_019, steps)
        except (ConnectionError, RuntimeError, OSError):
            continue
    raise RuntimeError(f"no desk lived through seed {seed}")


def _episode(seed, steps):
    from deskstep import SteppedDesk
    r = random.Random(seed)
    frames, acts = [], []
    with SteppedDesk(f"dream{seed}", cols=COLS, rows=ROWS, seed=seed, caret=True) as d:
        frames.append(d.step())
        typing = False
        for _ in range(steps):
            wins = d.do("get_state")["windows"]
            a = choose(r, wins, typing)
            typing = a[0] == KEY and a[1] <= len(LETTERS)
            do(d, a)
            frames.append(d.step())
            acts.append(a)
    ch = np.stack([f[0] for f in frames]).astype("u4")
    ink = np.stack([f[1] for f in frames]).astype("u1")
    paper = np.stack([f[2] for f in frames]).astype("u1")
    return ch, ink, paper, np.array(acts, "i2")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--episodes", type=int, default=1500)
    ap.add_argument("--steps", type=int, default=80)
    ap.add_argument("--first", type=int, default=0)
    ap.add_argument("--jobs", type=int, default=4)
    a = ap.parse_args()
    with ProcessPoolExecutor(a.jobs) as pool:
        got = list(pool.map(episode, [(a.first + i, a.steps) for i in range(a.episodes)], chunksize=8))
    np.savez_compressed(a.out, ch=np.stack([g[0] for g in got]), ink=np.stack([g[1] for g in got]),
                        paper=np.stack([g[2] for g in got]), act=np.stack([g[3] for g in got]), first=a.first)
    print(a.out, np.stack([g[0] for g in got]).shape)


if __name__ == "__main__":
    main()
