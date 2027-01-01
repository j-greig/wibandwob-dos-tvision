#!/usr/bin/env python3
"""Turn a picture made of cells into a desk of windows that make the same picture (docs/picture-desk.md).

    python3 tools/picture_desk.py face.npz --desk NAME              open it on a running desk
    python3 tools/picture_desk.py face.npz -o face.json             the list of windows, for open_windows path=
    python3 tools/picture_desk.py face.npz --png out.png            its picture, 2x, from that desk or from one of its own

FILE: a dream's .npz (ch, ink, paper: three grids) or a file of cells (desk_frame, open_cells).

    --most N        at most so many windows (48)
    --plain         one ink and one paper a window, as Turbo Vision's own: looser. Without it each cell keeps its colours and the picture is exact
    --frames        the larger windows get a frame and a title from what is written in them. The frame covers the cells under it
    --shadow S      0 (none), 1, or desk: on the bare desktop only
    --keep          do not close the windows that are open

It says how many windows it made and how much of the picture is the same, cell by cell. Needs numpy; --png needs numba and pillow too.
"""
import argparse
import json
import os
import re
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import deskipc  # noqa: E402

LEAST_W, LEAST_H = 4, 2


def read(path):
    """Three grids: character code, ink, paper."""
    if path.endswith(".npz"):
        z = np.load(path)
        ch, ink, paper = (np.array(z[k]).astype(int) for k in ("ch", "ink", "paper"))
    else:
        raw = open(path, "rb").read()
        w, h = struct.unpack("<ii", raw[:8])
        a = np.frombuffer(raw, np.dtype([("ch", "<u4"), ("ink", "u1"), ("paper", "u1"), ("none", "<u2")]), w * h, 8).reshape(h, w)
        ch, ink, paper = (a[k].astype(int) for k in ("ch", "ink", "paper"))
    return np.where((ch < 32) | (ch == 127) | (ch == 160), 32, ch), ink & 15, paper & 15


def best_box(gain):
    """The rectangle with the largest sum, at least LEAST_W by LEAST_H: (sum, x0, y0, x1, y1)."""
    h, w = gain.shape
    down = np.vstack([np.zeros((1, w), int), gain.cumsum(0)])
    top, bottom = np.triu_indices(h + 1, LEAST_H)
    bands = down[bottom] - down[top]                                     # every band of rows, summed down
    run = np.hstack([np.zeros((len(bands), 1), int), bands.cumsum(1)])
    low = np.minimum.accumulate(run[:, :-LEAST_W], 1)                    # the least sum to the left, far enough away
    wins = run[:, LEAST_W:] - low
    at = int(wins.argmax())
    band, k = divmod(at, wins.shape[1])
    x1 = k + LEAST_W
    return int(wins[band, k]), int(run[band, :k + 1].argmin()), int(top[band]), x1, int(bottom[band])


def common(a, otherwise=7):
    return int(np.bincount(a.ravel(), minlength=16).argmax()) if a.size else otherwise


def fit(ch, ink, paper, most=48, plain=False, frames=False):
    """(desk, windows), the back window first, each {x, y, w, h, colour, ink, text, ...} for open_windows.

    One window at a time: the rectangle of one paper that mends most cells and spoils fewest, over those before it."""
    h, w = paper.shape
    ground = common(paper)
    have = np.full((h, w), ground)
    boxes = []
    while len(boxes) < most:
        best = (0,)
        for p in np.unique(paper[paper != have]):
            box = best_box(np.where(paper == p, (have != p) * 1, (have == paper) * -1))
            if box[0] > best[0]:
                best = (*box, int(p))
        if best[0] < 3:
            break
        _, x0, y0, x1, y1, p = best
        have[y0:y1, x0:x1] = p
        boxes.append((x0, y0, x1, y1, p))
    # What is written on the bare desktop, or has its own paper there, needs a window too: one over all of it, behind the rest.
    owner = np.full((h, w), -1)
    for i, (x0, y0, x1, y1, _) in enumerate(boxes):
        owner[y0:y1, x0:x1] = i
    bare = owner < 0
    if (bare & ((ch != 32) | (paper != ground))).any():
        boxes.insert(0, (0, 0, w, h, ground))
        owner += 1
    windows = []
    for i, (x0, y0, x1, y1, p) in enumerate(boxes):
        here = (slice(y0, y1), slice(x0, x1))
        seen = owner[here] == i
        if not seen.any():
            continue                                                     # wholly behind others
        c, k, q = ch[here], ink[here], paper[here]
        # The cells of this paper share one ink in a plain window: the one most letters have.
        letters = seen & (c != 32)
        own = common(k[letters & (k != p)], 15 if p in (0, 1, 2, 4, 5, 6, 8) else 0)
        one = dict(x=x0, y=y0, w=x1 - x0, h=y1 - y0, colour=p, ink=own)
        frame = frames and i > 0 and one["w"] >= 12 and one["h"] >= 5
        text = np.where(seen, c, 32)
        if plain:
            text = np.where(seen & (q == p), c, 32)
        cut = (slice(1, -1), slice(1, -1)) if frame else (slice(None), slice(None))
        rows = lambda g: ["".join(map(chr, r)).rstrip() for r in g[cut]]  # noqa: E731
        one["text"] = rows(text)
        if not plain:
            digit = lambda g, o: np.where(seen & (g != o), np.array([ord(d) for d in "0123456789abcdef"])[g], ord("."))  # noqa: E731
            for name, g, o in (("inks", np.where(c == 32, own, k), own), ("papers", q, p)):
                r = [t.rstrip(".") for t in rows(digit(g, o))]
                if any(r):
                    one[name] = r
        if frame:
            words = re.findall(r"[A-Za-z][A-Za-z'.]{2,}", " ".join("".join(map(chr, r)) for r in c[:3]))
            one["title"] = max(words, key=len) if words else ""
        else:
            one["bare"] = 1
        windows.append(one)
    return dict(char=" ", fg=7, bg=ground), windows


def shown(path, like):
    """How much of the picture a desk_frame file shows: cells the same in all that can be seen, and papers the same."""
    got = read(path)
    h, w = like[0].shape
    got = [g[:h, :w] for g in got]
    if got[0].shape != like[0].shape:
        return None
    blank = (got[0] == 32) & (like[0] == 32)
    paper = got[2] == like[2]
    return float((paper & (blank | ((got[0] == like[0]) & (got[1] == like[1])))).mean()), float(paper.mean())


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("file")
    a.add_argument("-o", "--out")
    a.add_argument("--desk")
    a.add_argument("--png")
    a.add_argument("--most", type=int, default=48)
    a.add_argument("--plain", action="store_true")
    a.add_argument("--frames", action="store_true")
    a.add_argument("--shadow", default="0", choices=["0", "1", "desk"])
    a.add_argument("--keep", action="store_true")
    o = a.parse_args()
    if not (o.out or o.desk or o.png):
        a.error("say where it goes: --desk NAME, --png FILE or -o FILE")
    picture = read(o.file)
    desk, windows = fit(*picture, o.most, o.plain, o.frames)
    made = json.dumps(dict(desk=desk, shadow=o.shadow, windows=windows), ensure_ascii=False)
    print(f"{len(windows)} windows")
    if o.out:
        open(o.out, "w").write(made)
    h, w = picture[0].shape

    def show(call):
        """Opens it, gallery mode on so the desktop is the whole screen, and measures."""
        if not o.keep:
            call("close_all")
        call("desktop_gallery", on=1)
        call("chrome_set", part="front", show=0)
        call("chrome_set", part="kaomoji", text=" ")                     # it stands over the top right corner
        said = call("open_windows", list=made)
        answer = json.loads(said) if said.startswith("{") else dict(ok=False, trouble=said)
        if not answer["ok"]:
            sys.exit(f"the desk refused some of it: {answer['trouble']}")
        frame = f"/tmp/picture_desk.{os.getpid()}.cells"
        call("desk_frame", file=frame)
        same = shown(frame, picture)
        if o.png:
            sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "dream"))
            import still                                                 # the letters of the terminal films, 2x
            still.save([g.astype(t) for g, t in zip(read(frame), ("u4", "u1", "u1"))], o.png)
        os.remove(frame)
        print("the desk is smaller than the picture" if same is None else f"{same[0]:.1%} of the cells are the same, {same[1]:.1%} of the papers")

    if o.desk:
        sock = o.desk if "/" in o.desk else f"/tmp/wibwob_{o.desk}.sock"
        show(lambda cmd, **kv: deskipc.call(sock, cmd, timeout=20, **kv))
    elif o.png:
        from rexdesk import Desk
        with Desk(f"picture{os.getpid()}", cols=w, rows=h) as d:
            show(lambda cmd, **kv: deskipc.call(d.sock, cmd, timeout=20, **kv))


if __name__ == "__main__":
    main()
