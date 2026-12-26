"""Draws cells as pixels: any part of a desk, at any whole size of cell. Needs numpy, numba, pillow.

    P = Painter()
    P.yuv(ch, ink, paper, cell=12)                       # the whole of it, 12 x 24 pixels a cell, as yuv420p bytes
    P.rgb(ch, ink, paper, cell=24, x=100, y=10, size=(3840, 2160))   # from cell 100,10, twice as large

Frames, blocks and shades are drawn from their rules, so lines meet at every size. Letters come from DejaVu Sans Mono
and, for what it lacks, the other fonts here, made to fit one cell.
"""
import os

import numpy as np
from numba import njit, prange
from PIL import Image, ImageDraw, ImageFont

EGA = np.array([(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170), (85, 85, 85),
                (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)], np.float32)
_K = np.array([[.2126, .7152, .0722], [-.1146, -.3854, .5], [.5, -.4542, -.0458]], np.float32)          # BT.709
YUV = np.rint((EGA @ _K.T) * np.array([219, 224, 224], np.float32) / 255 + np.array([16, 128, 128])).astype(np.int32)
FONTS = ["/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
         "/usr/share/fonts/truetype/freefont/FreeMono.ttf", "/usr/share/fonts/truetype/freefont/FreeSerif.ttf",
         "/usr/share/fonts/truetype/noto/NotoSerifTibetan-Regular.ttf", "/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf",
         "/usr/share/fonts/opentype/unifont/unifont.otf"]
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
        size = 8
        while ImageFont.truetype(FONTS[0], size + 1).getlength("M") <= w + .3:
            size += 1
        self.fonts = [ImageFont.truetype(f, size) for f in FONTS]
        self.base = round(self.h * .5 + size * .36)
        self.blank = [bytes(f.getmask("\U0001fbff")) for f in self.fonts]

    def draw(self, c):
        s = _special(c, self.w, self.h)
        if s is not None:
            return s
        for f, none in zip(self.fonts, self.blank):
            k = f.getmask(c)
            if k.getbbox() and bytes(k) != none:
                break
        n = max(1, round(f.getlength(c)))
        pad = self.w
        im = Image.new("L", (n + 2 * pad, self.h * 2))
        ImageDraw.Draw(im).text((pad, self.h // 2 + self.base), c, font=f, fill=255, anchor="ls")
        a = np.asarray(im)
        ink = np.flatnonzero(a.max(0))
        x0, x1 = min(ink[0], pad), max(ink[-1] + 1, pad + n)
        if n <= self.w + 1 and ink[0] >= pad - 1 and ink[-1] <= pad + n:
            x0, x1 = pad - (self.w - n) // 2, pad - (self.w - n) // 2 + self.w
        part = Image.fromarray(a[self.h // 2:self.h // 2 + self.h, x0:x1])
        if part.width > self.w:                    # a glyph wider than its cell is made narrower
            part = part.resize((self.w, self.h), Image.LANCZOS)
        elif part.width < self.w:
            full = Image.new("L", (self.w, self.h))
            full.paste(part, ((self.w - part.width) // 2, 0))
            part = full
        return np.asarray(part)

    def index(self, ch):
        i = self.at[np.minimum(ch, 0x1FFFF)]
        if (i < 0).any():
            for o in np.unique(ch[i < 0]):
                if self.n == len(self.masks):
                    self.masks = np.concatenate([self.masks, np.zeros_like(self.masks)])
                self.masks[self.n] = self.draw(chr(int(o)))
                self.at[min(int(o), 0x1FFFF)] = self.n
                self.n += 1
            i = self.at[np.minimum(ch, 0x1FFFF)]
        return i


@njit(parallel=True, cache=True)
def _yuv(ix, ink, paper, masks, C, w, h, ox, oy, W, H, Y, U, V, todo):
    rows, cols = ix.shape
    for n in prange(len(todo)):
        py = todo[n]
        for k in range(2):
            y = py * 2 + k + oy
            cy, gy = y // h, y % h
            for px in range(W):
                x = px + ox
                cx = x // w
                a = 0
                f = b = 0
                if 0 <= cy < rows and 0 <= cx < cols:
                    f, b = ink[cy, cx], paper[cy, cx]
                    a = int(masks[ix[cy, cx], gy, x - cx * w])
                Y[py * 2 + k, px] = C[b, 0] + ((C[f, 0] - C[b, 0]) * a) // 255
        for qx in range(W // 2):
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
        todo = np.arange(H // 2)
        if self.last and self.last[0] == view:     # the same view as last time: only rows of cells that changed
            _, i, f, b = self.last
            row = ((ix != i) | (ink != f) | (paper != b)).any(1)
            hit = np.zeros(H + 1, bool)
            for r in np.flatnonzero(row):
                hit[max(0, r * h - oy):max(0, (r + 1) * h - oy)] = True
            todo = np.flatnonzero(hit[:H // 2 * 2:2] | hit[1:H // 2 * 2:2])
        else:
            self.pic = np.empty((H, W), np.uint8), np.empty((H // 2, W // 2), np.uint8), np.empty((H // 2, W // 2), np.uint8)
        Y, U, V = self.pic
        if len(todo):
            _yuv(ix, ink, paper, A.masks, YUV, cell, h, ox, oy, W, H, Y, U, V, todo)
        self.last = view, ix.copy(), ink.copy(), paper.copy()
        return Y.tobytes() + U.tobytes() + V.tobytes()

    def rgb(self, ch, ink, paper, cell=12, x=0, y=0, size=None):
        W, H = size or (ch.shape[1] * cell, ch.shape[0] * cell * 2)
        A = self._at(cell)
        x, y = int(x), int(y)
        n, m = -(-W // cell), -(-H // (cell * 2))
        q = slice(max(0, y), y + m), slice(max(0, x), x + n)
        a = A.masks[A.index(ch[q])].astype(np.uint16)
        f, b = EGA[ink[q]].astype(np.int32), EGA[paper[q]].astype(np.int32)
        out = b[:, :, None, None] + (f - b)[:, :, None, None] * a[..., None] // 255
        r, c = a.shape[:2]
        return out.transpose(0, 2, 1, 3, 4).reshape(r * cell * 2, c * cell, 3).astype(np.uint8)[:H, :W]


CELL = np.dtype([("ch", "<u4"), ("ink", "u1"), ("paper", "u1"), ("none", "<u2")])


def read_cells(path):
    with open(path, "rb") as f:
        w, h = np.fromfile(f, "<i4", 2)
        a = np.fromfile(f, CELL).reshape(h, w)
    return a["ch"], a["ink"], a["paper"]


def write_cells(path, ch, ink, paper):
    a = np.zeros(ch.shape, CELL)
    a["ch"], a["ink"], a["paper"] = ch, ink, paper
    with open(path, "wb") as f:
        np.array([ch.shape[1], ch.shape[0]], "<i4").tofile(f)
        a.tofile(f)
