#!/usr/bin/env python3
"""The Droste dive, Rexified: desks inside terminals inside desks, a status that climbs out of every
level to Rex's tab, and a desk that watches its own Rex tab.

    python3 tools/rex/rex_droste.py [--depth 3] [--no-ouroboros] [--png /tmp/droste.png] [--keep]

What it builds (each desk is a real WibWob-DOS; each level is one more PTY pair, process and emulator):
  Rex block  -> WIBWOB-DOS 0 -> terminal -> WIBWOB-DOS 1 -> terminal -> ... -> WIBWOB-DOS n -> terminal -> Scramble's question
The deepest terminal runs a program that reports OSC 7501 "blocked: Which way is up?". Its window marks
its frame, its desk reports the window as a blocked child to the terminal it runs in, that terminal's
window marks its frame, and so on up, until Rex's own program_status for the outermost block says the
desk is blocked on Scramble's question. Every level gets an ASCII primer, and a counter window says
what the nesting costs: n levels are 2 + 2n PTY pairs and emulators by Rex's own diagram, against
Rex's 1, 1 and 1.

The ouroboros: the outer desk opens its own Rex block as a window (open_rex), so the desk shows itself
showing itself, a few frames deep, refreshed ten times a second.

Needs rex on PATH and build-glitch/app/wwdos (or WWDOS_BIN). Docs: docs/rex.md.
"""
from __future__ import annotations

import argparse
import json
import os
import shlex
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from rexdesk import Desk, DEFAULT_BIN, rex  # noqa: E402

PRIMERS = os.path.join(ROOT, "modules", "example-primers", "primers")
SEEDS = ["wibwob-faces.txt", "geometry-cube.txt", "void-crawler.txt", "mycelium-net.txt", "spore-colony.txt"]


def wait(pred, timeout=10.0):
    t0 = time.time()
    while time.time() - t0 < timeout:
        try:
            v = pred()
            if v:
                return v
        except OSError:
            pass
        time.sleep(0.15)
    return None


def child(name: str) -> Desk:
    """A handle on a nested desk's socket (it runs in a desk terminal, not in a backend of its own)."""
    d = Desk(name, backend="pty")
    return d


def nested_cmd(name: str, theme: str) -> str:
    env = {"WIBWOB_INSTANCE": name, "WWDOS_HOME": f"/tmp/wibwob_{name}.home", "WWDOS_BOOT": "0",
           "WWDOS_SLEEP_MS": "0", "WWDOS_RESTORE": "0", "WWDOS_MIDI": "off", "WWDOS_SOUND_OUT": "null",
           "WWDOS_TR808_AUDIO": "0", "WWDOS_THEME": theme, "WWDOS_STATUS_OSC": "1"}
    e = " ".join(f"{k}={shlex.quote(v)}" for k, v in env.items())
    return f"cd {shlex.quote(ROOT)} && {e} exec {shlex.quote(DEFAULT_BIN)} 2>/tmp/wibwob_{name}.stderr"


def size_of(d: Desk) -> tuple[int, int]:
    s = d.ipc_json("get_canvas_size")
    return s["width"], s["height"] - 1   # desktop rows: the status line is not desktop


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--depth", type=int, default=3)
    ap.add_argument("--no-ouroboros", action="store_true")
    ap.add_argument("--png", default="/tmp/rex_droste.png")
    ap.add_argument("--keep", action="store_true", help="leave the desks running (rexdesk.py down droste0)")
    a = ap.parse_args()

    outer = Desk("droste0", cols=150, rows=46, backend="rex", env={"WWDOS_THEME": "ega"}).start()
    open("/tmp/wibwob_droste0.rexdesk", "w").write("rex")
    levels = [outer]
    try:
        cols, rows = size_of(outer)
        outer.ipc("open_primer", path=os.path.join(PRIMERS, SEEDS[0]), x=1, y=1, w=34, h=14, title="level 0")
        # each level: a terminal holding the next desk, right of the primer and low
        for k in range(1, a.depth + 1):
            parent = levels[-1]
            pc, pr = size_of(parent)
            w, h = int(pc * 0.68), int(pr * 0.74)
            if w < 30 or h < 10:
                print(f"stopped before level {k}: level {k - 1} is {pc}x{pr}")
                break
            x, y = pc - w - 1, pr - h
            name = f"droste{k}"
            if os.path.exists(f"/tmp/wibwob_{name}.sock"):
                os.unlink(f"/tmp/wibwob_{name}.sock")
            theme = "monochrome" if k % 2 else "ega"
            parent.ipc("open_terminal", x=x, y=y, w=w, h=h, title=f"WIBWOB-DOS {k}",
                       exec=nested_cmd(name, theme), hold=1)
            d = child(name)
            if not wait(lambda: d.ipc("get_canvas_size"), timeout=12):
                print(f"level {k} did not start; see /tmp/wibwob_{name}.stderr")
                break
            levels.append(d)
            ic, ir = size_of(d)
            seed = SEEDS[k % len(SEEDS)]
            d.ipc("open_primer", path=os.path.join(PRIMERS, seed), x=0, y=0, w=max(12, int(ic * 0.3)),
                  h=max(5, int(ir * 0.55)), title=f"level {k}")
        # the deepest desk: a terminal whose program waits on the person
        deep = levels[-1]
        dc, dr = size_of(deep)
        deep.ipc("open_terminal", x=max(0, dc - 30), y=max(0, dr - 6), w=min(30, dc), h=6, title="question", hold=1,
                 exec=f". {shlex.quote(ROOT)}/tests/rex/st.sh; echo 'Which way is up?'; "
                      f"st blocked kind=question app=scramble 'msg=Which way is up?'; sleep 100000")
        # the counter: what n levels cost, by Rex's own diagram
        n = len(levels) - 1
        counter = "/tmp/rex_droste_counter.txt"
        with open(counter, "w") as f:
            f.write(f"  levels deep      {n}\n"
                    f"  PTY pairs        {2 + 2 * n:>3}   Rex: 1\n"
                    f"  processes        {2 + 2 * n:>3}   Rex: 1\n"
                    f"  emulators        {1 + n + 1:>3}   Rex: 1\n"
                    f"\n  the question climbs\n  {n + 1} frames to Rex's tab\n")
        outer.ipc("open_primer", path=counter, x=1, y=16, w=34, h=10, title="what it costs")
        if not a.no_ouroboros:
            # the desk watches its own Rex tab: a mirror of the outer block inside the outer desk
            outer.ipc("open_rex", block=outer.block, session=outer.session, x=1, y=27, w=46, h=17,
                      title="Rex: this desk, from outside")
        # wait for the question to climb out of every level
        def climbed():
            recs = {r.get("id", ""): r for r in outer.status()}
            return recs if recs.get("", {}).get("state") == "blocked" else None
        recs = wait(climbed, timeout=15)
        time.sleep(2.5)   # the mirror and the spinners settle
        print("Rex holds, for the outermost block:")
        for r in outer.status():
            print(f"  {r.get('id', '') or '(root)':>6}  {r['state']:<8} {r.get('msg', '')}")
        for k, d in enumerate(levels):
            try:
                st = json.loads(d.ipc("desk_status"))["records"]
                root = next((r for r in st if not r["id"]), {})
                print(f"  level {k} desk says: {root.get('state')}: {root.get('msg')}")
            except (OSError, ValueError):
                pass
        outer.png(a.png)
        print(a.png)
        return 0 if recs else 1
    finally:
        if not a.keep:
            outer.stop()


if __name__ == "__main__":
    sys.exit(main())
