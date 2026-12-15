"""The fire itself: an ASCII log fire for when no disk is playing, drawn the same way every time for a given t.

The classic fire spreads heat upwards from a hot bottom row with a little random cooling; the random numbers come
from a fixed seed and the frame number, so two visitors at the same moment see the same flames.
"""
from __future__ import annotations

import random

RAMP = " .,:;*ixX%#@"


def frames_cache():
    return {}


_CACHE: dict = {}


def flames(t: float, w: int = 80, h: int = 25, fps: int = 6, heat: float = 1.0) -> list[str]:
    """The fire at time t. heat 1.0 is a full fire; 0 is grey embers."""
    n = int(t * fps)
    key = (n, w, h, round(heat, 2))
    if key in _CACHE:
        return _CACHE[key]
    rng = random.Random(1992 + n)
    fh = h - 6
    field = [[0.0] * w for _ in range(fh)]
    for x in range(w):
        d = (x - w / 2) / (w / 5)
        logs = 2.718281828 ** (-d * d)
        field[-1][x] = heat * logs * (0.75 + 0.25 * rng.random())
    for _ in range(fh):
        for y in range(fh - 1):
            for x in range(w):
                below = field[y + 1][min(w - 1, max(0, x + rng.choice((-1, 0, 0, 1))))]
                field[y][x] = max(0.0, below - rng.random() * 0.11)
    rows = ["".join(RAMP[min(len(RAMP) - 1, int(v * (len(RAMP) - 1)))] for v in row) for row in field]
    logs = [" " * 16 + "(=======)" + "_" * 14 + "(=========)" + " " * 30,
            " " * 12 + "\\____" + "_" * 44 + "____/" + " " * 19]
    hearth = ["▀" * w]
    cat = "/ᐠ｡ﻌ｡ᐟ\\ zz" if heat > 0.2 else "/ᐠ - ﻌ - ᐟ\\"
    floor = [" " * 4 + cat]
    out = rows + [l[:w].ljust(w) for l in logs] + hearth + floor
    out = [r[:w] for r in out][:h]
    while len(out) < h:
        out.append("")
    if len(_CACHE) > 4000:
        _CACHE.clear()
    _CACHE[key] = out
    return out
