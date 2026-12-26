#!/usr/bin/env python3
"""Desks side by side, each with its own time, that fall in step (tools/deskwall.py). Needs numpy, numba, pillow."""
import sys
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parents[2] / "tools"), str(Path(__file__).resolve().parent)]
from deskwall import DeskWall  # noqa: E402


def main():
    with DeskWall(cols=3, w=60, h=20, name="walltest") as wall:
        ms = lambda: wall.each(lambda i, d: d.do("desk_clock")["ms"])
        start = ms()
        gone = lambda: [round(b - a) for a, b in zip(start, ms())]
        wall.behind(1, 600)
        assert gone() == [600, 0, 600], gone()
        for _ in range(5):
            ch, _, _ = wall.step(rates=[1, 1, 0])
        assert ch.shape == (20, 180)
        a, b, c = gone()
        assert a == 800 and b == 200 and 599 <= c <= 601, gone()
        wall.agree(over=400)
        for _ in range(10):
            wall.step()
        assert max(gone()) - min(gone()) <= 2, gone()
    print("desk wall: ok")


if __name__ == "__main__":
    main()
