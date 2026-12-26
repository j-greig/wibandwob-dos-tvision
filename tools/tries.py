#!/usr/bin/env python3
"""Many small tries of an idea at once, each on a desk of its own, laid side by side to choose from (docs/tries.md).

    # ideas.py
    from tries import a_try

    @a_try
    def leaning(d, r):                                       # d: a real desk. r: what chance decides
        n = r.whole("windows", 3, 12)
        kind = r.pick("kind", ["torus", "cube", "life"])
        ids = [d.open(kind, x=2 + i * 4, y=2 + i * 2, w=30, h=14) for i in range(n)]
        for t in d.frames(4):                                # four seconds; one picture a turn
            for i, id in enumerate(ids):
                d.move(id, 2 + i * 4 + 6 * r.wave(t, i), 2 + i * 2)

    tools/tries.py run ideas.py --each 12                    # 12 of each: out/sheet-1.png, out/wall.mp4, out/tries.json
    tools/tries.py run ideas.py --like out:3,7 --out out2    # children of 3 and 7: their choices mixed, some new
    tools/tries.py film out 3 --cell 24                      # one of them at full size, from the pictures it kept
    tools/tries.py kinds                                     # every kind of window d.open knows

Give several files: one that does not load is reported and the others run.
"""
import argparse
import base64
import json
import math
import multiprocessing as mp
import os
import random
import re
import shutil
import signal
import subprocess
import sys
import time
import traceback
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.modules.setdefault("tries", sys.modules[__name__])     # an ideas file imports this one, not a second copy
import deskipc  # noqa: E402
from cells_paint import Painter, read_cells  # noqa: E402
from widefilm import BATCH, WideDesk  # noqa: E402

FPS = 12
TRIES = {}


def a_try(f=None, **desk):
    """Marks a function as a try. cols=, rows=, texture=, ground= change its desk (80 x 50, plain blue)."""
    def mark(f):
        TRIES[f.__name__] = (f, desk)
        return f
    return mark(f) if f else mark


class Chance:
    """Every choice has a name, so a sheet can say what differs and two good tries can have children."""

    def __init__(self, seed, fixed=None):
        self.rnd, self.fixed, self.chose = random.Random(seed), fixed or {}, {}

    def _take(self, name, make):
        if name not in self.chose:
            v = make()                           # drawn even when it is fixed, so the other choices stay the same
            self.chose[name] = self.fixed.get(name, v)
        return self.chose[name]

    def pick(self, name, options):
        return self._take(name, lambda: self.rnd.choice(list(options)))

    def whole(self, name, low, high):
        return self._take(name, lambda: self.rnd.randint(low, high))

    def num(self, name, low, high):
        return self._take(name, lambda: round(self.rnd.uniform(low, high), 2))

    @staticmethod
    def wave(t, i=0, every=2.0, apart=.12):
        return math.sin(2 * math.pi * (t / every - i * apart))


class TryDesk(WideDesk):
    """widefilm.WideDesk (show, do, frame), with a clock and the pictures it kept."""

    def __init__(self, name, binary, cols=80, rows=50, seed=1, **kw):
        super().__init__(name, binary, cols=cols, rows=rows, env={"WWDOS_RATE": "0", "WWDOS_SEED": str(seed)}, **kw)
        self.kept, self.waiting = [], []
        self.steps = not self.desk.ipc("desk_clock", wall="2026-12-26T12:00").startswith("err")      # docs/desk-clock.md

    def open(self, kind, **kv):
        """A window of any kind (tries.py kinds); gives its id."""
        return self.desk.j("create_window", type=kind, **kv)["id"]

    def later(self, cmd, **kv):
        """Like do, for a command whose answer nobody needs: all of a turn's go to the desk in one message."""
        self.waiting.append(deskipc.line(cmd, **kv))

    def move(self, id, x, y, w=None, h=None):
        if w:
            self.later("resize_window", id=id, width=round(w), height=round(h))
        self.later("move_window", id=id, x=round(x), y=round(y))

    def _send(self):
        lines, self.waiting = self.waiting, []
        for i in range(0, len(lines), BATCH):
            r = self.do("batch", lines="base64:" + base64.b64encode("\n".join(lines[i:i + BATCH]).encode()).decode())
            if "err " in r or '"error' in r:
                raise RuntimeError(r[:300])

    def frames(self, seconds, fps=FPS):
        """Gives the time of each picture, and keeps the picture when the turn is over."""
        t0 = time.time()
        for n in range(round(seconds * fps)):
            yield n / fps
            if self.steps:
                self.later("desk_step", ms=round((n + 1) * 1000 / fps) - round(n * 1000 / fps), file=f"{self.dir}/desk")
                self._send()
                self.kept.append(read_cells(f"{self.dir}/desk"))
            else:                                # a desk with no clock of its own goes at the speed of the wall's
                self._send()
                time.sleep(max(0, t0 + (n + 1) / fps - time.time()))
                self.kept.append(self.frame())


def looks(kept):
    """What can be told without eyes: is there anything there, and does it move?"""
    ch, ink, paper = (np.stack([k[i] for k in kept]) for i in range(3))
    body = slice(1, -1)
    ground = np.bincount(paper[:, body].ravel(), minlength=16).argmax()
    full = float(((ch[:, body] != 32) & (ch[:, body] != 0) | (paper[:, body] != ground)).mean())
    a = ch[:, body]
    moved = float(((a[1:] != a[:-1]) | (ink[1:, body] != ink[:-1, body]) | (paper[1:, body] != paper[:-1, body])).mean()) if len(a) > 1 else 0.
    return {"full": round(full, 3), "moved": round(moved, 4)}


def _one(job):
    n, path, name, seed, fixed, out, binary, limit = job
    r, t0, d = Chance(seed, fixed), time.time(), None
    got = {"n": n, "file": path, "name": name, "seed": seed}

    def late(*_):
        raise TimeoutError(f"took more than {limit} s")
    signal.signal(signal.SIGALRM, late)
    signal.alarm(limit)
    try:
        _load(path)
        f, desk = TRIES[name]
        d = TryDesk(f"try{os.getpid()}-{n}", binary, **{"seed": seed, **desk})
        f(d, r)
        if not d.kept:
            d.kept.append(d.frame())
        got.update(looks(d.kept))
    except BaseException as e:                   # one bad try never stops the others
        where = [x for x in traceback.extract_tb(e.__traceback__) if x.filename == path]
        got["error"] = f"{type(e).__name__}: {e}"[:300] + (f" (line {where[-1].lineno})" if where else "")
    finally:
        signal.alarm(0)
        if d:
            try:
                if d.kept:
                    ch, ink, paper = (np.stack([k[i] for k in d.kept]) for i in range(3))
                    np.savez_compressed(f"{out}/{n:03}.npz", ch=ch, ink=ink, paper=paper)
            finally:
                d.close()
                shutil.rmtree(d.desk.home, ignore_errors=True)
    return {**got, "chose": r.chose, "s": round(time.time() - t0, 2)}


def _load(path):
    if path in _load.done:
        return
    before = set(TRIES)
    env = {"__name__": Path(path).stem, "__file__": path}
    sys.path.insert(0, str(Path(path).parent))
    exec(compile(Path(path).read_text(), path, "exec"), env)
    _load.done[path] = [k for k in TRIES if k not in before]


_load.done = {}


def child(a, b, rnd, new=.25):
    """Choices from either parent; some left open, so chance decides them again."""
    return {k: rnd.choice([p for p in (a, b) if k in p])[k] for k in {**a, **b} if rnd.random() > new}


def plan(files, each, only, like, seed):
    jobs = []
    if like:
        folder, _, nums = like.partition(":")
        old = {t["n"]: t for t in json.loads(Path(folder, "tries.json").read_text())}
        parents = [old[int(i)] for i in nums.split(",")]
        rnd = random.Random(f"{like}{seed}")
        for name in dict.fromkeys(p["name"] for p in parents):      # a try can only have children with its own kind
            own = [p for p in parents if p["name"] == name]
            for i in range(each):
                a, b = rnd.choice(own), rnd.choice(own)
                jobs.append((a["file"], name, rnd.randrange(10 ** 6), child(a["chose"], b["chose"], rnd)))
        return jobs
    for path in files:
        path = str(Path(path).resolve())
        try:
            _load(path)
        except Exception as e:
            print(f"did not load {path}: {type(e).__name__}: {e}")
            continue
        jobs += [(path, name, seed + i, {}) for name in _load.done[path] if not only or name in only for i in range(each)]
    return jobs


def notes(done, out):
    """Marks what is not worth looking at."""
    seen = []
    for t in done:
        t["note"] = "error" if "error" in t else "empty" if t["full"] < .01 else "still" if t["moved"] < .0002 else ""
        p = Path(out, f"{t['n']:03}.npz")
        if t["note"] in ("error", "empty") or not p.exists():
            continue
        with np.load(p) as z:
            few = z["ch"][[0, len(z["ch"]) // 2, -1]], z["paper"][[0, len(z["ch"]) // 2, -1]]
        for n, other in seen:
            if other[0].shape == few[0].shape and ((other[0] == few[0]) & (other[1] == few[1])).mean() > .985:
                t["note"] = t["note"] or f"like {n}"
                break
        else:
            seen.append((t["n"], few))


def _words(t, wide, lines=2):
    """A try's name and choices, as cells: the sheet and the wall are one large desk, painted in one go."""
    ch, ink = np.full((lines, wide), 32, np.uint32), np.full((lines, wide), 7, np.uint8)
    said = [f" {t['n']} {t['name']}" + (f"  [{t['note']}]" if t["note"] else ""), " " + (t.get("error") or " ".join(f"{k}={v}" for k, v in t["chose"].items()))]
    for y, line in enumerate(said):
        line = np.array([ord(c) for c in line[:wide]], np.uint32)
        ch[y, :len(line)] = line
    ink[0] = 12 if t["note"] else 14
    return ch, ink, np.zeros((lines, wide), np.uint8)


def _kept(out, t):
    p = Path(out, f"{t['n']:03}.npz")
    if not p.exists():
        return None
    with np.load(p) as z:
        return z["ch"], z["ink"], z["paper"]


class _Board:
    """One large desk with places for smaller pictures."""

    def __init__(self, places, across, w, h, gap=1):
        self.across, self.w, self.h = across, w + gap, h + gap
        size = -(-places // across) * self.h, across * self.w
        self.cells = np.full(size, 32, np.uint32), np.full(size, 7, np.uint8), np.zeros(size, np.uint8)

    def put(self, i, cells, dx=0, dy=0):
        y, x = i // self.across * self.h + dy, i % self.across * self.w + dx
        for full, part in zip(self.cells, cells):
            full[y:y + part.shape[0], x:x + part.shape[1]] = part


def _page(job):
    from PIL import Image
    path, tries, out, stills = job
    some = [(t, _kept(out, t)) for t in tries]
    h, w = np.max([k[0].shape[1:] for _, k in some if k] or [(4, 80)], 0) + (0, 1)
    b = _Board(len(some), 2, w * stills, h + 2)
    for i, (t, k) in enumerate(some):
        b.put(i, _words(t, w * stills))
        for s in range(stills if k else 0):
            b.put(i, [a[round(s * (len(a) - 1) / max(1, stills - 1))] for a in k], s * w, 2)
    p = Painter().rgb(*b.cells, cell=8).astype(np.uint16)
    Image.fromarray((p[::2, ::2] + p[1::2, ::2] + p[::2, 1::2] + p[1::2, 1::2] + 2 >> 2).astype(np.uint8)).save(path)
    return path


def sheets(done, out, stills=3, page=10):
    """Every try as a strip of stills, start to end, two strips across and ten to a page: a page can be read."""
    return [(f"{out}/sheet-{n}.png", done[i:i + page], out, stills) for n, i in enumerate(range(0, len(done), page), 1)]


def _encode(path, w, h, fps):
    return subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "yuv420p", "-s", f"{w}x{h}", "-r", str(fps), "-i", "-", "-vf", "setparams=colorspace=bt709:color_primaries=bt709:color_trc=bt709:range=tv",
                             "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-movflags", "+faststart", path], stdin=subprocess.PIPE)


def wall(done, out):
    """All of them moving at once; the ones that ended early wait on their last picture."""
    show = [(t, k) for t in done if not t["note"] and (k := _kept(out, t)) is not None]
    if not show:
        return
    h, w = np.max([k[0].shape[1:] for _, k in show], 0)
    across = max(1, round(math.sqrt(len(show) * (h + 3) * 2 / (w + 1))))
    b = _Board(len(show), across, w, h + 2)
    for i, (t, _) in enumerate(show):
        b.put(i, _words(t, w))
    rows, cols = b.cells[0].shape
    cell = next((c for c in (16, 12, 8, 6) if max(cols * c, rows * c * 2) <= 3840), 4)
    P, path = Painter(), f"{out}/wall.mp4"
    ff = _encode(path, cols * cell, rows * cell * 2, FPS)
    for n in range(max(len(k[0]) for _, k in show)):
        for i, (_, k) in enumerate(show):
            if n < len(k[0]):
                b.put(i, [a[n] for a in k], 0, 2)
        ff.stdin.write(P.yuv(*b.cells, cell=cell))
    ff.stdin.close()
    ff.wait()


def run(a):
    t0 = time.time()
    jobs = plan(a.files, a.each, a.only, a.like, a.seed)
    if not jobs:
        sys.exit("nothing to try")
    shutil.rmtree(a.out, ignore_errors=True)
    os.makedirs(a.out)
    jobs = [(n, path, name, seed, fixed, a.out, a.binary, a.limit) for n, (path, name, seed, fixed) in enumerate(jobs, 1)]
    done = []
    with mp.get_context("fork").Pool(min(a.desks, len(jobs)), maxtasksperchild=8) as pool:
        for t in pool.imap_unordered(_one, jobs):
            done.append(t)
    print(f"{len(done)} tried, {time.time() - t0:.1f} s", flush=True)
    done.sort(key=lambda t: t["n"])
    notes(done, a.out)
    Path(a.out, "tries.json").write_text(json.dumps(done, indent=1, ensure_ascii=False))
    ctx = mp.get_context("fork")
    film = ctx.Process(target=wall, args=(done, a.out))
    if not a.no_wall:
        film.start()
    with ctx.Pool(os.cpu_count()) as pool:
        print(*pool.map(_page, sheets(done, a.out)), f"{time.time() - t0:.1f} s", flush=True)
    if not a.no_wall:
        film.join()
        print(f"{a.out}/wall.mp4", f"{time.time() - t0:.1f} s")
    same = {}
    for t in done:
        if t["note"]:
            same.setdefault((t["name"], re.sub(r"'id': '\w+'", "", t.get("error") or t["note"])), []).append(t["n"])
    for (name, why), ns in same.items():
        print(f"  {name} {','.join(map(str, ns))}: {why}")


def film(a):
    k = _kept(a.out, {"n": a.n})
    h, w = k[0].shape[1:]
    path = f"{a.out}/{a.n:03}.mp4"
    P, ff = Painter(), _encode(path, w * a.cell, h * a.cell * 2, FPS)
    for i in range(len(k[0])):
        ff.stdin.write(P.yuv(*(x[i] for x in k), cell=a.cell))
    ff.stdin.close()
    ff.wait()
    print(path)


def kinds(a):
    d = TryDesk(f"kinds{os.getpid()}", a.binary)
    try:
        r = d.desk.j("get_window_types")
        print(" ".join(k["type"] for k in r["window_types"] if k["spawnable"]))
    finally:
        d.close()


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("--binary", default=os.environ.get("WWDOS_BIN", str(HERE.parent / "build/app/wwdos")))
    sub = p.add_subparsers(dest="do", required=True)
    q = sub.add_parser("run")
    q.add_argument("files", nargs="*")
    q.add_argument("--each", type=int, default=8, help="how many of each try")
    q.add_argument("--only", action="append", help="this try only; may be given again")
    q.add_argument("--like", help="FOLDER:3,7: children of those tries")
    q.add_argument("--seed", type=int, default=1)
    q.add_argument("--out", default="out")
    q.add_argument("--desks", type=int, default=(os.cpu_count() or 4) * 12, help="how many desks at once")
    q.add_argument("--limit", type=int, default=90, help="seconds before a try is given up")
    q.add_argument("--no-wall", action="store_true")
    q = sub.add_parser("film")
    q.add_argument("out")
    q.add_argument("n", type=int)
    q.add_argument("--cell", type=int, default=16)
    sub.add_parser("kinds")
    a = p.parse_args()
    {"run": run, "film": film, "kinds": kinds}[a.do](a)


if __name__ == "__main__":
    main()
