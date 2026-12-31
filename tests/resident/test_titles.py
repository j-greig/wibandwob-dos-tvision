#!/usr/bin/env python3
"""A window with a file is called by the file's name, and a window with no title has an unbroken line.

    python3 tests/resident/test_titles.py
"""
import json
import os
import re
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from resident_lib import Desk, wait  # noqa: E402

PRIMER = "modules/example-primers/primers/wibwob-faces.txt"
HOLE = re.compile("[═─] +[═─]")


def main():
    failed = []

    def check(ok, what):
        print(("  ok   " if ok else "  FAIL ") + what)
        if not ok:
            failed.append(what)

    d = Desk(f"titles{os.getpid()}").start()
    try:
        def top():
            """The title and the top line of the only window, then the desk is cleared."""
            s = d.state()
            w = s["windows"][0]
            read = lambda: d.screen()[s["desk_row"] + w["y"]][w["x"]:w["x"] + w["w"]]  # noqa: E731
            wait(lambda: "═" in read() or "─" in read(), 2, 0.03)
            line = read()
            d.ipc("close_all")
            return w["title"], line

        def opened(cmd, **kv):
            d.ipc(cmd, **kv)
            return top()

        at = {"x": 3, "y": 2, "w": 44, "h": 12}
        for cmd, kv in (("open_primer", {}), ("open_primer", at), ("create_window", {"type": "frame_player", **at}),
                        ("create_window", {"type": "hill", **at})):
            title, line = opened(cmd, path=PRIMER, **kv)
            check(title == "wibwob-faces.txt" and " wibwob-faces.txt " in line, f"{cmd} {kv.get('type', '')} says its file: {line}")
        for kv in ({}, at):
            title, line = opened("open_primer", path=PRIMER, title="Twins", **kv)
            check(title == "Twins" and " Twins " in line, f"title= is used, with a place and without: {line}")
        title, line = opened("open_primer", path=PRIMER, title="", **at)
        check(title == "" and not HOLE.search(line), f"title= empty is none: {line}")
        for w in (8, 10, 12):
            _, line = opened("open_primer", path=PRIMER, **{**at, "w": w, "h": 5})
            check("  " not in line, f"{w} wide, no room for a name and no hole: {line}")
        d.ipc("open_primer", path=PRIMER, **{**at, "w": 18})
        check(not d.j("look_layout", kind="title_cut")["findings"], "a file's name that is cut is not called a fault")
        d.ipc("close_all")
        for t in ("test_pattern", "gradient"):
            _, line = opened("create_window", type=t, **at)
            check(not HOLE.search(line), f"{t}, no title and no hole: {line}")
        d.ipc("inject_command", cmd_id=100)
        wait(d.windows, 3, 0.03)
        check(not HOLE.search(top()[1]), "nor from the menu")
        d.ipc("open_text_editor", title="notes", **at)
        d.ipc("window_title", id=d.state()["windows"][0]["id"], title=" ")
        title, line = top()
        check(title == "" and not HOLE.search(line), f"a title of spaces is none: {line}")

        # A saved desk: a name stays, one that was taken away stays away, and a layout that names none gets the file's.
        with tempfile.TemporaryDirectory() as tmp:
            file = tmp + "/desk.json"
            d.ipc("open_primer", path=PRIMER, **at)
            d.ipc("open_primer", path=PRIMER, title="", **{**at, "x": 60})
            d.ipc("export_state", path=file)
            for drop, want in ((False, ["wibwob-faces.txt", ""]), (True, ["wibwob-faces.txt"] * 2)):
                saved = json.load(open(file))
                if drop:
                    for w in saved["windows"]:
                        w.pop("title")
                    json.dump(saved, open(file, "w"))
                d.ipc("close_all")
                d.ipc("import_state", path=file)
                got = [w["title"] for w in sorted(d.state()["windows"], key=lambda w: w["x"])]
                check(got == want, f"opened again{', no titles in the file' if drop else ''}: {got}")
    finally:
        d.stop()
    print(f"{len(failed)} failed" if failed else "all passed")
    return bool(failed)


if __name__ == "__main__":
    sys.exit(main())
