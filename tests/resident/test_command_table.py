#!/usr/bin/env python3
"""The command table (app/command_registry.cpp) and the way parameters are read (app/command_params.h).

A command answers by its own name and through exec_command; what it needs is refused in the same words by both,
and a number that is not a number is read as 0 and never ends the app. About 3 s.
WWDOS_BIN picks the binary; COMMANDS_TEST_NAME the tmux and socket name.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from resident_lib import Desk  # noqa: E402

passed = failed = 0


def check(what, good, got=""):
    global passed, failed
    if good:
        passed += 1
    else:
        failed += 1
        print(f"FAIL {what}: {got!r}")


def main():
    d = Desk(os.environ.get("COMMANDS_TEST_NAME", "commandtest"), env={"WWDOS_SOUND_OUT": "null"}).start()
    try:
        commands = d.j("get_capabilities")["commands"]
        names = [c["name"] for c in commands]
        check("no name is declared twice", len(names) == len(set(names)))
        check("every command has a description", all(c["description"] for c in commands))
        listed = d.j("help")["registry"]
        check("help lists the same commands in the same order", listed == names)

        # Refusals: all of a group at once, one group after another, and an empty value where one is no use.
        for name, kv, want in (
            ("paint_line", {"id": "w1", "x0": 1}, "err missing id/x0/y0/x1/y1"),
            ("window_shadow", {"id": "w1"}, "err missing id or on"),
            ("paint_save", {"path": "x"}, "err missing id"),
            ("paint_save", {"id": "w1"}, "err missing path"),
            ("scramble_say", {"text": ""}, "err missing text"),
            ("desktop_gallery", {}, "err missing on param"),
            ("scroll_window", {"id": ""}, "err missing id"),
            ("open_primer", {}, "err missing path"),
        ):
            for door in (d.ipc(name, **kv), d.ipc("exec_command", name=name, **kv)):
                check(f"{name} {kv}", door == want, door)
        # Both doors take either word for the size, and one of the two alone.
        check("move_window by exec_command", d.ipc("exec_command", name="move_window", id="w1") == "err missing x or y")
        check("resize_window without a size", d.ipc("resize_window", id="w1") == "err missing id/width/height")

        ed = d.editor(4, 4, 40, 10)
        for i, words in enumerate(({"w": 50, "h": 14}, {"width": 44, "height": 12}, {"w": 46}, {"height": 13})):
            for door in ({"cmd": "resize_window"}, {"cmd": "exec_command", "name": "resize_window"}, {"cmd": "move_window", "x": 5 + i, "y": 4}):
                d.ipc("resize_window", id=ed, w=40, h=10)
                d.ipc(**door, id=ed, **words)
                w = next(w for w in d.state()["windows"] if w["id"] == ed)
                want = (words.get("w", words.get("width", 40)), words.get("h", words.get("height", 10)))
                check(f"{door} {words}", (w["w"], w["h"]) == want, str(w))
        d.ipc("close_window", id=ed)

        # A number that is not one. These three ended the app once.
        ed = d.editor(4, 4, 40, 10)
        for name, kv in (("move_window", {"id": ed, "x": "left", "y": ""}), ("resize_window", {"id": ed, "w": "wide", "h": 99999999999999}),
                         ("desktop_color", {"fg": "red", "bg": ""})):
            answer = d.ipc("exec_command", name=name, **kv)
            check(f"{name} {kv} is answered", bool(answer), answer)
            check(f"the app is running after {name} {kv}", d.alive())
        d.ipc("reset_theme")

        # Families that also answer to names outside the table, through exec_command alone.
        opened = d.ipc("exec_command", name="open_contour_map")
        check("open_<type> opens any window type", json.loads(opened)["ok"], opened)
        check("a name that is no command", d.ipc("exec_command", name="open_nothing").startswith("err unknown cmd: open_nothing"))
        near = d.ipc("tiel")
        check("a name that is no command, by itself", near.startswith("err unknown cmd: tiel; did you mean: ") and "tile" in near.split("?")[0], near)
    finally:
        d.stop()
    print(f"{passed} passed, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
