#!/usr/bin/env python3
"""A wide desk shows what another program drew, and gives back every cell of it (docs/wide-desk.md)."""
import os
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
from widefilm import Pane, WideDesk  # noqa: E402


def picture(w, h, letter):
    ink = np.tile(np.arange(w) % 15 + 1, (h, 1)).astype("u1")
    return np.full((h, w), ord(letter), "u4"), ink, np.zeros((h, w), "u1")


def main():
    desk = WideDesk(f"wide{os.getpid()}", os.environ.get("WWDOS_BIN", ROOT / "build-glitch/app/wwdos"))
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
    finally:
        desk.close()
    print("wide desk: ok")


if __name__ == "__main__":
    main()
