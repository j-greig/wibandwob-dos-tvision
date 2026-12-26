#!/usr/bin/env python3
"""tools/tries.py: many desks at once give the same pictures every time, and one bad try stops nobody (docs/tries.md)."""
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
IDEAS = '''
from tries import a_try

@a_try
def moving(d, r):
    ids = [d.open(k, x=i * 20, y=i * 5, w=26, h=14) for i, k in enumerate([r.pick("kind", ["torus", "cube", "orbit"]), "verse", "life"])]
    for t in d.frames(2):
        d.move(ids[0], r.whole("far", 5, 30) * t, 3)

@a_try
def broken(d, r):
    d.do("no_such_command")
'''


def run(*a):
    subprocess.run([sys.executable, str(ROOT / "tools/tries.py"), "--binary", os.environ.get("WWDOS_BIN", str(ROOT / "build/app/wwdos")), "run", *map(str, a)],
                   check=True, stdout=subprocess.DEVNULL)


def main():
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / "ideas.py").write_text(IDEAS)
        (tmp / "half.py").write_text("def (")
        for out, desks in (("a", 3), ("b", 16)):
            run(tmp / "ideas.py", tmp / "half.py", "--each", 8, "--out", tmp / out, "--desks", desks, "--no-wall")
        a = json.loads((tmp / "a/tries.json").read_text())
        assert [t["note"] for t in a if t["name"] == "broken"] == ["error"] * 8, a
        good = [t for t in a if t["name"] == "moving"]
        assert len(good) == 8 and not any("error" in t or t["note"] == "still" for t in good), good
        for t in good:
            with np.load(tmp / f"a/{t['n']:03}.npz") as x, np.load(tmp / f"b/{t['n']:03}.npz") as y:
                assert all((x[k] == y[k]).all() for k in ("ch", "ink", "paper")), f"try {t['n']} was not the same twice"
        run("--like", f"{tmp}/a:{good[0]['n']},{good[1]['n']}", "--each", 4, "--out", tmp / "c")
        assert len(json.loads((tmp / "c/tries.json").read_text())) == 4 and (tmp / "c/wall.mp4").stat().st_size > 10000
    print("tries: ok")


if __name__ == "__main__":
    main()
