#!/usr/bin/env python3
"""Posters from an imagining net, ready to screenprint: hard edges, no in-between colours, one flat ink per pixel.

    python3 tools/dream/poster.py NET_FOLDER OUT_FOLDER [--across 3 --down 6] [--seed 1 --heat 0.88 --pool 48] [--cell 32]

Dreams a pool of screens, keeps the richest, and writes:
  grid.png          the screens side by side, white paper between them, 16 EGA colours
  one-dream.png     the same screens grown into one picture: the net forgets the seams and dreams across them, 16 colours
  *-6-inks.png      the same with six inks on white paper
  inks/             for each six-ink poster, one black and white picture per ink, black where the ink goes
  poster.npz        the cells of both, to draw again at another size
"""
import argparse
import sys
from pathlib import Path

import numpy as np
import torch
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from imagine import COLS, ROWS, cells, dreams, fill, load  # noqa: E402
from still import picture  # noqa: E402

EGA = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170), (85, 85, 85),
       (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]
INKS = {"black": (17, 17, 17), "blue": (25, 40, 175), "teal": (0, 160, 160), "red": (215, 40, 45), "yellow": (250, 205, 40), "grey": (168, 168, 168)}
TO = ["black", "blue", "teal", "teal", "red", "red", "yellow", "grey", "grey", "blue", "teal", "teal", "red", "red", "yellow", "paper"]


def flat(c, cell):
    """Cells as a picture of colour numbers 0 to 15: every pixel is the cell's ink or its paper."""
    ch, ink, paper = c
    mask = picture((ch, np.full_like(ink, 15), np.zeros_like(paper)), cell)[..., 0] > 127
    big = [np.repeat(np.repeat(v, cell * 2, 0), cell, 1) for v in (ink, paper)]
    return np.where(mask, *big).astype(np.uint8)


def write(px, colours, out, dpi):
    im = Image.fromarray(px, "P")
    im.putpalette([v for c in colours for v in c])
    im.save(out, dpi=(dpi, dpi), optimize=True)


def richness(col):
    p = np.bincount((col >> 4).ravel(), minlength=16) / col.size
    return -(p[p > 0] * np.log(p[p > 0])).sum() - 1.2 * max(0, p[0] - .3)


def join(net, ch, col, heat, gen, passes=14):
    """Forget the seams between screens and dream across them: upright seams, level ones, then where they cross."""
    R, C = ch.shape
    for kind in ("upright", "level", "cross"):
        spots = [(y, x) for y in (range(0, R, ROWS) if kind == "upright" else range(ROWS // 2 + 1, R - ROWS, ROWS))
                 for x in (range(0, C, COLS) if kind == "level" else range(COLS // 2, C - COLS, COLS))]
        a, b = (torch.stack([v[y:y + ROWS, x:x + COLS] for y, x in spots]) for v in (ch, col))
        yy, xx = torch.meshgrid(torch.arange(ROWS), torch.arange(COLS), indexing="ij")
        ragged = torch.rand(len(spots), ROWS, COLS, generator=gen)
        near_x, near_y = (xx - COLS / 2).abs() < 11 + 10 * ragged, (yy - ROWS / 2).abs() < 4 + 4 * ragged
        hidden = near_x if kind == "upright" else near_y if kind == "level" else near_x & near_y
        for a, b, _ in fill(net, a, b, hidden, heat, passes, gen):
            pass
        for (y, x), p, q in zip(spots, a, b):
            ch[y:y + ROWS, x:x + COLS], col[y:y + ROWS, x:x + COLS] = p, q
    return ch, col


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("net"), ap.add_argument("out")
    ap.add_argument("--across", type=int, default=3), ap.add_argument("--down", type=int, default=6)
    ap.add_argument("--seed", type=int, default=1), ap.add_argument("--heat", type=float, default=.88), ap.add_argument("--pool", type=int, default=48)
    ap.add_argument("--cell", type=int, default=32), ap.add_argument("--dpi", type=int, default=300)
    a = ap.parse_args()
    out, n = Path(a.out), a.across * a.down
    (out / "inks").mkdir(parents=True, exist_ok=True)
    net, chars = load(a.net)
    got = [dreams(net, 12, a.heat, 16, a.seed * 1000 + i) for i in range(-(-max(a.pool, n) // 12))]
    ch, col = torch.cat([g[0] for g in got]), torch.cat([g[1] for g in got])
    best = sorted(range(len(ch)), key=lambda i: -richness(col[i].numpy()))[:n]
    best = [best[i] for i in np.random.default_rng(a.seed).permutation(n)]
    whole = [torch.cat([torch.cat([v[best[r * a.across + c]] for c in range(a.across)], 1) for r in range(a.down)], 0) for v in (ch, col)]
    tiles = cells(chars, *whole)
    grown = cells(chars, *join(net, whole[0].clone(), whole[1].clone(), a.heat, torch.Generator().manual_seed(a.seed)))
    np.savez_compressed(out / "poster.npz", grid=np.stack([v.astype("u4") for v in tiles]), one=np.stack([v.astype("u4") for v in grown]))
    w, h, gap = COLS * a.cell, ROWS * a.cell * 2, a.cell * 2
    px = flat(tiles, a.cell)
    grid = np.full((a.down * (h + gap) + 3 * gap, a.across * (w + gap) + 3 * gap), 15, np.uint8)
    for r in range(a.down):
        for c in range(a.across):
            y, x = 2 * gap + r * (h + gap), 2 * gap + c * (w + gap)
            grid[y:y + h, x:x + w] = px[r * h:r * h + h, c * w:c * w + w]
    names = ["paper", *INKS]
    to = np.array([names.index(t) for t in TO], np.uint8)
    for name, p in (("grid", grid), ("one-dream", flat(grown, a.cell))):
        write(p, EGA, out / f"{name}.png", a.dpi)
        six = to[p]
        write(six, [(255, 255, 255), *INKS.values()], out / f"{name}-6-inks.png", a.dpi)
        for i, ink in enumerate(names[1:], 1):
            Image.fromarray(six != i).save(out / "inks" / f"{name}-{i}-{ink}.png", dpi=(a.dpi, a.dpi), optimize=True)
        print(name, p.shape[::-1], "pixels,", len(np.unique(p)), "colours,", len(np.unique(six)) - 1, "inks and paper,", f"{p.shape[1] / a.dpi * 2.54:.0f} x {p.shape[0] / a.dpi * 2.54:.0f} cm at {a.dpi} dpi", flush=True)


if __name__ == "__main__":
    main()
