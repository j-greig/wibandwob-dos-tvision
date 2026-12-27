#!/usr/bin/env python3
"""The desk counts where people trip (docs/moans.md), and windows open where and as large as they are asked. About 5 s."""
import json
import os
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
from deskstep import SteppedDesk  # noqa: E402
from resident_lib import REPO, Results  # noqa: E402

R = Results()


def main():
    with SteppedDesk("moans", cols=160, rows=50) as d:
        def ask(cmd, **kv):
            """The answer as it is; do() raises on an err."""
            try:
                return d.do(cmd, **kv)
            except Exception as e:  # noqa: BLE001
                return str(e)

        print("\n[size] a window opens as it is asked")
        for kind in ("cube", "torus", "eyes"):
            wid = d.do("open_" + kind, x=5, y=3, w=40, h=16)["id"]
            w = next(w for w in d.do("get_state")["windows"] if w["id"] == wid)
            R.check((w["x"], w["y"], w["w"], w["h"]) == (5, 3, 40, 16), f"open_{kind} x y w h: {w}")
        wid = d.do("open_cube", x=7)["id"]
        w = next(w for w in d.do("get_state")["windows"] if w["id"] == wid)
        R.check(w["x"] == 7 and w["w"] > 10, f"open_cube x= alone keeps its own size: {w}")

        wid = d.do("open_cube", title="ours")["id"]
        w = next(w for w in d.do("get_state")["windows"] if w["id"] == wid)
        R.check(w["title"] == "ours", f"open_cube title=: {w}")

        at = lambda i: next(w for w in d.do("get_state")["windows"] if w["id"] == i)
        box = dict(x=30, y=30, w=40, h=9)
        for cmd, kv in (("open_text_editor", {"title": "mine"}), ("open_figlet_text", {"text": "SOUP"})):
            w = at(d.do(cmd, **box, **kv)["id"])
            R.check({k: w[k] for k in box} == box, f"{cmd} x y w h: {w}")
        R.check(d.do("open_primer", path=os.path.join(REPO, "README.md")).get("id"), "open_primer says which window")

        print("\n[place] a pan that takes time, a click on its frame, a sprite on a window that changes colour")
        i = d.do("open_cube", x=60, y=10, w=20, h=10)["id"]
        d.do("glide", id=i, x=20, y=20, ms=1000)
        d.do("pan_to", x=10, y=0, ms=2000, ease="linear")
        for _ in range(26):
            d.step(look=False)
        R.check(0 < d.do("pan_state")["x"] < 10, "half way")
        for _ in range(30):
            d.step(look=False)
        w = at(i)
        R.check(d.do("pan_state")["x"] == 10 and (w["world_x"], w["world_y"]) == (20, 20), f"and there, with the window where it was sent: {w}")
        d.do("pan_home")
        d.do("app_write", called="b", text="app b\nlet n = 0\nground {if(n, \"red\", \"blue\")}\nbutton GO : n = n + 1\ngap\ngap\ngap\ngap")
        i = d.do("open_app", called="b", x=100, y=4)["id"]
        w = at(i)
        d.do("sprite", name="c", text="(o)", win=i, x=6, y=4, fg=15)
        paper = lambda: int(d.step()[2][w["y"] + 5, w["x"] + 7])
        blue = paper()
        d.do("pointer", x=w["x"] + 5, y=w["y"] + 1, ms=0)
        d.do("pointer", ms=400, do="click")
        before = []
        for _ in range(14):
            d.step(look=False)
            before.append(d.do("app_state", id=i)["values"]["n"])
        R.check(before[8] == "0" and before[-1] == "1", f"the click is on its frame: {before}")
        R.check(paper() != blue, "the sprite's paper is the window's")

        print("\n[moans] counted, without what was written")
        a = ask("create_window", type="cube", wobble=9)
        R.check(a.get("not_read") == "wobble", f"a word nobody read is told: {a}")
        a = ask("create_window", type="cube", x=1, y=1, w=30, h=12)
        R.check("not_read" not in a, f"and nothing is told when all were read: {a}")
        for _ in range(3):
            ask("opne_cube")
        ask("open_primer", path="my-secret-letter.txt")
        d.do("moan", words="where is the moon", about="sky")
        all_ = d.do("moans")["moans"]
        R.check(all_[0]["times"] == 3 and all_[0]["about"] == "opne_cube", f"the most frequent is first: {all_[0]}")
        R.check(any(m["kind"] == "said" and m["words"] == "where is the moon" for m in all_), "what somebody said is there")
        R.check("secret" not in json.dumps(all_), "what a caller wrote is not kept")

        home = d.desk.home
        for _ in range(200):
            d.step(look=False)
        time.sleep(.3)
        R.check(os.path.exists(f"{home}/MOANS"), "kept on disk")

        print("\n[tool] gathered, and mended")
        with tempfile.TemporaryDirectory() as kit:
            def tool(*args):
                return subprocess.run([sys.executable, f"{REPO}/tools/moans.py", *args, "--home", home], env={**os.environ, "WWDOS_KIT_HOME": kit, "HOME": kit, "WWDOS_HOME": kit}, capture_output=True, text=True).stdout
            R.check("where is the moon" in tool(), "tools/moans.py lists it")
            time.sleep(1)
            tool("--mended", "where is the moon")
            out = tool()
            R.check("where is the moon" not in out and "opne_cube" in out, "a mended one is gone, the rest stay")
    R.finish()


if __name__ == "__main__":
    main()
