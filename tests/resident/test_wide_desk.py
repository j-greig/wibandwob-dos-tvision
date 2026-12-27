#!/usr/bin/env python3
"""A wide desk shows what another program drew, and gives back every cell of it (docs/wide-desk.md)."""
import os
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
from cells_paint import EGA  # noqa: E402
from widefilm import Pane, WideDesk  # noqa: E402


def picture(w, h, letter):
    ink = np.tile(np.arange(w) % 15 + 1, (h, 1)).astype("u1")
    return np.full((h, w), ord(letter), "u4"), ink, np.zeros((h, w), "u1")


def main():
    desk = WideDesk(f"wide{os.getpid()}", os.environ.get("WWDOS_BIN", ROOT / "build/app/wwdos"))
    try:
        a, b = picture(60, 20, "a"), picture(30, 10, "b")
        desk.show({"a": Pane(10, 5, a, "one", "brown"), "b": Pane(20, 8, b, "two", "blue")})
        ch, ink, paper = desk.frame()
        assert ch.shape == (90, 320), ch.shape
        # a window at desk x,y has its picture one cell in, and the desk starts under the menu bar
        assert (ch[10:19, 21:51] == ord("b")).all() and (ink[10:19, 21:51] == b[1][:9]).all(), "the front window"
        assert (ch[7:9, 11:71] == ord("a")).all(), "the window behind"
        frame = paper[6, 12]
        assert frame == 6, f"a brown frame, not {frame}"

        c = picture(40, 12, "c")
        desk.show({"b": Pane(20, 8, None, "two", "blue"), "a": Pane(200, 60, c, "one", "blue")})
        ch, _, paper = desk.frame()
        assert (ch[62:74, 201:241] == ord("c")).all(), "moved, resized and drawn again"
        assert not (ch[1:89] == ord("a")).any(), "nothing left behind"
        desk.show({"a": Pane(200, 60, None, "one", "blue")})
        assert not (desk.frame()[0][8:20, 20:52] == ord("b")).any(), "closed"

        desk.ground(picture(320, 88, "g"))
        ch, ink, _ = desk.frame()
        assert (ch[1:60] == ord("g")).all() and ink[5, 7] == 8, "the bare desktop shows the file"
        assert (ch[62:74, 201:241] == ord("c")).all(), "behind the windows"
        assert desk.deep is None, "sixteen colours need no table"

        table = np.zeros((256, 3), "u1")
        table[:16] = EGA
        table[16:, 0], table[16:, 1], table[16:, 2] = np.arange(16, 256), 77, 200
        n = (16 + np.arange(40 * 12) % 240).reshape(12, 40).astype("u1")
        desk.show({"a": Pane(200, 60, (c[0], n, n[::-1], table), "one", "blue")})
        ch, _, _ = desk.frame()
        assert desk.deep, "more than sixteen"
        ink, paper, colours = desk.deep
        assert (colours[ink[62:74, 201:241]] == table[n]).all() and (colours[paper[62:74, 201:241]] == table[n[::-1]]).all(), "every colour comes back"
        assert (ch[62:74, 201:241] == ord("c")).all(), "and every letter"
        desk.show({"a": Pane(200, 60, c, "one", "blue")})
        desk.ground((*[np.full((88, 320), v, t) for v, t in ((ord("g"), "u4"), (200, "u1"), (0, "u1"))], table))
        desk.frame()
        assert (desk.deep[2][desk.deep[0][5, 7]] == table[200]).all(), "the bare desktop too"
        desk.ground(picture(320, 88, "g"))
        desk.frame()
        assert desk.deep is None, "and back to sixteen"
    finally:
        desk.close()
    print("wide desk: ok")


if __name__ == "__main__":
    main()
