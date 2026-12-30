#!/usr/bin/env python3
"""film_loose.py: a window goes round, words follow a line, and every mark of a flock comes home.  python3 tests/test_film_loose.py"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import numpy as np

from film_loose import Flock, outline, rope, shell

hard, soft = shell(40, 25, 12, 6, 0), shell(40, 25, 12, 6, 1)
assert hard[20, 29] and not soft[20, 29] and hard.sum() > soft.sum() > 100, "a window has corners, a cell has none"
assert {c for *_, c in outline(hard, 0)} == set("╔╗╚╝═║"), "a hard edge is box lines"
assert not {c for *_, c in outline(soft, 1)} & set("╔╗╚╝═║"), "a soft edge is not"
assert "".join(c for *_, c in rope([(0, 0), (5, 0)], "File  ")) == "File  ", "one letter to a cell"

n, frames = 60, 400
homes = np.array([(4 + 2 * (i % 30), 5 + 2 * (i // 30)) for i in range(n)])
to = homes[np.random.default_rng(0).permutation(n)]
f = Flock(homes, frames, np.full(n, 10), np.full(n, 200), to, lambda t: (40, 15), stir=.05)
assert (f.xy[9] == homes).all() and f.up[100].all(), "still until it leaves, and then all of it is up"
assert np.isfinite(f.xy).all() and np.abs(f.xy[-1] - to).max() < 1e-3 and not f.up[-1].any(), "every mark lands where it was told"
again = Flock(homes, frames, np.full(n, 10), np.full(n, 200), to, lambda t: (40, 15), stir=.05)
assert (again.xy == f.xy).all(), "the same every time"
print("film_loose: ok")
