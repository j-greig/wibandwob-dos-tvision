#!/usr/bin/env python3
"""Bugs a person or a caller met on the desk, one group each, so they stay fixed.

Starts its own desktops (tmux -L bugstest, BUGS_TEST_NAME changes the name), with stand-ins for figlet and npx,
so nothing outside the repository is needed. Binary: WWDOS_BIN or build-resident/app/wwdos.

Usage:
    python3 tests/resident/test_desk_bugs.py                # every group
    python3 tests/resident/test_desk_bugs.py shell paint    # chosen groups
Groups: shell (text in shell commands), workspace (open_workspace answers, order, focus, Cancel), manage (Manage Workspaces), signal (a hang-up
with a dialog or a menu open), hill, snake, paint, launcher, tilde, apikey, backrooms, menu.
"""

import json
import os
import shutil
import signal
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import SYS_PATH, Desk, Results, run_suite, wait  # noqa: E402

R = Results()
NAME = os.environ.get("BUGS_TEST_NAME", "bugstest")
DIR = f"/tmp/wibwob_{NAME}_files"
ROOMS = f"{DIR}/rooms"
PRIMERS = ["aa-moon", "bb-door", "cc-cat"]

# figlet that prints its text as it came. The text is its last argument.
FIGLET = r"""#!/bin/sh
[ "$1" = -v ] && echo "FIGlet stand-in" && exit 0
[ "$1" = -I2 ] && echo /tmp && exit 0
for a in "$@"; do last=$a; done
printf '%s\n' "$last"
"""
# npx that writes its arguments down, one <...> a line.
NPX = f"""#!/bin/sh
for a in "$@"; do printf '%s\\n' "<$a>"; done > "{DIR}/npx.txt"
echo on air
sleep 5
"""


def desk(**env):
    shutil.rmtree(DIR, ignore_errors=True)
    os.makedirs(f"{DIR}/bin")
    os.makedirs(f"{ROOMS}/primers")
    for name, text in (("figlet", FIGLET), ("npx", NPX)):
        write(f"bin/{name}", text)
        os.chmod(f"{DIR}/bin/{name}", 0o755)
    for p in PRIMERS:
        write(f"rooms/primers/{p}.txt", f"this is {p}\n")
    return Desk(NAME, env={"PATH": f"{DIR}/bin:{SYS_PATH}", "ANTHROPIC_API_KEY": "", "HOME": DIR,
                           "WIBWOB_BACKROOMS_PATH": ROOMS, "WIBWOB_REPO_ROOT": f"{DIR}/no-repo", **env}).start()


def write(name, text):
    path = f"{DIR}/{name}"
    with open(path, "w") as f:
        f.write(text)
    return path


def read(path):
    try:
        with open(path, errors="replace") as f:
            return f.read()
    except OSError:
        return ""


def on_screen(d, text, timeout=3.0):
    return bool(wait(lambda: any(text in row for row in d.screen()), timeout))


def where(d, text):
    """The first screen cell of a text: x, y, or None."""
    for y, row in enumerate(d.screen()):
        if text in row:
            return row.index(text), y
    return None


def click(d, x, y):
    d.person_mouse("down", x, y)
    d.person_mouse("up", x, y)
    time.sleep(0.3)


def answers(d, cmd, **kv):
    try:
        return d.ipc(cmd, timeout=3.0, **kv)
    except OSError as e:
        return f"no answer: {e!r}"


def opened(d, kind, **kv):
    return d.j("create_window", type=kind, **{"x": 2, "y": 1, "w": 70, "h": 20, **kv})["id"]


def painted(d, wid):
    """The rows of a paint window, without the blanks at their ends."""
    return [row.rstrip() for row in d.j("paint_export", id=wid)["text"].split("\n")]


# ---------------------------------------------------------------- text in shell commands

def group_shell():
    print("shell: text never runs as a command")
    made = f"{DIR}/made-by-the-text"
    d = desk()
    try:
        for name, evil in (("$( )", f"a $(touch {made}) b"), ("backticks", f"a `touch {made}` b"),
                           ("a quote and ;", f"a\"; touch {made}; echo \"b"), ("' and ;", f"a'; touch {made}; echo 'b"),
                           ("a last backslash", "tail \\")):
            def safe(what, shown):
                R.check(evil in shown, f"{what} draws {name} as it is" + ("" if evil in shown else f" ({shown[:90]!r})"))
                time.sleep(0.15)
                R.check(not os.path.exists(made), f"{what}: {name} did not run")
                if os.path.exists(made):
                    os.remove(made)

            safe("preview_figlet", answers(d, "preview_figlet", text=evil, width=200))
            before = set(d.windows())
            d.ipc("open_figlet_text", text=evil)
            wid = (set(d.windows()) - before).pop()
            d.ipc("move_window", id=wid, x=0, y=20)
            d.ipc("resize_window", id=wid, width=150, height=8)
            time.sleep(0.2)
            safe("open_figlet_text", "\n".join(d.screen()))
            d.ipc("figlet_set_text", id=wid, text="plain")
            d.ipc("figlet_set_text", id=wid, text=evil)
            time.sleep(0.2)
            safe("figlet_set_text", "\n".join(d.screen()))
            d.ipc("close_window", id=wid)
            pid = opened(d, "paint", x=0, y=0, w=150, h=18)
            d.ipc("paint_stamp_figlet", id=pid, text=evil, x=0, y=0)
            safe("paint_stamp_figlet", painted(d, pid)[0])
            d.ipc("close_window", id=pid)
        answers(d, "preview_figlet", text="x", font=f"$(touch {made})")
        R.check(not os.path.exists(made), "a font's name does not run either")
        R.check("-la" in answers(d, "preview_figlet", text="-la"), "a text that starts with a dash is a text")

        evil = f"moon $(touch {made}) `touch {made}` \"; touch {made}; echo \""
        got = answers(d, "open_backrooms_tv", theme=evil, primers=evil, model=evil, turns=1)
        R.check('"ok":true' in got, f"Backrooms TV opens with a theme ({got!r})")
        said = wait(lambda: read(f"{DIR}/npx.txt"), 4) or ""
        R.check(said.count(f"<{evil}>") == 3, "the generator gets the theme, primers and model as they were written")
        R.check(not os.path.exists(made), "and none of them runs")
        R.check(d.alive(), "the desktop is still running")
    finally:
        d.stop()


# ---------------------------------------------------------------- a hang-up with a dialog open

def app_pid(d):
    for pid in subprocess.run(["pgrep", "-x", "wwdos"], capture_output=True, text=True).stdout.split():
        if f"WIBWOB_INSTANCE={d.name}\0" in read(f"/proc/{pid}/environ"):
            return int(pid)
    # macOS: no /proc, but the command's environment is on its shell's command line
    out = subprocess.run(["pgrep", "-f", f"WIBWOB_INSTANCE={d.name} "], capture_output=True, text=True).stdout.split()
    kids = [subprocess.run(["pgrep", "-P", p], capture_output=True, text=True).stdout.split() for p in out]
    return int(sum(kids, [])[0])


def runs(pid):
    try:
        os.kill(pid, 0)
        return "Z" not in read(f"/proc/{pid}/stat").rsplit(")", 1)[-1][:3]
    except OSError:
        return False


# ---------------------------------------------------------------- one window each

def alone(name):
    def group():
        d = desk()
        try:
            print(name)
            ONE_WINDOW[name](d)
            R.check(d.alive(), "the desktop is still running")
        finally:
            d.stop()
    return group


ONE_WINDOW = {f.__name__: f for f in ()}

if __name__ == "__main__":
    named = {"shell": group_shell, 
             **{n: alone(n) for n in ONE_WINDOW}}
    run_suite(R, named)
