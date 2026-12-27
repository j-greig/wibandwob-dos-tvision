"""Windows laid on one picture, each with its name under it: sheet([(name, rows)], path, columns=, cell=).

rows is what tools/screens/score.py's Screen holds: (letter, ink, paper) for each cell. Needs what cells_paint.py needs.
"""
import numpy as np
from PIL import Image

from cells_paint import Painter


def grid(rows):
    h, w = len(rows), max(len(r) for r in rows)
    ch, ink, paper = np.full((h, w), 32, np.uint32), np.full((h, w), 7, np.uint8), np.zeros((h, w), np.uint8)
    for y, row in enumerate(rows):
        for x, (c, i, p) in enumerate(row):
            ch[y, x], ink[y, x], paper[y, x] = ord(c) if c else 0, i, p
    return ch, ink, paper


def label(text, w):
    ch = np.full((1, w), 32, np.uint32)
    for x, c in enumerate(text[:w]):
        ch[0, x] = ord(c)
    return ch, np.full((1, w), 15, np.uint8), np.zeros((1, w), np.uint8)


def sheet(shots, path, columns=4, cell=8):
    """Packed into columns, the shortest column first."""
    paint, gap = Painter(), 2
    tiles = [(n, grid(r)) for n, r in shots]
    wide = max(g[0].shape[1] for _, g in tiles)
    tall = [0] * min(columns, len(tiles))
    put = []
    for n, g in tiles:
        k = tall.index(min(tall))
        put.append((k * (wide + gap), tall[k], n, g))
        tall[k] += g[0].shape[0] + 1 + gap
    W, H = len(tall) * (wide + gap), max(tall)
    ch, ink, paper = np.full((H, W), 32, np.uint32), np.full((H, W), 7, np.uint8), np.zeros((H, W), np.uint8)
    for x, y, n, g in put:
        h, w = g[0].shape
        for a, b, l in zip((ch, ink, paper), g, label(n, w)):
            a[y:y + h, x:x + w] = b
            a[y + h:y + h + 1, x:x + w] = l
    Image.fromarray(np.asarray(paint.rgb(ch, ink, paper, cell=cell))).save(path)
