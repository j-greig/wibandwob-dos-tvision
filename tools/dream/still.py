"""Dream screens as pictures: the screen alone, no labels, 16 x 32 pixels a cell (James, 30 Dec: 2x, and never a label).

    save(cells, "out.png")                     cells: (characters, ink, paper), 25 or 50 x 80; also keeps out.npz, so it can be drawn again
    python3 tools/dream/still.py SHEET.png OUT_FOLDER     the dream screens out of an old labelled sheet, read back to cells
"""
import base64
import json
import re
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
CELL = 16
_P = []


def picture(cells, cell=CELL):
    """DejaVu letters, smoothed, as films of the desk have. Not for dreams: use flat() or save()."""
    from cells_paint import Painter
    if not _P:
        _P.append(Painter())
    return _P[0].rgb(cells[0].astype("u4"), cells[1].astype("u1"), cells[2].astype("u1"), cell=cell)


_MASKS = {}
_FILM = {}
ATLAS = Path(__file__).resolve().parents[2] / "kernel/pages/atlas-film.js"


def _film():
    """The letters the terminal films are drawn with (kernel/tools/make_atlas.py): {code: its halves, 16 x 8 dots each}."""
    if not _FILM:
        js = ATLAS.read_text()
        cps, idx, wide = (json.loads(re.search(k + r":(\[[^\]]*\])", js)[1]) for k in ("cps", "idx", "wide"))
        bits = np.frombuffer(base64.b64decode(re.search(r'bits:"([^"]*)"', js)[1]), "u1").reshape(-1, 16)
        for c, i, w in zip(cps, idx, wide):
            _FILM[c] = [np.unpackbits(bits[i + k]).reshape(16, 8).astype(bool) for k in range(w + 1)]
    return _FILM


def _unifont(c):
    """A letter the film set has not got, from the font that set was made from, by the same rule: dot by dot, a wide one squeezed."""
    from PIL import Image, ImageDraw, ImageFont

    import cells_paint
    for f in [f for f in cells_paint.FONTS if "unifont" in f]:
        font = ImageFont.truetype(f, 16)
        w = int(font.getlength(c))
        if w in (8, 16):
            im = Image.new("1", (w, 16))
            ImageDraw.Draw(im).text((0, 0), c, font=font, fill=1)
            m = np.asarray(im)
            return m if w == 8 else m[:, ::2] | m[:, 1::2]
    return None


def _mask(code):
    """A character as the terminal films draw it: 8 x 16 dots, each on or off."""
    asked, code = code, max(code, 32)
    if asked not in _MASKS:
        halves = _film().get(code)
        m = halves[0] if halves and len(halves) == 1 else _unifont(chr(code))
        if m is None:
            m = picture((np.array([[code]]), np.array([[15]]), np.array([[0]])), 8)[..., 0] > 127
        _MASKS[asked] = m
    return _MASKS[asked]


def flat(cells, cell=CELL):
    """Cells as colour numbers 0 to 15, each dot whole: every pixel is its cell's ink or its paper. `cell` is a multiple of 8."""
    if cell % 8:
        raise ValueError("a cell is 8 dots wide: use 8, 16, 24, 32 ...")
    ch, ink, paper = cells
    seen, at = np.unique(ch, return_inverse=True)
    dots = np.stack([_mask(int(c)) for c in seen])[at.reshape(ch.shape)]          # rows, cols, 16, 8
    for c in seen:
        halves = _film().get(int(c), [])
        if len(halves) == 2:                                          # a wide letter takes the empty cell after it, as in the films
            for r, k in zip(*np.nonzero(ch == c)):
                if k + 1 < ch.shape[1] and ch[r, k + 1] in (0, 32):
                    dots[r, k], dots[r, k + 1] = halves
    px = np.where(dots, ink[..., None, None], paper[..., None, None]).astype(np.uint8)
    px = px.transpose(0, 2, 1, 3).reshape(ch.shape[0] * 16, ch.shape[1] * 8)
    return px.repeat(cell // 8, 0).repeat(cell // 8, 1)


def write(px, colours, out, dpi=None):
    from PIL import Image
    im = Image.fromarray(px, "P")
    im.putpalette([v for c in colours for v in c])
    im.save(out, optimize=True, **({"dpi": (dpi, dpi)} if dpi else {}))


EGA = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170), (85, 85, 85),
       (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]


def save(cells, out):
    write(flat(cells), EGA, out)
    np.savez_compressed(Path(out).with_suffix(".npz"), ch=cells[0], ink=cells[1], paper=cells[2])


def read_back(pic, chars, cell=8):
    """Cells from a picture painted at this size: each tile is matched against every character in every pair of colours it holds."""
    rows, cols = pic.shape[0] // (cell * 2), pic.shape[1] // cell
    ch, ink, paper = np.full((rows, cols), 32, "u4"), np.full((rows, cols), 7, "u1"), np.zeros((rows, cols), "u1")
    n = len(chars)
    known = {}
    for i in range(16):
        for p in range(16):
            row = picture((np.array([chars], "u4"), np.full((1, n), i), np.full((1, n), p)), cell)
            for k in range(n):
                known.setdefault(row[:, k * cell:(k + 1) * cell].tobytes(), (chars[k], i, p))
    missed = 0
    for y in range(rows):
        for x in range(cols):
            hit = known.get(pic[y * cell * 2:(y + 1) * cell * 2, x * cell:(x + 1) * cell].tobytes())
            if hit:
                ch[y, x], ink[y, x], paper[y, x] = hit
            else:
                missed += 1
    return (ch, ink, paper), missed


def main():
    from PIL import Image
    sheet, out = np.asarray(Image.open(sys.argv[1]).convert("RGB")), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    chars = sorted(set(json.loads(Path("/tmp/dream/vocab.json").read_text())) - {0} | {32, ord("?")})
    c, tall = 8, 28 * 16                                  # show.py's sheet: a name, 25 rows, two rows of words; the dream from column 82
    for i in range(sheet.shape[0] // tall):
        part = sheet[i * tall + 16:i * tall + 16 + 25 * 16, 82 * c:162 * c]
        cells, missed = read_back(part, chars)
        same = np.array_equal(picture(cells, c), part)
        save(cells, out / f"dream-{i + 1}.png")
        print(f"dream-{i + 1}.png", "tiles not read:", missed, "same as the old picture:", same, picture(cells).shape)


if __name__ == "__main__":
    main()
