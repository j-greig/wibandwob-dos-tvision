"""A real desk and a dream desk that take the same actions, to set side by side.

    real, dream = Real(seed=7), Dreamt("/tmp/dream/v1")
    dream.begin(real.cells())                       # the dream starts from one real screen, and never sees another
    for a in [open_(1, 4, 3, 40, 12), key("m"), key("i"), click(10, 5), drag(20, 3, 50, 9), nothing()]:
        r, d = real.act(a), dream.act(a)            # each: (characters, ink, paper), as numbers of 25 x 80
"""
import json
import sys
from pathlib import Path

import numpy as np
import torch

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import record  # noqa: E402
from model import Dream, screen, under  # noqa: E402
from record import CLICK, DRAG, KEY, KEYS, KINDS, OPEN, TICK  # noqa: E402


def nothing():
    return (TICK, 0, 0, 0, 0, 0, 0)


def key(name):
    return (KEY, KEYS.index("space" if name == " " else name), 0, 0, 0, 0, 0)


def typed(text):
    return [key(c) for c in text]


def click(x, y):
    return (CLICK, 0, 0, x, y, 0, 0)


def drag(x1, y1, x2, y2):
    return (DRAG, 0, 0, x1, y1, x2, y2)


def open_(kind, x, y, w, h):
    """kind: a name from record.KINDS, or its number from 1."""
    k = KINDS.index(kind) + 1 if isinstance(kind, str) else kind
    return (OPEN, 0, k, x, y, min(x + w - 1, record.COLS - 1), min(y + h - 1, record.ROWS - 2))


class Real:
    def __init__(self, seed=1, name="real"):
        from deskstep import SteppedDesk
        self.d = SteppedDesk(f"{name}{seed}", cols=record.COLS, rows=record.ROWS, seed=seed, caret=True)
        self.now = self.d.step()

    def cells(self):
        return self.now

    def act(self, a):
        record.do(self.d, a)
        self.now = self.d.step()
        return self.now

    def windows(self):
        return self.d.do("get_state")["windows"]

    def close(self):
        self.d.close()


class Dreamt:
    def __init__(self, folder, heat=0., seed=0):
        folder = Path(folder)
        saved = torch.load(folder / "net.pt")
        self.chars = np.array(json.loads((folder / "vocab.json").read_text()), "u4")
        self.net = Dream(**saved["conf"]).eval()
        self.net.load_state_dict(saved["net"])
        self.heat, self.state, self.now = heat, None, None
        torch.manual_seed(seed)

    def begin(self, cells):
        """Start from a real screen. A character the net has no number for becomes number 0."""
        ch, ink, paper = cells
        order = np.argsort(self.chars)
        at = order[np.clip(np.searchsorted(self.chars[order], ch), 0, len(self.chars) - 1)]
        at[self.chars[at] != ch] = 0
        self.now = tuple(torch.from_numpy(np.ascontiguousarray(v).astype("i8"))[None] for v in (at, ink, paper))
        self.state, self.before = None, self.now

    def cells(self):
        ch, ink, paper = (v[0].numpy() for v in self.now)
        shown = self.chars[ch]
        return shown, ink.astype("u1"), paper.astype("u1")

    @torch.no_grad()
    def act(self, a, heat=None):
        out, self.state = self.net(*self.now, torch.tensor([a]), self.state, self.before)
        new = tuple(screen(out, self.heat if heat is None else heat))
        self.before, self.now = under(self.before, self.now, new), new
        return self.cells()


def text(cells):
    return "\n".join("".join(chr(c) if c else " " for c in row) for row in cells[0])


def differ(a, b):
    """How many cells are not the same in two screens."""
    return int(((a[0] != b[0]) | (a[1] != b[1]) | (a[2] != b[2])).sum())
