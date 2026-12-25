#!/usr/bin/env python3
"""Works the windows a person types and clicks in, and writes down the screen after each step.

    python3 tests/desk_screens.py build/app/wwdos /tmp/after.txt [name]

The editor, the text viewer, FIGlet, paint, the primer gallery, the launcher and the ASCII grid:
what desk_record.py asks by command, this does with keys and the mouse. tests/compare_builds.sh runs it
on two builds and compares them. figlet is a stand-in that prints its arguments, so a machine without
figlet answers the same.
"""
import json
import os
import re
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "resident"))
from resident_lib import REPO, Desk  # noqa: E402

FIGLET = """#!/bin/bash
[ "$1" = -v ] && { echo FIGlet; exit 0; }
[ "$1" = -I2 ] && { echo /nowhere; exit 0; }
printf '\\n %s\\n  /\\\\ ~ "art" \\n\\n end\\n\\n' "$*"
"""
MASK = [(r"\b\d\d:\d\d(:\d\d)?\b", "<clock>"), (r"/tmp/[\w./-]+", "<tmp>")]
PRIMER = "modules/example-primers/primers/ascii-portrait.txt"


def main():
    binary, out = sys.argv[1], sys.argv[2]
    name = sys.argv[3] if len(sys.argv) > 3 else f"screens{os.getpid()}"
    stand_in = tempfile.mkdtemp(prefix="screens")
    with open(f"{stand_in}/figlet", "w") as f:
        f.write(FIGLET)
    os.chmod(f"{stand_in}/figlet", 0o755)
    path = ":".join([stand_in] + [p for p in os.environ["PATH"].split(":") if not os.path.exists(f"{p}/claude")])
    d = Desk(name, binary, cols=100, rows=34, env={"PATH": path, "WWDOS_SOUND_OUT": "null"}).start()
    lines = []

    def shot():
        r = subprocess.run(["tmux", "-L", name, "capture-pane", "-p", "-e", "-N", "-t", name], capture_output=True, text=True)
        return "\n".join(r.stdout.split("\n")[1:])       # without the menu bar, where the time is

    def say(what):
        """The screen once it has stood still for a while."""
        last, still, t0 = shot(), 0, time.time()
        while still < 4 and time.time() - t0 < 5:
            time.sleep(0.04)
            now = shot()
            still, last = still + 1 if now == last else 0, now
        lines.append(f"## {what}\n{last}")

    def keys(*names):
        for k in names:
            d.person_keys(k)
            say(f"key {k}")

    def write(text):
        d.person_type(text)
        say(f"typed {text}")

    def click(x, y, button=0, times=1):
        for _ in range(times):
            d.person_mouse("down", x, y, button)
            d.person_mouse("up", x, y, button)
        say(f"click {x},{y} button {button} x{times}")

    def drag(x0, y0, x1, y1):
        d.person_mouse("down", x0, y0)
        for i in range(1, 5):
            d.person_mouse("drag", x0 + (x1 - x0) * i // 4, y0 + (y1 - y0) * i // 4)
        d.person_mouse("up", x1, y1)
        say(f"drag {x0},{y0} to {x1},{y1}")

    def ask(cmd, **kv):
        answer = d.ipc(cmd, **kv)
        say(f"{cmd} {json.dumps(kv)}\n{re.sub('w[0-9]+', 'w#', answer)}")
        return answer

    def window(kind, x=3, y=2, w=70, h=22, **kv):
        d.ipc("close_all")
        lines.append(f"# {kind}")
        wid = json.loads(ask("create_window", type=kind, x=x, y=y, w=w, h=h, **kv))["id"]
        return wid

    def told(wid):
        ask("window_text", id=wid)
        ask("describe", id=wid)

    def resized(wid):
        ask("resize_window", id=wid, width=44, height=12)
        ask("resize_window", id=wid, width=90, height=28)
        ask("move_window", id=wid, x=5, y=1)

    try:
        w = window("text_editor", w=40, h=12, title="ed")
        write("the quick brown fox jumps over the lazy dog, then the fox does it again, twice over")
        keys("Home", "Up", "Up", "Up", "End", "Right", "Left", "Down", "BSpace", "DC", "Enter", "Enter", "Up", "DC", "BSpace", "C-Home")
        write("ab~c")
        keys(*["Enter"] * 9, "Left", "Up", "PPage", "PPage", "NPage", "NPage", "NPage", "End", "DC", "BSpace", "BSpace", "PPage", "Home", "Left", "Tab")
        for mode, position in (("insert", "cursor"), ("insert", "start"), ("insert", "end"), ("append", "end"), ("nonsense", "end"), ("replace", "end")):
            ask("send_text", id=w, content="one\r\ntwo\n\nthree \x1b x", mode=mode, position=position)
        ask("send_text", id=w, content="\n", mode="append")
        ask("send_text", id=w, content="z" * 120 + "\n" + "tail", mode="append")
        ask("send_figlet", id=w, text='say "hi"', font="small")
        told(w)
        resized(w)
        ask("window_colour", id=w, colour="blue")
        d.person_text("a paste of a line")
        say("paste")

        w = window("text_view", w=50, h=12, path=PRIMER)
        keys("Down", "Down", "Up", "NPage", "End", "Home", "Right", "Left", "End", "Down", "x")
        told(w)
        resized(w)
        ask("window_colour", id=w, colour="red")
        window("text_view", path="/nowhere/at/all.txt")

        w = window("figlet_text", text="wib", font="small")
        ask("figlet_set_text", id=w, text='two "words"')
        ask("figlet_set_font", id=w, font="slant")
        ask("figlet_set_color", id=w, fg="#ff0000", bg="#102030")
        click(20, 10, times=2)
        write("new")
        keys("Tab", "Tab", "Enter")
        click(20, 10, times=2)
        keys("BTab", "BTab")
        write("more")
        keys("Enter")
        click(20, 10, button=2)
        keys("Down", "Right", "Down", "Right", "Down", "Enter")
        click(20, 10, button=2)
        keys("Down", "Right", "End", "Enter", "BTab", "Down", "Enter")
        for down in (0, 1, 1, 2, 2, 2):        # shadow; title off and on; frame off and on, and off
            click(6, 3, button=2)
            keys(*["Down"] * down, "Enter")
        told(w)
        resized(w)
        window("figlet_text", text="bare", font="small", frameless="1", shadowless="1")
        click(20, 10, button=2)
        keys("Escape")

        w = window("paint", w=84, h=26)
        keys("Space", "S-Right", "S-Down", "Right", "Space", "Space", "Tab", "Space", ",", "Space")
        for menu in range(5):                  # the Mode menu, full to text (Alt+M is the desk's)
            click(19, 4)
            keys(*["Down"] * menu, "Enter", "Space", "Down", "Tab", "Space", "Right", ",", "Space", "Right")
        for tool in "perlt":
            keys(tool)
            drag(30, 8, 44, 14)
            click(40, 9, button=2)
        write("Hi there")
        keys("BSpace", "Enter")
        for y in range(3, 25, 2):
            click(75, y)
            click(82, y, button=2)
        click(30, 6)
        for row in range(4, 11):
            click(6, row)
        ask("paint_line", id=w, x0=0, y0=5, x1=20, y1=9)
        ask("paint_rect", id=w, x0=22, y0=4, x1=34, y1=10)
        ask("paint_export", id=w)
        ask("paint_save", id=w, path=f"{stand_in}/a.wwp")
        lines.append(open(f"{stand_in}/a.wwp").read())
        click(13, 4)
        keys("End", "Enter")
        write("sig")
        keys("Tab", "Down", "Down", "Tab", "Enter")
        told(w)
        ask("window_colour", id=w, colour="green")
        click(13, 4)
        keys("Enter", "Enter")
        ask("paint_load", id=w, path=f"{stand_in}/a.wwp")
        ask("resize_window", id=w, width=60, height=18)
        ask("resize_window", id=w, width=90, height=28)
        for item in (1, 2, 3):                 # save as, open, export: the dialogs
            click(7, 4)
            keys(*["Down"] * item, "Enter", "Escape")

        w = window("gallery", w=90, h=28)
        keys("Down", "Down", "Up", "Up", "Up", "Down", "NPage", "PPage", "End", "Home", "2", "4", "Down", "5", "3", "1",
             "Tab", "Down", "Down", "NPage", "End", "Home", "PPage", "BTab", "BTab", "6")
        write("te3")
        keys("BSpace", "Tab", "Down", "Tab", "Down", "BTab", "Escape", "1")
        click(6, 6)
        click(6, 7, times=2)
        ask("focus_window", id=w)
        for x in (8, 16, 24, 30, 38, 45):
            click(x, 3)
        told(w)
        resized(w)

        w = window("app_launcher", w=63, h=20)
        keys("Down", "Right", "Right", "Right", "Left", "Down", "Down", "Down", "End", "Down", "Home", "Up", "Tab", "Tab", "Down", "BTab", "BTab",
             "BTab", "BTab", "2", "3", "4", "5", "End", "1", "x")
        for x in (6, 12, 20, 29, 40):
            click(x, 3)
        click(25, 8)
        told(w)
        resized(w)
        keys("Home", "Right", "Enter")

        for kind in ("ascii_grid", "feed", "micropolis_ascii", "test_pattern"):
            d.ipc("close_all")
            lines.append(f"# {kind}")
            if kind == "ascii_grid":
                ask("inject_command", command=232)
            else:
                ask("create_window", type=kind, x=3, y=2, w=70, h=22)
        lines.append(f"alive {d.alive()}")
    finally:
        d.stop()
        with open(out, "w") as f:
            text = "\n".join(lines) + "\n"
            for pattern, instead in MASK:
                text = re.sub(pattern, instead, text)
            f.write(text)
    print(f"{len(lines)} steps in {out}")


if __name__ == "__main__":
    main()
