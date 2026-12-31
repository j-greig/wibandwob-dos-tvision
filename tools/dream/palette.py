#!/usr/bin/env python3
"""How a screen uses the sixteen colours, counted cell by cell: for dreams, and for the desk that is to look like them.

    python3 tools/dream/palette.py measure OUT.json DREAM.npz ...      each screen, and all of them together
    python3 tools/dream/palette.py desk OUT_FOLDER [--nights a,b] [--seeds 1,2] [--plain]     the same desk of windows in each night, as npz
    python3 tools/dream/palette.py match OUT_FOLDER DREAM.npz ...      each dream's colours on that desk: how near do they come?
    python3 tools/dream/palette.py engine DREAM.npz ...                can open_tui show these screens, every cell right?

Screens are .npz of ch, ink, paper (rows x 80), as tools/dream/still.py keeps them. What each number means: METHOD.
"""
import argparse
import collections
import json
import sys
import tempfile
from pathlib import Path

import numpy as np

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parent.parent)]

NAMES = ["black", "blue", "green", "teal", "red", "purple", "brown", "grey", "dark grey", "periwinkle", "bright green", "bright cyan",
         "salmon", "hot pink", "yellow", "white"]
CALM, BRIGHT = {0, 1, 7, 8, 15}, {9, 10, 11, 12, 13, 14}
LIGHT = [0, .029, .287, .316, .086, .115, .151, .402, .091, .147, .752, .797, .264, .320, .930, 1]       # app/readable.h
KINDS = ["blank", "word", "line", "shade", "mark"]
METHOD = {
    "paper": "percent of cells with this paper",
    "seen": "percent of dots on the glass: paper and ink, by how much of its cell each letter covers",
    "calm/bright/deep": "percent of cells whose paper is black, blue, grey, dark grey, white / 9 to 14 / green, teal, red, purple, brown",
    "colours_80": "how many papers it takes to cover 80 percent of the screen",
    "pieces": "areas of one paper joined by their sides: how many of 40 cells or more, the percent of the screen in them, the largest, and crumbs under 6 cells",
    "edges": "length in cells of the border between two papers",
    "ink_on": "for each paper, percent of inks by kind of character: word, line (frames), shade (block letters), mark (repeated texture)",
    "low": "percent of cells with a character whose contrast with its paper is under 2.2",
    "loose": "of the upright frame pieces that stand between two cells, percent with the same paper on both sides: 0 is colour that keeps to its window",
    "frame_own": "percent of frame cells whose paper is neither that of the cell before nor of the cell after, across the frame: a frame painted as a band",
    "bands": "the papers of those painted frames, percent",
    "recipe": "what to give the desk's `dream` command for the same colours on ordinary windows (docs/dream.md); in_words is that command",
    "texture": "percent of cells in a repeated texture (the same mark three times, side by side or one apart), and its commonest marks, ink on paper",
    "ink_changes": "times per 100 frame cells that a line changes ink on its way",
    "ground": "the paper that has most of the two outermost columns and the rows under the menu and over the status line",
    "bars": "menu row and status row: commonest ink on paper",
}


def cover():
    """How much of its cell each character fills, from the letters the films are drawn with."""
    from still import _mask
    seen = {}
    return lambda c: seen.setdefault(c, float(_mask(c).mean()))


def kind_of(c, texture):
    if c in (0, 32):
        return 0
    if texture:
        return 4
    if 0x2500 <= c < 0x2580:
        return 2
    return 3 if 0x2580 <= c < 0x25A0 else 1


def pieces(paper):
    h, w = paper.shape
    seen, out = np.zeros((h, w), bool), []
    for y in range(h):
        for x in range(w):
            if seen[y, x]:
                continue
            todo, n, seen[y, x] = [(y, x)], 0, True
            while todo:
                a, b = todo.pop()
                n += 1
                for u, v in ((a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)):
                    if 0 <= u < h and 0 <= v < w and not seen[u, v] and paper[u, v] == paper[y, x]:
                        seen[u, v] = True
                        todo.append((u, v))
            out.append((n, int(paper[y, x])))
    return sorted(out, reverse=True)


def textured(ch):
    """Marks that repeat along a row: three alike, side by side or with one cell between. Lines of a frame are not texture, nor are words."""
    h, w = ch.shape
    out = np.zeros((h, w), bool)
    frame = np.isin(ch, [ord(c) for c in "─│═║┌┐└┘╔╗╚╝╭╮╰╯━┃"])
    letter = np.array([[chr(max(32, int(c))).isalnum() for c in row] for row in ch])
    full = np.isin(ch, [ord("█"), 32, 0])
    ok = ~(frame | letter | full)
    for gap in (1, 2):
        same = ok[:, :-2 * gap] & (ch[:, :-2 * gap] == ch[:, gap:-gap]) & (ch[:, gap:-gap] == ch[:, 2 * gap:])
        for k in range(3):
            out[:, k * gap:w - (2 - k) * gap] |= same
    return out


def share(counter, total=None, least=.05):
    total = total or sum(counter.values()) or 1
    return {k: round(100 * n / total, 1) for k, n in counter.most_common() if 100 * n / total >= least}


def pair(a, b):
    return f"{a}-{b}" if a <= b else f"{b}-{a}"


def count(cells, fill):
    """The bare counts of one screen, which add up over many."""
    ch, ink, paper = (np.asarray(a).astype(int) for a in cells)
    h, w = ch.shape
    # A full block is a cell of its ink's colour: that is the paper one sees.
    solid = ch == ord("█")
    paper = np.where(solid, ink, paper)
    ch = np.where(solid, 32, ch)
    tex = textured(ch)
    c = collections.defaultdict(collections.Counter)
    n = collections.Counter(cells=h * w)
    for y in range(h):
        for x in range(w):
            p, i, k = int(paper[y, x]), int(ink[y, x]), kind_of(int(ch[y, x]), tex[y, x])
            c["paper"][p] += 1
            part = 0 if k == 0 else fill(int(ch[y, x]))
            c["seen"][p] += 1 - part
            c["seen"][i] += part
            if k:
                c[f"ink:{KINDS[k]}:{p}"][i] += 1
                n["written"] += 1
                a, b = LIGHT[i] + .05, LIGHT[p] + .05
                n["low"] += max(a, b) / min(a, b) < 2.2
            if k == 4:
                n["texture"] += 1
                c["marks"][f"{chr(ch[y, x])} {i} on {p}"] += 1
            if x + 1 < w and p != paper[y, x + 1]:
                c["edges"][pair(p, int(paper[y, x + 1]))] += 1
            if y + 1 < h and p != paper[y + 1, x]:
                c["edges"][pair(p, int(paper[y + 1, x]))] += 1
            if 0 < y < h - 1 and chr(ch[y, x]) in "│║┃" and 0 < x < w - 1:
                n["upright"] += 1
                n["leak"] += paper[y, x - 1] == paper[y, x + 1]
                own = p != paper[y, x - 1] and p != paper[y, x + 1]
                n["band"] += own
                c["bands"][p] += own
                if chr(ch[y + 1, x]) in "│║┃":
                    n["on"] += 1
                    n["changes"] += i != ink[y + 1, x]
            if 1 < y < h - 2 and chr(ch[y, x]) in "─═━":
                n["flat"] += 1
                n["leak_flat"] += paper[y - 1, x] == paper[y + 1, x]
                own = p != paper[y - 1, x] and p != paper[y + 1, x]
                n["band_flat"] += own
                c["bands"][p] += own
                if x + 1 < w and chr(ch[y, x + 1]) in "─═━":
                    n["on"] += 1
                    n["changes"] += i != ink[y, x + 1]
    for y in range(1, h - 1):
        for x in (range(w) if y in (1, h - 2) else (0, 1, w - 2, w - 1)):
            c["ground"][int(paper[y, x])] += 1
    for name, y in (("menu", 0), ("status", h - 1)):
        for x in range(w):
            if ch[y, x] not in (0, 32):
                c[name][f"{ink[y, x]} on {paper[y, x]}"] += 1
    c["pieces"] = pieces(paper)
    return n, c


def tell(n, c, screens=1):
    total = n["cells"]
    big = [(k, p) for k, p in c["pieces"] if k >= 40]
    papers = c["paper"].most_common()
    need = run = 0
    for _, k in papers:
        need, run = need + 1, run + k
        if run >= .8 * total:
            break
    group = lambda s: round(100 * sum(k for p, k in papers if p in s) / total, 1)
    rate = lambda a, b: round(100 * n[a] / n[b], 1) if n[b] else None
    inks = {}
    for p, _ in papers:
        one = {k: share(c[f"ink:{k}:{p}"], least=4) for k in KINDS[1:] if sum(c[f"ink:{k}:{p}"].values()) >= 10 * screens ** .5}
        if one:
            inks[str(p)] = one
    calm, bright = group(CALM), group(BRIGHT)
    return {
        "calm": calm, "bright": bright, "deep": round(100 - calm - bright, 1),
        "paper": share(c["paper"]), "seen": share(c["seen"]), "ground": share(c["ground"], least=5), "colours_80": need,
        "pieces": {"big": round(len(big) / screens, 1), "in_big": round(100 * sum(k for k, _ in big) / total, 1),
                   "largest": [max((k for k, _ in big), default=0), max(big, default=(0, 0))[1]], "crumbs": round(sum(k < 6 for k, _ in c["pieces"]) / screens, 1)},
        "edges": dict(collections.Counter({k: round(v / screens, 1) for k, v in c["edges"].items()}).most_common(20)),
        "ink_on": inks, "low": rate("low", "written"), "written": rate("written", "cells"),
        "loose": rate("leak", "upright"), "loose_flat": rate("leak_flat", "flat"),
        "frame_own": round(100 * (n["band"] + n["band_flat"]) / max(1, n["upright"] + n["flat"]), 1), "ink_changes": rate("changes", "on"),
        "bands": share(c["bands"], least=5), "texture": rate("texture", "cells"), "marks": share(c["marks"], least=2),
        "bars": {k: dict(list(share(c[k]).items())[:2]) for k in ("menu", "status")},
    }


def weighted(shares, most):
    """Colours as a list where one named twice comes up twice as often."""
    total = sum(shares.values()) or 1
    return [p for p, v in sorted(shares.items(), key=lambda t: -t[1]) for _ in range(round(most * v / total))]


def recipe(told):
    """The same colours for a desk of ordinary windows. The bare desk takes the ground, the windows what is left of the papers."""
    num = lambda d: {int(k): v for k, v in d.items()}
    paper, ground = num(told["paper"]), num(told["ground"])
    floor = weighted(ground, 4) or [max(paper, key=paper.get)]
    if len(set(floor)) == 1:
        floor = floor + [max((p for p in paper if p != floor[0]), key=paper.get, default=floor[0])]
    rest = {p: v * (.45 if p == floor[0] else 1) for p, v in paper.items()}
    pieces_ = weighted(rest, 12)
    bars = [p for p in num(told["bands"]) if p not in floor[:1]][:4] or [p for p in paper if p not in pieces_][:3] or pieces_[-1:]
    marks, seen = [], set()
    for k in told["marks"]:                                     # "■ 5 on 14", the commonest first; one for each paper
        mark, ink, _, p = k.rsplit(" ", 3)
        if p not in seen and mark != "," and ink != p:
            seen.add(p)
            marks.append(f"{p}:{ink}:{mark}")
    return {"ground": ",".join(map(str, floor)), "pieces": ",".join(map(str, pieces_)), "bars": ",".join(map(str, bars)), "marks": ",".join(marks), "loud": 0}


def far(a, b):
    """How far two screens' papers are apart: 0 the same amounts, 100 no colour in common."""
    a, b = a["paper"], b["paper"]
    return round(sum(abs(a.get(k, 0) - b.get(k, 0)) for k in {*a, *b}) / 2, 1)


def together(counts):
    n, c = collections.Counter(), collections.defaultdict(collections.Counter)
    every = []
    for a, b in counts:
        n.update(a)
        for k, v in b.items():
            every.extend(v) if k == "pieces" else c[k].update(v)
    c["pieces"] = every
    return n, c


def load(path):
    z = np.load(path)
    return z["ch"], z["ink"], z["paper"]


def measure(paths):
    fill = cover()
    counts = {Path(p).stem: count(load(p), fill) for p in paths}
    each = {k: tell(*v) for k, v in counts.items()}
    for v in each.values():
        v["recipe"] = recipe(v)
        v["recipe"]["in_words"] = "dream " + " ".join(f"{k}={x}" for k, x in v["recipe"].items() if x != "")
    return {"all": tell(*together(counts.values()), len(counts)), "each": each}


NIGHTS = "pamp gake tripod ribs pudding wobble kettle orchard clerk lagoon ledger office asleep limes shelves upside cards alert shift kiosk".split()
DESK = [("text_editor", 2, 3, 40, 14), ("gallery", 45, 2, 32, 16), ("life", 6, 20, 30, 12), ("notebook", 30, 15, 40, 15), ("gradient", 40, 33, 34, 12),
        ("text_editor", 3, 34, 32, 12)]
WORDS = "the harbour is the wrong way round today\nand nobody has told the boats\n\nmilk\nstring\none small comma\n"


def desk(out, nights, seeds, plain=False, own=None):
    """One ordinary desk of six windows, 80 x 50, in each night and seed. own: {name: recipe}, dreams of one's own."""
    from deskstep import SteppedDesk
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    made = []
    with SteppedDesk("palette", cols=80, rows=50, seed=7, theme=("light", "monochrome")) as d:
        d.do("desktop_texture", char="░")
        for i, (kind, x, y, w, h) in enumerate(DESK):
            d.do("create_window", type=kind, x=x, y=y, w=w, h=h)
            if kind == "text_editor":
                d.do("send_text", id=f"w{i + 1}", content=WORDS)
        for _ in range(5):
            d.step()
        todo = [("plain", None, 0)] if plain else []
        for name, night, seed in todo + [(f"{n}-{s}", n, s) for n in [*nights, *(own or {})] for s in seeds]:
            if own and night in own:
                d.do("dream", action="on", seed=seed, drift=0, **{k: v for k, v in own[night].items() if k != "in_words" and v != ""})
            elif night:
                d.do("dream", action="on", night=night, seed=seed, drift=0)
            d.step()
            cells = d.step()
            np.savez_compressed(out / f"{name}.npz", ch=cells[0], ink=cells[1], paper=cells[2])
            made.append(out / f"{name}.npz")
    return made


def tui(cells, folder):
    """A screen as the folder open_tui reads."""
    ch, ink, paper = cells
    Path(folder).mkdir(parents=True, exist_ok=True)
    Path(folder, "tui.txt").write_text("".join("".join(chr(max(32, int(c))) for c in row) + "\n" for row in ch))
    for name, a in (("fg", ink), ("bg", paper)):
        Path(folder, f"tui.{name}").write_text("".join("".join(f"{int(v):x}" for v in row) + "\n" for row in a))


def engine(paths):
    from deskstep import SteppedDesk
    bad = 0
    with tempfile.TemporaryDirectory() as tmp, SteppedDesk("engine", cols=82, rows=54) as d:
        for p in paths:
            want = [np.asarray(a).astype(int) for a in load(p)]
            tui(want, Path(tmp, Path(p).stem))
            d.do("open_tui", path=Path(tmp, Path(p).stem), x=0, y=0)
            d.step()
            got = [np.asarray(a).astype(int)[2:2 + want[0].shape[0], 1:81] for a in d.step()]
            want[0], got[0] = np.maximum(want[0], 32), np.maximum(got[0], 32)
            wrong = (want[0] != got[0]) | (want[2] != got[2]) | ((want[1] != got[1]) & (want[0] != 32))
            hidden = ((want[0] == 32) | (want[1] == want[2])) & ((got[0] == 32) | (got[1] == got[2]))      # ink on its own colour is a bare cell
            wrong &= ~(hidden & (want[2] == got[2]))
            bad += bool(wrong.any())
            what = collections.Counter(f"{chr(want[0][y, x])}→{chr(got[0][y, x])}" if want[0][y, x] != got[0][y, x] else "colour" for y, x in zip(*np.nonzero(wrong)))
            print(f"{Path(p).stem:32} {int(wrong.sum()):5} of {wrong.size} cells wrong  {dict(what.most_common(6)) or ''}")
            d.do("close_all")
    print("ok" if not bad else f"{bad} of {len(paths)} screens are not exact")
    return bool(bad)


def match(out, paths, seeds):
    """Each dream's recipe on the ordinary desk: how near its colours come, beside the nearest of the ready-made nights."""
    fill, tops = cover(), measure(paths)["each"]
    made = desk(out, NIGHTS, seeds, own={k: v["recipe"] for k, v in tops.items()})
    counts = collections.defaultdict(list)
    for p in made:
        counts[p.stem.rsplit("-", 1)[0]].append(count(load(p), fill))
    seen = {k: tell(*together(v), len(v)) for k, v in counts.items()}
    rows = {}
    for k, v in tops.items():
        near = sorted((far(v, seen[n]), n) for n in NIGHTS)
        rows[k] = {"recipe": far(v, seen[k]), "nearest_night": near[0][1], "night": near[0][0], "texture": [v["texture"], seen[k]["texture"]], "low": [v["low"], seen[k]["low"]]}
        print(f"{k:28} its recipe {rows[k]['recipe']:5}   nearest night {near[0][0]:5} {near[0][1]}")
    mean = lambda w: round(sum(r[w] for r in rows.values()) / len(rows), 1)
    print(f"mean: recipe {mean('recipe')}, nearest night {mean('night')}")
    Path(out, "match.json").write_text(json.dumps({"mean": {"recipe": mean("recipe"), "night": mean("night")}, "each": rows}, indent=1) + "\n")


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = a.add_subparsers(dest="what", required=True)
    m = s.add_parser("measure"); m.add_argument("out"); m.add_argument("screens", nargs="+")
    k = s.add_parser("desk"); k.add_argument("out"); k.add_argument("--nights", default=",".join(NIGHTS)); k.add_argument("--seeds", default="1,2"); k.add_argument("--plain", action="store_true")
    e = s.add_parser("engine"); e.add_argument("screens", nargs="+")
    t = s.add_parser("match"); t.add_argument("out"); t.add_argument("screens", nargs="+"); t.add_argument("--seeds", default="1,2,3")
    o = a.parse_args()
    if o.what == "measure":
        Path(o.out).write_text(json.dumps({"method": METHOD, **measure(o.screens)}, ensure_ascii=False, indent=1) + "\n")
    elif o.what == "desk":
        print(*desk(o.out, o.nights.split(","), [int(v) for v in o.seeds.split(",")], o.plain), sep="\n")
    elif o.what == "match":
        match(o.out, o.screens, [int(v) for v in o.seeds.split(",")])
    else:
        return engine(o.screens)


if __name__ == "__main__":
    sys.exit(main())
