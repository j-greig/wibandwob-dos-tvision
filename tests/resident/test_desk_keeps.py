#!/usr/bin/env python3
"""What the desk keeps and lets go: Scramble's window, saved workspaces, screenshots and films of itself.

    WWDOS_BIN=build/app/wwdos python3 tests/resident/test_desk_keeps.py     # about 8 s
"""
import glob
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from resident_lib import REPO, Desk  # noqa: E402

bad = 0


def check(what, ok, seen=""):
    global bad
    bad += not ok
    print(("PASS " if ok else "FAIL ") + what + ("" if ok else f": {seen!r}"[:300]))


def newest(pattern, since):
    files = [f for f in glob.glob(os.path.join(REPO, pattern)) if os.path.getmtime(f) >= since - 1]
    return max(files, key=os.path.getmtime) if files else None


name = os.environ.get("KEEPS_TEST_NAME", f"keepstest{os.getpid()}")
path = ":".join(p for p in os.environ["PATH"].split(":") if not os.path.exists(os.path.join(p, "claude")))
d = Desk(name, env={"PATH": path, "WWDOS_SOUND_OUT": "null"}).start()
made = []
try:
    # Close All leaves Scramble; anyone can close her window by name, and the app must not go on talking to it.
    def cats():
        return [w["id"] for w in d.state()["windows"] if w["type"] == "scramble"]
    d.ipc("open_scramble")
    d.ipc("close_all")
    check("Scramble stays when all is closed", len(cats()) == 1, d.state())
    d.ipc("close_window", id=cats()[0])
    check("she goes when her window is closed", not cats() and "not open" in d.ipc("scramble_pet"))
    d.ipc("scramble_expand")
    check("and comes back", len(cats()) == 1 and "not open" not in d.ipc("scramble_pet"), d.state())

    # A saved workspace is JSON in UTF-8, and brings the desktop's texture back.
    d.ipc("desktop_texture", char="▒")
    kept = json.loads(d.ipc("desktop_get"))["char"]
    check("the texture is given and answered in UTF-8", kept == "▒", kept)
    t = time.time()
    d.ipc("save_workspace")
    f = newest("workspaces/*.json", t)
    made += [f] if f else []
    saved = json.loads(open(f, encoding="utf-8").read()) if f else {}
    check("the workspace file is JSON", saved.get("desktop", {}).get("char") == "▒", saved.get("desktop"))
    d.ipc("close_window", id=cats()[0])
    d.ipc("desktop_texture", char=".")
    d.ipc("open_workspace", path=f)
    check("opening it brings Scramble back", len(cats()) == 1, d.state())
    check("and the texture", json.loads(d.ipc("desktop_get"))["char"] == "▒", d.ipc("desktop_get"))
    d.ipc("close_all")

    # A screenshot keeps its colours; a film of the desk plays in a window.
    d.ipc("open_hill")
    t = time.time()
    d.ipc("screenshot")
    ans, txt = newest("logs/screenshots/tui_*.ans", t), newest("logs/screenshots/tui_*.txt", t)
    made += [f for f in (ans, txt) if f]
    check("the coloured screenshot has colours", ans and "48;2;0;170;0" in open(ans).read(), ans)
    check("the plain one has none", txt and "\x1b" not in open(txt).read() and "the hill" in open(txt).read(), txt)
    film = f"/tmp/{name}.cast"
    made.append(film)
    d.ipc("desk_record", action="start", file=film, fps=20)
    time.sleep(1.5)
    d.ipc("desk_record", action="stop")
    lines = [json.loads(x) for x in open(film, encoding="utf-8")]
    check("the film has a header and frames", lines[0]["width"] == 160 and len(lines) > 5, len(lines))
    d.ipc("close_all")
    check("the film opens in a window", json.loads(d.ipc("open_cast", file=film)).get("ok"))
finally:
    d.stop()
    for f in made:
        os.remove(f)
print("all pass" if not bad else f"{bad} failed")
sys.exit(1 if bad else 0)
