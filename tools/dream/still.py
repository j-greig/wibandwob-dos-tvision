"""Dream screens as pictures: the screen alone, no labels, 16 x 32 pixels a cell (James, 30 Dec: 2x, and never a label).

    save(cells, "out.png")                     cells: (characters, ink, paper), 25 x 80; also keeps out.npz, so it can be drawn again
    python3 tools/dream/still.py SHEET.png OUT_FOLDER     the dream screens out of an old labelled sheet, read back to cells
"""
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
CELL = 16
_P = []


def picture(cells, cell=CELL):
    from cells_paint import Painter
    if not _P:
        _P.append(Painter())
    return _P[0].rgb(cells[0].astype("u4"), cells[1].astype("u1"), cells[2].astype("u1"), cell=cell)


def save(cells, out):
    from PIL import Image
    Image.fromarray(picture(cells)).save(out)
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
