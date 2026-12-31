#!/usr/bin/env python3
"""Screens to learn from, read back out of finished films: 80 x 50 cells, each a character, an ink and a paper.

    uv run --with numpy --with pillow tools/dream/films.py LIST OUT.npz [--root FOLDER] [--part 0/4]

LIST names one film a line. The films are drawn in Unifont, 8 x 16 dots a cell (or twice that), so a cell can be matched dot by dot. Only
key frames are read, which are the sharpest and fall on cuts. A frame is kept when nearly all its cells match a character, it is not nearly
empty, and it is unlike the frames already kept from that film. Colours go to the nearest of the 16.
"""
import argparse
import json
import subprocess
import sys
from pathlib import Path

import numpy as np

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parent.parent)]
from still import EGA, _mask  # noqa: E402

W, H, ROWS, COLS = 640, 800, 50, 80
GLYPHS = [*range(32, 127), *range(0xA1, 0x100), *range(0x391, 0x3CA), *range(0x2500, 0x25A0), *range(0x25A0, 0x2600), *range(0x2190, 0x219A),
          *map(ord, "·•…–—‘’“”′″‹›√∞∩≈≡≤≥∙⌂⌐⌠⌡☺☻☼♀♂♠♣♥♦♪♫✓✗✦✧★☆⚆⠿⣿")]
PAL = np.array(EGA, "f4")


def masks():
    seen, codes, out = set(), [], []
    for c in GLYPHS:
        try:
            m = _mask(c)
        except Exception:
            continue
        if m.shape == (16, 8) and (c == 32 or m.any()) and m.tobytes() not in seen:
            seen.add(m.tobytes()), codes.append(c), out.append(m.ravel())
    return np.array(codes, "u4"), np.array(out, "f4")


def read(frame, codes, bank):
    """A picture of 640 x 800 as cells, and the share of cells that match a character to within a few dots."""
    t = frame.reshape(ROWS, 16, COLS, 8, 3).transpose(0, 2, 1, 3, 4).reshape(-1, 128, 3).astype("f4")
    n = np.arange(len(t))
    a = t[n, np.abs(t - np.median(t, 1, keepdims=True)).sum(2).argmax(1)]                # the pixel least like the rest
    b = np.median(t, 1)
    for _ in range(3):
        on = np.abs(t - a[:, None]).sum(2) < np.abs(t - b[:, None]).sum(2)
        k = on.sum(1, keepdims=True)
        a = np.where(k > 0, (t * on[..., None]).sum(1) / np.maximum(k, 1), a)
        b = np.where(k < 128, (t * ~on[..., None]).sum(1) / np.maximum(128 - k, 1), b)
    flat = np.abs(a - b).sum(1) < 48
    on[flat] = False
    x = on.astype("f4")
    miss = x.sum(1)[:, None] + bank.sum(1)[None] - 2 * x @ bank.T                       # dots that differ
    turned = 128 - miss                                                                  # the same with ink and paper swapped
    i, j = miss.argmin(1), turned.argmin(1)
    swap = turned[n, j] < miss[n, i]
    best, off = np.where(swap, j, i), np.where(swap, turned[n, j], miss[n, i])
    ink, paper = np.where(swap[:, None], b, a), np.where(swap[:, None], a, b)
    paper[flat] = ink[flat] = np.median(t[flat], 1)

    def near(c):
        return ((c[:, None] - PAL[None]) ** 2 @ np.array([.3, .59, .11], "f4")).argmin(1).astype("u1")
    ink, paper, ch = near(ink), near(paper), codes[best]
    ch[flat | (ink == paper)] = 32
    ink[ch == 32] = 7
    return ch.reshape(ROWS, COLS), ink.reshape(ROWS, COLS), paper.reshape(ROWS, COLS), float((off <= 6).mean())


def frames(path):
    r = subprocess.run(["ffmpeg", "-v", "error", "-threads", "1", "-skip_frame", "nokey", "-i", str(path), "-vsync", "0", "-frames:v", "40",
                        "-vf", f"scale={W}:{H}:flags=area", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"], capture_output=True, timeout=60)
    return np.frombuffer(r.stdout[:len(r.stdout) // (W * H * 3) * W * H * 3], "u1").reshape(-1, H, W, 3)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("list"), ap.add_argument("out"), ap.add_argument("--root", default="."), ap.add_argument("--part", default="0/1")
    ap.add_argument("--most", type=int, default=12, help="screens kept from one film")
    a = ap.parse_args()
    k, n = map(int, a.part.split("/"))
    codes, bank = masks()
    kept, names, tally = [], [], {}
    for f in Path(a.list).read_text().split("\n")[k::n]:
        if not f:
            continue
        try:
            size = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height", "-of", "csv=p=0",
                                   str(Path(a.root) / f)], capture_output=True, text=True, timeout=20).stdout.strip().strip(",")
            if size not in ("640,800", "1280,1600", "2560,3200"):
                tally["other size"] = tally.get("other size", 0) + 1
                continue
            mine, poor = [], 0
            for x in frames(Path(a.root) / f):
                ch, ink, paper, ok = read(x, codes, bank)
                if ok < .93:
                    poor += 1
                    continue
                if (ch != 32).mean() + (paper != np.bincount(paper.ravel()).argmax()).mean() < .06:
                    continue
                c = np.stack([ch, ink, paper])
                if all((c != m).any(0).mean() > .12 for m in mine):
                    mine.append(c)
                if len(mine) >= a.most:
                    break
            kept += mine
            names += [f] * len(mine)
            what = "read" if mine else "poor match" if poor else "empty"
        except Exception as e:
            what = type(e).__name__
        tally[what] = tally.get(what, 0) + 1
    z = np.array(kept, "u4").reshape(-1, 3, ROWS, COLS)
    np.savez_compressed(a.out, ch=z[:, 0], ink=z[:, 1].astype("u1"), paper=z[:, 2].astype("u1"), names=np.array(names))
    print(a.part, len(z), "screens", json.dumps(tally), flush=True)


if __name__ == "__main__":
    main()
