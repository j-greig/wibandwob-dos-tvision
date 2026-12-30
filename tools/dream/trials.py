#!/usr/bin/env python3
"""Codex's three trials for a dream desk (docs/dream-desk/IDEAS.md, comments of 30 Dec). Each sets a real desk and the dream
going from one clean screen with the same actions; the dream is fed only its own screens after that.

    python3 tools/dream/trials.py NET_FOLDER [--n 30] [--json out.json]

  word    type a fresh four-letter word, cover it with a window, take the cover away (drag it off, or close it).
          typed: the word was right before the cover. back: the word's cells are right after. window: the editor's frame is right after.
  pair    two editors side by side. Click one, type four letters, Backspace. Passes when both editors' insides match the real
          desk after the letters and after the Backspace, for the left click and for the right click from the same start.
  carry   an editor with 24 fresh letters in it, dragged 30 columns. The share of its letters that arrive right.
"""
import argparse
import json
import random
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import desks  # noqa: E402
from desks import click, drag, key, nothing, open_, typed  # noqa: E402

LETTERS = "abcdefghijklmnopqrstuvwxyz"


def both(net, acts, seed):
    """The real and the dreamt screen after each action."""
    real, dream = desks.Real(seed=seed, name="trial"), desks.Dreamt(net)
    try:
        dream.begin(real.cells())
        return [(real.act(a), dream.act(a)) for a in acts]
    finally:
        real.close()


def same(a, b, y0, y1, x0, x1):
    """Are these cells (rows y0..y1, columns x0..x1, ends included) the same in two screens: all of them, and the share."""
    q = np.s_[y0:y1 + 1, x0:x1 + 1]
    eq = (a[0][q] == b[0][q]) & (a[1][q] == b[1][q]) & (a[2][q] == b[2][q])
    return bool(eq.all()), float(eq.mean())


def word(net, n, rnd):
    got = {"typed": 0, "back drag": 0, "back close": 0, "window drag": 0, "window close": 0, "n": n}
    examples = []
    for i in range(n):
        w = "".join(rnd.choice(LETTERS) for _ in range(4))
        ex, ey = rnd.randint(2, 20), rnd.randint(2, 6)
        start = [open_("text_editor", ex, ey, 30, 8), nothing()] + typed(w) + [nothing(), open_("gallery", ex - 2, ey - 1, 36, 11), nothing()]
        for way in ("drag", "close"):
            off = [drag(ex + 10, ey - 1, ex + 40, ey + 4)] if way == "drag" else [click(ex + 1, ey - 1)]
            seen = both(net, start + off + [nothing()], seed=1000 + i)
            before, after = seen[5], seen[-1]                        # after the last letter; after the cover has gone
            cells = (ey + 2, ey + 2, ex + 1, ex + 4)                  # where the word is
            if way == "drag":
                got["typed"] += same(*before, *cells)[0]
            got[f"back {way}"] += same(*after, *cells)[0]
            got[f"window {way}"] += same(*after, ey + 1, ey + 1, ex, ex + 29)[0] and same(*after, ey + 8, ey + 8, ex, ex + 29)[0]
            if i < 6 and way == "close":
                row = "".join(chr(c) for c in after[1][0][ey + 2, ex + 1:ex + 5])
                examples.append(f"{w} came back as {row!r}")
    got["examples"] = examples
    return got


def pair(net, n, rnd):
    passed, sides = 0, {"left": 0, "right": 0}
    for i in range(n):
        w = "".join(rnd.choice(LETTERS) for _ in range(4))
        start = [open_("text_editor", 2, 3, 34, 9), nothing(), open_("text_editor", 42, 3, 34, 9), nothing()]
        ok = True
        for side, x in (("left", 12), ("right", 55)):
            acts = start + [click(x, 7), nothing()] + typed(w) + [nothing(), key("backspace"), nothing()]
            seen = both(net, acts, seed=2000 + i)
            good = all(same(*seen[t], 5, 11, x0, x0 + 31)[0] for t in (10, 12) for x0 in (3, 43))
            sides[side] += good
            ok &= good
        passed += ok
    return {"passed": passed, "n": n, **sides}


def carry(net, n, rnd):
    share = []
    for i in range(n):
        w = "".join(rnd.choice(LETTERS) for _ in range(24))
        x, y = rnd.randint(2, 8), rnd.randint(2, 8)
        acts = [open_("text_editor", x, y, 32, 8), nothing()] + typed(w) + [nothing(), drag(x + 12, y, x + 42, y + 3), nothing()]
        seen = both(net, acts, seed=3000 + i)
        real, dream = seen[-1]
        where = np.isin(real[0], [ord(c) for c in LETTERS]) & (np.arange(real[0].shape[0])[:, None] == y + 5)
        share.append(float((dream[0][where] == real[0][where]).mean()) if where.any() else 0.)
    return {"letters right": round(float(np.mean(share)), 3), "all right": int(sum(s == 1 for s in share)), "n": n}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("net")
    ap.add_argument("--n", type=int, default=30)
    ap.add_argument("--json")
    ap.add_argument("--threads", type=int, default=0)
    a = ap.parse_args()
    if a.threads:
        import torch
        torch.set_num_threads(a.threads)
    res = {name: f(a.net, a.n, random.Random(5)) for name, f in (("word", word), ("pair", pair), ("carry", carry))}
    for k, v in res.items():
        print(k, json.dumps(v, ensure_ascii=False))
    if a.json:
        Path(a.json).write_text(json.dumps(res, indent=1, ensure_ascii=False))


if __name__ == "__main__":
    main()
