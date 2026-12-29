"""Draws cells as pixels: any part of a desk, at any whole size of cell. Needs numpy, numba, pillow.

    P = Painter()
    P.yuv(ch, ink, paper, cell=12)                       # the whole of it, 12 x 24 pixels a cell, as yuv420p bytes
    P.rgb(ch, ink, paper, cell=24, x=100, y=10, size=(3840, 2160))   # from cell 100,10, twice as large
    P.layers(layers, cell=24)                            # windows between the cells: SteppedDesk.layers(), as yuv420p bytes

Frames, blocks and shades are drawn from their rules, so lines meet at every size. Letters come from DejaVu Sans Mono
and, for what it lacks, the other fonts here, made to fit one cell, or two where the desk gives a character two (its
second cell holds 0).
"""
import glob
import os
import sys
import unicodedata
from typing import NamedTuple

import numpy as np

try:
    from numba import njit, prange
    from PIL import Image, ImageDraw, ImageFont
except ImportError as e:
    raise ImportError(f"{e}. Film tools and their tests need: python3 -m pip install -r tools/requirements-film.txt (tools/cloud_setup.sh does it)", name=e.name) from None

EGA = np.array([(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170), (85, 85, 85),
                (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)], np.float32)
_K = np.array([[.2126, .7152, .0722], [-.1146, -.3854, .5], [.5, -.4542, -.0458]], np.float32)          # BT.709
YUV = np.rint((EGA @ _K.T) * np.array([219, 224, 224], np.float32) / 255 + np.array([16, 128, 128])).astype(np.int32)
FONTS = ["/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
         "/usr/share/fonts/truetype/freefont/FreeMono.ttf", "/usr/share/fonts/truetype/freefont/FreeSerif.ttf",
         "/usr/share/fonts/truetype/noto/NotoSerifTibetan-Regular.ttf", "/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf",
         "/usr/share/fonts/opentype/unifont/unifont.otf", "/usr/share/fonts/opentype/unifont/unifont_upper.otf"]
if sys.platform == "darwin":           # the same files where a Mac keeps fonts, else Menlo, which has DejaVu's shapes
    kept = [os.path.expanduser("~/Library/Fonts/"), "/Library/Fonts/"]
    FONTS = [d + os.path.basename(f) for f in FONTS for d in kept] + ["/System/Library/Fonts/Menlo.ttc", "/System/Library/Fonts/Supplemental/Arial Unicode.ttf"]
    FONTS += sorted(glob.glob(kept[0] + "unifont*.otf"))
FONTS = [f for f in FONTS if os.path.exists(f)]
# up, right, down, left: 0 nothing, 1 thin, 2 double, 3 thick
BOX = {}
for chars, arms in (("─│┌┐└┘├┤┬┴┼", ("0101", "1010", "0110", "0011", "1100", "1001", "1110", "1011", "0111", "1101", "1111")),
                    ("═║╔╗╚╝╠╣╦╩╬", ("0202", "2020", "0220", "0022", "2200", "2002", "2220", "2022", "0222", "2202", "2222")),
                    ("━┃┏┓┗┛┣┫┳┻╋", ("0303", "3030", "0330", "0033", "3300", "3003", "3330", "3033", "0333", "3303", "3333")),
                    ("╞╡╪╟╢╫╒╕╘╛╓╖╙╜╤╧╥╨", ("1210", "1012", "1212", "2120", "2021", "2121", "0210", "0012", "1200", "1002", "0120", "0021", "2100", "2001", "0212", "1202", "0121", "2101")),
                    ("╴╵╶╷╸╹╺╻", ("0001", "1000", "0100", "0010", "0003", "3000", "0300", "0030"))):
    for c, a in zip(chars, arms):
        BOX[c] = [int(v) for v in a]


def _box(arms, w, h):
    m = np.zeros((h, w), np.uint8)
    t = max(1, round(w / 8))
    g = max(1, round(w / 7))
    cx, cy = (w - t) // 2, (h - t) // 2
    wide = {0: 0, 1: t, 2: t, 3: t * 2}
    up, right, down, left = arms
    dv, dh = 2 in (up, down), 2 in (left, right)
    def ver(a, y0, y1):
        if a == 2:
            m[y0:y1, cx - g:cx - g + t] = 255
            m[y0:y1, cx + g:cx + g + t] = 255
        elif a:
            k = wide[a]
            x = (w - k) // 2
            m[y0:y1, x:x + k] = 255
    def hor(a, x0, x1):
        if a == 2:
            m[cy - g:cy - g + t, x0:x1] = 255
            m[cy + g:cy + g + t, x0:x1] = 255
        elif a:
            k = wide[a]
            y = (h - k) // 2
            m[y:y + k, x0:x1] = 255
    ex, ey = (g if dv else 0), (g if dh else 0)
    if up: ver(up, 0, cy + ey + t)
    if down: ver(down, cy - ey, h)
    if left: hor(left, 0, cx + ex + t)
    if right: hor(right, cx - ex, w)
    if dv and dh:                                  # a double corner or crossing: open the inside of the lines
        m[cy - g + t:cy + g, cx - g + t:cx + g] = 0
        if up: m[:cy - g + t, cx - g + t:cx + g] = 0
        if down: m[cy + g:, cx - g + t:cx + g] = 0
        if left: m[cy - g + t:cy + g, :cx - g + t] = 0
        if right: m[cy - g + t:cy + g, cx + g:] = 0
        if not up: m[:cy - g] = 0
        if not down: m[cy + g + t:] = 0
    return m


def _soft(w, h, draw):
    """Drawn four times as large and brought down, for curves and slopes."""
    im = Image.new("L", (w * 4, h * 4))
    draw(ImageDraw.Draw(im), w * 4, h * 4, max(1, round(w / 8)) * 4)
    return np.asarray(im.resize((w, h), Image.BOX))


def _special(c, w, h):
    if c in BOX:
        return _box(BOX[c], w, h)
    if c in "╭╮╰╯":
        t0 = max(1, round(w / 8))
        cx, cy = (w - t0) // 2, (h - t0) // 2
        def arc(d, W, H, t):
            r = min(W * .42, cx * 4 - t / 2 if cx else W * .42, W - cx * 4 - t / 2)
            x, y = cx * 4, cy * 4
            sx, sy = (1 if c in "╭╰" else -1), (1 if c in "╭╮" else -1)
            ox, oy = x + t / 2 + sx * r, y + t / 2 + sy * r
            box = [ox - r - t / 2, oy - r - t / 2, ox + r + t / 2 - 1, oy + r + t / 2 - 1]
            a = {"╭": 180, "╮": 270, "╯": 0, "╰": 90}[c]
            d.arc(box, a, a + 90, fill=255, width=t)
            d.rectangle([x, oy, x + t - 1, H] if sy > 0 else [x, 0, x + t - 1, oy], fill=255)
            d.rectangle([ox, y, W, y + t - 1] if sx > 0 else [0, y, ox, y + t - 1], fill=255)
        return _soft(w, h, arc)
    if c in "╱╲╳":
        def slope(d, W, H, t):
            if c in "╱╳": d.line([0, H, W, 0], fill=255, width=int(t * 1.1))
            if c in "╲╳": d.line([0, 0, W, H], fill=255, width=int(t * 1.1))
        return _soft(w, h, slope)
    m = np.zeros((h, w), np.uint8)
    if c == "█": m[:] = 255
    elif c == "▀": m[:h // 2] = 255
    elif c == "▄": m[h // 2:] = 255
    elif c == "▌": m[:, :w // 2] = 255
    elif c == "▐": m[:, w // 2:] = 255
    elif c == "■": m[h * 3 // 8:h * 3 // 8 + w * 2 // 3, w // 6:w // 6 + w * 2 // 3] = 255
    elif c in "░▒▓":
        q = max(1, w // 6)
        y, x = np.mgrid[:h, :w] // q
        k = (x + 2 * (y % 2)) % 4 == 0 if c == "░" else (x + y) % 2 == 0
        m[k if c != "▓" else ~((x + 2 * (y % 2)) % 4 == 0)] = 255
    else:
        return None
    return m


class _Atlas:
    def __init__(self, w):
        self.w, self.h = w, w * 2
        self.masks = np.zeros((256, self.h, w), np.uint8)
        self.n = 1
        self.at = np.full(0x20000, -1, np.int32)
        self.at[[0, 32, 0xA0]] = 0
        self.halves = np.zeros((0x20000, 2), np.int32)    # of a wide character: the mask of its left and of its right half
        size = 8
        while ImageFont.truetype(FONTS[0], size + 1).getlength("M") <= w + .3:
            size += 1
        self.fonts = [ImageFont.truetype(f, size) for f in FONTS]
        self.base = round(self.h * .5 + size * .36)
        self.blank = [bytes(f.getmask("\U0001fbff")) for f in self.fonts]

    def draw(self, c, wide=1):
        """The mask of a character, fitted to one cell or to two."""
        W = self.w * wide
        s = _special(c, self.w, self.h)
        if s is not None:
            return s
        for f, none in zip(self.fonts, self.blank):
            k = f.getmask(c)
            if k.getbbox() and bytes(k) != none:
                break
        n = max(1, round(f.getlength(c)))
        pad = W
        im = Image.new("L", (n + 2 * pad, self.h * 2))
        ImageDraw.Draw(im).text((pad, self.h // 2 + self.base), c, font=f, fill=255, anchor="ls")
        a = np.asarray(im)
        ink = np.flatnonzero(a.max(0))
        x0, x1 = min(ink[0], pad), max(ink[-1] + 1, pad + n)
        if n <= W + 1 and ink[0] >= pad - 1 and ink[-1] <= pad + n:
            x0, x1 = pad - (W - n) // 2, pad - (W - n) // 2 + W
        part = Image.fromarray(a[self.h // 2:self.h // 2 + self.h, x0:x1])
        if part.width > W:                         # a glyph wider than its cells is made narrower
            part = part.resize((W, self.h), Image.LANCZOS)
        elif part.width < W:
            full = Image.new("L", (W, self.h))
            full.paste(part, ((W - part.width) // 2, 0))
            part = full
        return np.asarray(part)

    def add(self, mask):
        if self.n == len(self.masks):
            self.masks = np.concatenate([self.masks, np.zeros_like(self.masks)])
        self.masks[self.n] = mask
        self.n += 1
        return self.n - 1

    def index(self, ch):
        code = np.minimum(ch, 0x1FFFF)
        i = self.at[code]
        if (i < 0).any():
            for o in np.unique(ch[i < 0]):
                c, k = chr(int(o)), min(int(o), 0x1FFFF)
                self.at[k] = self.add(self.draw(c))
                if unicodedata.east_asian_width(c) in "WF":
                    both = self.draw(c, 2)
                    self.halves[k] = self.add(both[:, :self.w]), self.add(both[:, self.w:])
            i = self.at[code]
        left = self.halves[code[..., :-1]]
        two = (left[..., 0] > 0) & (code[..., 1:] == 0)
        i[..., :-1][two] = left[two][:, 0]
        i[..., 1:][two] = left[two][:, 1]
        return i


# What a pixel is, for each pair of colours and each strength of the mask: the pair is ink * 16 + paper.
_A = np.arange(256)
_PAIRS = [(f, b) for f in range(16) for b in range(16)]
Y_OF = np.array([YUV[b, 0] + (YUV[f, 0] - YUV[b, 0]) * _A // 255 for f, b in _PAIRS], np.uint8)
RGB_OF = np.array([(EGA[b][None] + ((EGA[f] - EGA[b])[None].astype(np.int32) * _A[:, None]) // 255) for f, b in _PAIRS], np.uint8)


@njit(parallel=True, cache=True)
def _yuv(ix, ink, paper, masks, C, table, w, h, ox, oy, W, H, Y, U, V, first, last):
    """first, last: the columns of pixels to draw, for each pair of rows; nothing where last is not past first."""
    rows, cols = ix.shape
    for py in prange(H // 2):
        x0, x1 = first[py], last[py]
        if x1 <= x0:
            continue
        for k in range(2):
            y = py * 2 + k + oy
            cy, gy = y // h, y % h
            px = x0
            while px < x1:                         # a cell at a time
                x = px + ox
                cx = x // w
                end = min(x1, (cx + 1) * w - ox)
                if 0 <= cy < rows and 0 <= cx < cols:
                    pair, m, gx = ink[cy, cx] * 16 + paper[cy, cx], ix[cy, cx], x - cx * w
                    for i in range(end - px):
                        Y[py * 2 + k, px + i] = table[pair, masks[m, gy, gx + i]]
                else:
                    Y[py * 2 + k, px:end] = table[0, 0]
                px = end
        for qx in range(x0 // 2, x1 // 2):
            u = v = 0
            for k in range(2):
                y = py * 2 + k + oy
                cy, gy = y // h, y % h
                for j in range(2):
                    x = qx * 2 + j + ox
                    cx = x // w
                    if 0 <= cy < rows and 0 <= cx < cols:
                        f, b = ink[cy, cx], paper[cy, cx]
                        a = int(masks[ix[cy, cx], gy, x - cx * w])
                        u += C[b, 1] * 255 + (C[f, 1] - C[b, 1]) * a
                        v += C[b, 2] * 255 + (C[f, 2] - C[b, 2]) * a
                    else:
                        u += 128 * 255
                        v += 128 * 255
            U[py, qx] = u // 1020
            V[py, qx] = v // 1020


@njit(parallel=True, cache=True)
def _over(ix, ink, paper, clear, masks, C, table, w, h, left, top, box, shade, Y, U, V):
    """Draws cells over what is there, their corner at the pixel left, top; only inside box, and not the clear ones.
    shade: in the colours of a window's shadow (Turbo Vision's applyShadow)."""
    H, W = Y.shape
    x0, y0 = max(0, left, box[0]), max(0, top, box[1])
    x1, y1 = min(W, left + ix.shape[1] * w, box[2]), min(H, top + ix.shape[0] * h, box[3])
    if x1 <= x0 or y1 <= y0:
        return
    for py in prange(y0 // 2, (y1 + 1) // 2):
        for y in range(max(y0, py * 2), min(y1, py * 2 + 2)):
            cy, gy = (y - top) // h, (y - top) % h
            for x in range(x0, x1):
                cx = (x - left) // w
                if clear[cy, cx]:
                    continue
                pair = (128 if paper[cy, cx] else 8) if shade else ink[cy, cx] * 16 + paper[cy, cx]
                Y[y, x] = table[pair, masks[ix[cy, cx], gy, x - left - cx * w]]
        if py >= U.shape[0]:
            continue
        for qx in range(x0 // 2, min(U.shape[1], (x1 + 1) // 2)):
            u = v = n = 0
            for y in range(max(y0, py * 2), min(y1, py * 2 + 2)):
                for x in range(max(x0, qx * 2), min(x1, qx * 2 + 2)):
                    cy, cx = (y - top) // h, (x - left) // w
                    if clear[cy, cx]:
                        continue
                    f, b = ((8, 0) if paper[cy, cx] else (0, 8)) if shade else (ink[cy, cx], paper[cy, cx])
                    a = int(masks[ix[cy, cx], (y - top) % h, x - left - cx * w])
                    u += C[b, 1] * 255 + (C[f, 1] - C[b, 1]) * a
                    v += C[b, 2] * 255 + (C[f, 2] - C[b, 2]) * a
                    n += 1
            if n:                                  # a pair of pixels that is half covered has half of each colour
                U[py, qx] = (u + int(U[py, qx]) * 255 * (4 - n)) // 1020
                V[py, qx] = (v + int(V[py, qx]) * 255 * (4 - n)) // 1020


@njit(parallel=True, cache=True)
def _rgb(ix, ink, paper, masks, table, w, h, out):
    H, W = out.shape[:2]
    for y in prange(H):
        cy, gy = y // h, y % h
        for cx in range((W + w - 1) // w):
            pair, m = ink[cy, cx] * 16 + paper[cy, cx], ix[cy, cx]
            for i in range(min(w, W - cx * w)):
                a = masks[m, gy, i]
                for c in range(3):
                    out[y, cx * w + i, c] = table[pair, a, c]


@njit(parallel=True, cache=True)
def _deep(ix, ink, paper, colours, masks, w, h, out):
    rows, cols = ix.shape
    for y in prange(rows * h):
        cy, gy = y // h, y % h
        for cx in range(cols):
            m, f, b = ix[cy, cx], ink[cy, cx], paper[cy, cx]
            for i in range(w):
                a = int(masks[m, gy, i])
                for c in range(3):
                    p = int(colours[b, c])
                    out[y, cx * w + i, c] = p + (int(colours[f, c]) - p) * a // 255


@njit(parallel=True, cache=True)
def _over_deep(ix, ink, paper, clear, masks, colours, w, h, left, top, box, shade, out):
    """_over, in 256 colours and as rgb."""
    H, W = out.shape[:2]
    x0, y0 = max(0, left, box[0]), max(0, top, box[1])
    x1, y1 = min(W, left + ix.shape[1] * w, box[2]), min(H, top + ix.shape[0] * h, box[3])
    for y in prange(y0, max(y0, y1)):
        cy, gy = (y - top) // h, (y - top) % h
        for x in range(x0, x1):
            cx = (x - left) // w
            if clear[cy, cx]:
                continue
            f, b = ((8, 0) if paper[cy, cx] else (0, 8)) if shade else (ink[cy, cx], paper[cy, cx])
            a = int(masks[ix[cy, cx], gy, x - left - cx * w])
            for c in range(3):
                p = int(colours[b, c])
                out[y, x, c] = p + (int(colours[f, c]) - p) * a // 255


@njit(parallel=True, cache=True)
def _rgb_yuv(p, K, Y, U, V):
    for y in prange(Y.shape[0]):
        for x in range(Y.shape[1]):
            r, g, b = p[y, x]
            Y[y, x] = int((K[0, 0] * r + K[0, 1] * g + K[0, 2] * b) * 219 / 255 + 16.5)
    for y in prange(U.shape[0]):
        for x in range(U.shape[1]):
            r = g = b = 0.
            for j in range(2):
                for i in range(2):
                    r += p[y * 2 + j, x * 2 + i, 0]
                    g += p[y * 2 + j, x * 2 + i, 1]
                    b += p[y * 2 + j, x * 2 + i, 2]
            U[y, x] = int((K[1, 0] * r + K[1, 1] * g + K[1, 2] * b) * 224 / 1020 + 128.5)
            V[y, x] = int((K[2, 0] * r + K[2, 1] * g + K[2, 2] * b) * 224 / 1020 + 128.5)


class Painter:
    def __init__(self):
        self.atlases = {}
        self.last = self.pic = None

    def _at(self, cell):
        if cell not in self.atlases:
            self.atlases[cell] = _Atlas(cell)
        return self.atlases[cell]

    def yuv(self, ch, ink, paper, cell=12, x=0., y=0., size=None):
        """yuv420p, BT.709. x, y: the cell at the top left; a part of a cell is a part of its pixels."""
        W, H = size or (ch.shape[1] * cell, ch.shape[0] * cell * 2)
        h = cell * 2
        A = self._at(cell)
        ix = A.index(ch)
        ox, oy = int(round(x * cell)), int(round(y * h))
        view = (ix.shape, cell, ox, oy, W, H)
        first, last = np.zeros(H // 2, np.int64), np.full(H // 2, W, np.int64)
        if self.last and self.last[0] == view:     # the same view as last time: only the part of each row of cells that changed
            _, i, f, b = self.last
            other = (ix != i) | (ink != f) | (paper != b)
            last[:] = 0
            for r in np.flatnonzero(other.any(1)):
                c = np.flatnonzero(other[r])
                x0, x1 = max(0, c[0] * cell - ox) & ~1, min(W, ((c[-1] + 1) * cell - ox + 1) & ~1)
                rows = slice(max(0, (r * h - oy) // 2), max(0, ((r + 1) * h - oy + 1) // 2))
                was = last[rows] > first[rows]     # a pair of pixel rows can belong to two rows of cells
                first[rows] = np.where(was, np.minimum(first[rows], x0), x0)
                last[rows] = np.maximum(last[rows], x1)
        else:
            self.pic = np.empty(H * W + 2 * (H // 2) * (W // 2), np.uint8)
        n, q = H * W, (H // 2) * (W // 2)
        Y, U, V = self.pic[:n].reshape(H, W), self.pic[n:n + q].reshape(H // 2, W // 2), self.pic[n + q:].reshape(H // 2, W // 2)
        if (last > first).any():
            _yuv(ix, ink, paper, A.masks, YUV, Y_OF, cell, h, ox, oy, W, H, Y, U, V, first, last)
        self.last = view, ix.copy(), ink.copy(), paper.copy()
        return self.pic.tobytes()

    def layers(self, layers, cell=12, x=0., y=0., size=None):
        """yuv420p of layers (read_layers), the back one first. A layer stands where it says, to the pixel."""
        rows, cols = layers[0].ch.shape
        W, H = size or (cols * cell, rows * cell * 2)
        deep = next((a.deep[2] for a in layers if a.deep), None)       # they share one table
        if len(layers) == 1 and deep is None:
            return self.yuv(layers[0].ch, layers[0].ink, layers[0].paper, cell, x, y, size)
        h = cell * 2
        A = self._at(cell)
        self.last = None
        n, q = H * W, (H // 2) * (W // 2)
        pic = np.empty(n + 2 * q, np.uint8)
        pic[:n], pic[n:] = YUV[0, 0], 128
        rgb = None if deep is None else np.zeros((H, W, 3), np.uint8)
        Y, U, V = pic[:n].reshape(H, W), pic[n:n + q].reshape(H // 2, W // 2), pic[n + q:].reshape(H // 2, W // 2)
        ox, oy = int(round(x * cell)), int(round(y * h))
        drawn = []
        over, onto = (_over, (Y, U, V)) if deep is None else (_over_deep, (rgb,))
        for a in layers:
            clear = a.ch == CLEAR
            ix = A.index(np.where(clear, 32, a.ch))
            left, top = int(round(a.x * cell)) - ox, int(round(a.y * h)) - oy
            high, wide = a.ch.shape
            if a.shadow:                           # Turbo Vision's: two cells to the right and one below, on whatever is there
                right, foot = left + wide * cell, top + high * h
                for box in ((right, top + h, right + 2 * cell, foot + h), (left + 2 * cell, foot, right, foot + h)):
                    for args in drawn:
                        over(*args, np.array(box), True, *onto)
            args = (ix, *(a.deep[:2] if a.deep else (a.ink, a.paper)), clear, A.masks, *((YUV, Y_OF) if deep is None else (deep,)), cell, h, left, top)
            over(*args, np.array((0, 0, W, H)), False, *onto)
            drawn.append(args)
        if deep is not None:
            _rgb_yuv(rgb, _K, Y, U, V)
        return pic.tobytes()

    def deep(self, ch, ink, paper, colours, cell=12, yuv=False):
        """The whole of a frame in 256 colours (read_deep), as rgb or as yuv420p bytes."""
        A = self._at(cell)
        H, W = ch.shape[0] * cell * 2, ch.shape[1] * cell
        out = np.empty((H, W, 3), np.uint8)
        _deep(A.index(ch), ink, paper, colours, A.masks, cell, cell * 2, out)
        if not yuv:
            return out
        self.last = None
        n, q = H * W, (H // 2) * (W // 2)
        pic = np.empty(n + 2 * q, np.uint8)
        _rgb_yuv(out, _K, pic[:n].reshape(H, W), pic[n:n + q].reshape(H // 2, W // 2), pic[n + q:].reshape(H // 2, W // 2))
        return pic.tobytes()

    def rgb(self, ch, ink, paper, cell=12, x=0, y=0, size=None):
        W, H = size or (ch.shape[1] * cell, ch.shape[0] * cell * 2)
        A = self._at(cell)
        x, y = int(x), int(y)
        n, m = -(-W // cell), -(-H // (cell * 2))
        q = slice(max(0, y), y + m), slice(max(0, x), x + n)
        ix = A.index(ch[q])
        out = np.empty((min(H, ix.shape[0] * cell * 2), min(W, ix.shape[1] * cell), 3), np.uint8)
        _rgb(ix, ink[q], paper[q], A.masks, RGB_OF, cell, cell * 2, out)
        return out


CELL = np.dtype([("ch", "<u4"), ("ink", "u1"), ("paper", "u1"), ("none", "<u2")])


def read_cells(path):
    with open(path, "rb") as f:
        w, h = np.fromfile(f, "<i4", 2)
        a = np.fromfile(f, CELL, int(w) * int(h)).reshape(h, w)
    return a["ch"], a["ink"], a["paper"]


def read_deep(path):
    """(ink, paper, colours) of a frame that shows more than the sixteen colours: numbers into 256 colours. Nothing for the usual frame."""
    with open(path, "rb") as f:
        w, h = np.fromfile(f, "<i4", 2)
        a = np.fromfile(f, CELL, int(w) * int(h)).reshape(h, w)
        if f.read(4) != b"P256":
            return None
        return (a["none"] & 255).astype(np.uint8), (a["none"] >> 8).astype(np.uint8), np.fromfile(f, "u1", 768).reshape(256, 3)


CLEAR = 0xFFFFFFFF                                 # the character of a cell that shows what is under it


class Layer(NamedTuple):
    ch: np.ndarray
    ink: np.ndarray
    paper: np.ndarray
    x: float = 0.                                  # of its corner, in cells of the screen
    y: float = 0.
    shadow: bool = False
    id: str = ""
    deep: tuple = None                             # ink, paper and colours of 256, as read_deep has them


def read_layers(path, said, off=None):
    """The file desk_layers wrote and what it answered. off: {window id: (x, y)}, how far each stands from its cells."""
    out, data, at = [], np.fromfile(path, "u1"), 0
    while at < len(data):
        w, h = data[at:at + 8].view("<i4")
        a = data[at + 8:at + 8 + w * h * 8].view(CELL).reshape(h, w)
        at += 8 + int(w) * int(h) * 8
        deep = None
        if data[at:at + 4].tobytes() == b"P256":
            deep = (a["none"] & 255).astype(np.uint8), (a["none"] >> 8).astype(np.uint8), data[at + 4:at + 772].reshape(256, 3).copy()
            at += 772
        out.append(Layer(a["ch"], a["ink"], a["paper"], deep=deep))
    for i, k in enumerate(said["layers"]):
        dx, dy = (off or {}).get(k["id"], (0, 0))
        out[i + 1] = out[i + 1]._replace(x=k["x"] + dx, y=k["y"] + dy, shadow=k["shadow"], id=k["id"])
    return out


def write_cells(path, ch, ink, paper, colours=None):
    """colours: 256 of red, green, blue, and then ink and paper are numbers into it. Without it they are the sixteen."""
    a = np.zeros(ch.shape, CELL)
    a["ch"] = ch
    if colours is None:
        a["ink"], a["paper"] = ink, paper
    else:
        colours = np.asarray(colours, np.uint8).reshape(256, 3)
        near = ((colours[:, None].astype(int) - EGA[None].astype(int)) ** 2).sum(-1).argmin(1).astype("u1")
        a["ink"], a["paper"] = near[ink], near[paper]                  # for a reader that knows only the sixteen
        a["none"] = ink | paper.astype("<u2") << 8
    with open(path, "wb") as f:
        np.array([ch.shape[1], ch.shape[0]], "<i4").tofile(f)
        a.tofile(f)
        if colours is not None:
            f.write(b"P256" + colours.tobytes())
