#!/usr/bin/env python3
"""The dream as a film, or as stills: the screen alone, 16 x 32 pixels a cell, no labels. --beside sets the real desk next to it.

    python3 tools/dream/show.py NET_FOLDER word OUT.mp4       # or OUT_FOLDER for stills. Codex's trick: type a word, cover it, uncover it, edit it
    python3 tools/dream/show.py NET_FOLDER idle OUT.mp4 --heat 0.6 --seconds 20     # nobody touches it
    python3 tools/dream/show.py NET_FOLDER seed:7 OUT.mp4     # a random session, as in the recordings

Both get the same actions. The dream is given the real screen once, at the start (after `--start` actions), never again.
"""
import argparse
import random
import subprocess
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import desks  # noqa: E402
import record  # noqa: E402
from desks import click, drag, key, nothing, open_, typed  # noqa: E402

GAP = 2


def said(a):
    what = a[0]
    if what == record.KEY:
        return f"key {record.KEYS[a[1]]}"
    if what == record.CLICK:
        return f"click at {a[3]},{a[4]}"
    if what == record.DRAG:
        return f"drag from {a[3]},{a[4]} to {a[5]},{a[6]}"
    if what == record.OPEN:
        return f"open {record.KINDS[a[2] - 1]}"
    return ""


def board(real, dream, line):
    """One picture of cells: the two screens, a name over each and a line under."""
    rows, cols = real[0].shape
    ch = np.full((rows + 3, cols * 2 + GAP), 32, "u4")
    ink, paper = np.full(ch.shape, 7, "u1"), np.zeros(ch.shape, "u1")

    def write(y, x, text, colour=7):
        for i, c in enumerate(text[: ch.shape[1] - x]):
            ch[y, x + i], ink[y, x + i] = ord(c), colour

    write(0, 0, "THE REAL DESK", 15)
    write(0, cols + GAP, "THE DREAM: a net's guess, no desk under it", 14)
    for x0, cells in ((0, real), (cols + GAP, dream)):
        ch[1:rows + 1, x0:x0 + cols], ink[1:rows + 1, x0:x0 + cols], paper[1:rows + 1, x0:x0 + cols] = cells
    write(rows + 2, 0, line)
    return ch, ink, paper


def word_trick(word="mint", pull=30):
    """Type a word in an editor, cover it with a window, pull the window away, then edit what came back."""
    acts = [open_("text_editor", 4, 3, 34, 9)] + [nothing()] * 4 + typed(word) + [nothing()] * 6
    acts += [open_("gallery", 2, 2, 40, 12)] + [nothing()] * 10
    acts += [drag(20, 2, 20 + pull, 9)] + [nothing()] * 10
    acts += [click(12, 6)] + [nothing()] * 4 + [key("backspace")] + [nothing()] * 4 + typed("s") + [nothing()] * 12
    return acts


def idle(n):
    return [open_("text_editor", 3, 2, 36, 10)] + typed("nobody is here") + [open_("life", 30, 8, 40, 14), open_("notebook", 50, 2, 26, 12)] + [nothing()] * n


def session(seed, n=80):
    return ("seed", seed, n)


def run(net, acts, heat=0., start=0, seed=1):
    """[(real cells, dream cells, line)] for each action after the dream begins."""
    real, dream = desks.Real(seed=seed, name="show"), desks.Dreamt(net, heat=heat, seed=seed)
    got = []
    try:
        if isinstance(acts, tuple):                       # a random session: the real desk's windows decide what is done
            r, n, acts, typing = random.Random(acts[1]), acts[2], [], False
            dream.begin(real.cells())
            for _ in range(n):
                a = record.choose(r, real.windows(), typing)
                typing = a[0] == record.KEY and a[1] <= len(record.LETTERS)
                rc, dc = real.act(a), dream.act(a)
                got.append((rc, dc, f"{said(a):<34} cells that differ: {desks.differ(rc, dc)}"))
            return got
        for a in acts[:start]:
            real.act(a)
        dream.begin(real.cells())
        for a in acts[start:]:
            rc, dc = real.act(a), dream.act(a)
            got.append((rc, dc, f"{said(a):<34} cells that differ: {desks.differ(rc, dc)}"))
    finally:
        real.close()
    return got


def stills(got, folder):
    """Every dream screen that is not the same as the one before it, each its own picture."""
    from still import save
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    last, n = None, 0
    for _, dream, _ in got:
        if last is None or desks.differ(last, dream):
            n += 1
            save(dream, folder / f"dream-{n:03}.png")
        last = dream
    return n


def film(got, out, cell=16, fps=12, hold=3, beside=False):
    from still import EGA, flat
    board = globals()["board"] if beside else lambda real, dream, line: dream
    ega = np.array(EGA, "u1")
    paint = lambda cells: ega[flat(cells, cell)]                                 # the terminal films' letters, as the stills have
    first = paint(board(*got[0]))
    h, w = first.shape[:2]
    w2, h2 = w - w % 2, h - h % 2
    ff = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{w2}x{h2}", "-r", str(fps), "-i", "-",
                           "-pix_fmt", "yuv420p", "-crf", "20", str(out)], stdin=subprocess.PIPE)
    for g in got:
        pic = paint(board(*g))[:h2, :w2]
        for _ in range(hold):
            ff.stdin.write(pic.tobytes())
    ff.stdin.close()
    ff.wait()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("net")
    ap.add_argument("what")
    ap.add_argument("out")
    ap.add_argument("--heat", type=float, default=0.)
    ap.add_argument("--seconds", type=float, default=15)
    ap.add_argument("--word", default="mint")
    ap.add_argument("--start", type=int, default=0)
    ap.add_argument("--cell", type=int, default=16)
    ap.add_argument("--beside", action="store_true", help="the real desk on the left, with labels: for checking, not for showing")
    a = ap.parse_args()
    acts = word_trick(a.word) if a.what == "word" else idle(int(a.seconds * 4)) if a.what == "idle" else session(int(a.what.split(":")[1]))
    got = run(a.net, acts, a.heat, a.start)
    if a.out.endswith(".mp4"):
        film(got, a.out, a.cell, beside=a.beside)
    else:
        print(stills(got, a.out), "stills")
    print(a.out, len(got), "steps; cells that differ at the end:", desks.differ(got[-1][0], got[-1][1]))


if __name__ == "__main__":
    main()
