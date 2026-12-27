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
