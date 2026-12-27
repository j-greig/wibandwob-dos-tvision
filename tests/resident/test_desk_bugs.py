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


# ---------------------------------------------------------------- workspaces

def group_workspace():
    print("workspace: opening one answers, and gives the desk back as it was")
    d = desk()
    try:
        for name, path in (("no file", f"{DIR}/nowhere.json"), ("a directory", DIR), ("not a workspace", write("bad.json", "{ hm")),
                           ("a workspace without a list", write("nolist.json", '{"version": 1, "windows": 3}'))):
            for cmd in ("open_workspace", "import_state"):
                got = answers(d, cmd, path=path)
                R.check(got.startswith("err"), f"{cmd} with {name} answers err ({got[:50]!r})")
            R.check(answers(d, "get_canvas_size").startswith("{") and not on_screen(d, "Error", 0.3), "and leaves no dialog")
        lost = write("lost.json", json.dumps({"version": 1, "windows": [
            {"type": "frame_player", "title": "gone", "bounds": {"x": 1, "y": 1, "w": 30, "h": 9}, "zoomed": False,
             "props": {"path": "/nowhere/at/all.txt"}}]}))
        R.check(answers(d, "open_workspace", path=lost) == "ok" and answers(d, "get_canvas_size").startswith("{"),
                "a workspace whose picture is gone does not stop the desk")
        d.ipc("close_all")

        a = opened(d, "text_editor", title="one", w=40, h=12)
        opened(d, "gradient", x=10, y=4, w=40, h=12)
        opened(d, "text_editor", title="three", x=20, y=7, w=40, h=12)
        opened(d, "verse", x=30, y=10, w=40, h=12)
        d.ipc("focus_window", id=a)
        time.sleep(0.3)

        def order():
            return [(w["type"], w["x"], w["y"]) for w in d.j("look_glance")["windows"]]

        def front():
            return d.windows()[d.focused()]["title"]
        was, focus = order(), front()
        path = f"{DIR}/desk.json"
        d.ipc("save_workspace", path=path)
        d.ipc("export_state", path=path)
        R.check(answers(d, "open_workspace", path=path) == "ok", "a saved workspace opens")
        time.sleep(0.3)
        R.check(order() == was, f"the windows are stacked as they were ({order()} for {was})" if order() != was
                else "the windows are stacked as they were")
        R.check(front() == focus == "one", "the window that had the focus has it")

        # A type nobody knows is skipped; the number of the focused window counts it.
        saved = json.loads(read(path))
        saved["windows"].insert(0, {"type": "no_such_type", "title": "", "bounds": {"x": 0, "y": 0, "w": 20, "h": 8}})
        three = [w["title"] for w in saved["windows"]].index("three")
        saved["focusedIndex"] = three
        write("skip.json", json.dumps(saved))
        answers(d, "open_workspace", path=f"{DIR}/skip.json")
        time.sleep(0.3)
        R.check(front() == "three", f"focusedIndex is the window's place in the file ({front()!r})")

        # File > Open Workspace, then Esc: nothing opens.
        n = len(d.windows())
        ids = set(d.windows())
        d.person_keys("M-f")
        time.sleep(0.3)
        d.person_keys("w")
        R.check(on_screen(d, "Open Workspace"), "the menu opens the dialog")
        d.person_keys("Escape")
        time.sleep(1.2)
        shown = "\n".join(d.screen())
        R.check("Workspace loaded" not in shown and "Failed to open" not in shown, "Cancel opens no workspace")
        R.check(answers(d, "get_state").startswith("{") and set(d.windows()) == ids and len(ids) == n, "and the desk is as it was")
        R.check(d.alive(), "the desktop is still running")
    finally:
        d.stop()


def group_manage():
    print("manage: Manage Workspaces acts on the row under the cursor")
    os.makedirs(DIR, exist_ok=True)
    home = write("run.sh", f"#!/bin/sh\ncd {DIR}/place && exec {Desk(NAME).binary}\n")   # its workspaces/ is its own
    os.chmod(home, 0o755)
    os.makedirs(f"{DIR}/place/workspaces", exist_ok=True)
    for i, name in enumerate(("mid", "zed", "alpha")):   # alpha is the newest, so it is listed first, then zed
        p = write(f"place/workspaces/{name}.json", json.dumps({"version": 1, "windows": [
            {"type": "text_editor", "title": f"from {name}", "bounds": {"x": 1, "y": 1, "w": 30, "h": 9}}]}))
        os.utime(p, (time.time() - 100 + i, time.time() - 100 + i))
    d = Desk(NAME, binary=home, env={"PATH": SYS_PATH, "ANTHROPIC_API_KEY": ""}).start()
    try:
        d.person_keys("M-f")
        time.sleep(0.3)
        d.person_keys("m")
        R.check(on_screen(d, "Manage Workspaces"), "the dialog opens")
        x, y = where(d, "zed.json")
        R.check(where(d, "alpha.json")[1] < y < where(d, "mid.json")[1], "the newest is first")
        click(d, x, y)
        click(d, *where(d, "Load"))
        R.check(on_screen(d, "from zed"), "Load opens the workspace that was picked")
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


def group_signal():
    print("signal: SIGHUP and SIGTERM end the desk whatever is open")

    def about(d):
        d.person_keys("M-h")
        time.sleep(0.3)
        d.person_keys("a")
        return on_screen(d, "OK")

    def menu(d):
        d.person_keys("M-t")
        time.sleep(0.3)
        d.person_keys("s")
        return on_screen(d, "Console key")

    def two(d):   # a file dialog, with a message box over it
        d.person_keys("M-f")
        time.sleep(0.3)
        d.person_keys("w")
        return on_screen(d, "Open Workspace")

    def drag(d):   # the person holds a title bar
        wid = opened(d, "text_editor", x=10, y=5, w=40, h=10)
        w = d.windows()[wid]
        d.person_mouse("down", w["x"] + 12, w["y"] + 1)
        d.person_mouse("drag", w["x"] + 14, w["y"] + 2)
        time.sleep(0.3)
        return True

    for name, opens, sig in (("a dialog", about, signal.SIGHUP), ("a menu", menu, signal.SIGHUP),
                             ("a file dialog", two, signal.SIGTERM), ("a window held by the mouse", drag, signal.SIGHUP),
                             ("nothing", lambda d: True, signal.SIGHUP)):
        d = desk()
        shutil.rmtree(d.home, ignore_errors=True)
        d.stop()
        d.start()
        pid = app_pid(d)
        try:
            R.check(opens(d), f"{name} is open")
            os.kill(pid, sig)
            R.check(wait(lambda: not runs(pid), 5), f"{sig.name} ends the app within 5 s with {name} open")
            R.check("closed=clean" in read(f"{d.home}/SELF.INI") and f"({sig.name})" in read(f"{d.home}/LOG.TXT"),
                    "and the self is written")
        finally:
            if runs(pid):
                os.kill(pid, signal.SIGKILL)
            d.stop()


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


def hill(d):
    text = write("climb.txt", "the lamp [slowly] hums\n")

    def words(**kv):
        ids = set(d.windows())
        got = answers(d, "exec_command", name="open_hill", **kv)
        new = set(d.windows()) - ids
        wid = new.pop() if new else None
        d.ipc("resize_window", id=wid, width=80, height=30)
        time.sleep(0.4)
        return got, "\n".join(d.screen()) if wid else ""
    got, said = words(path=text)
    R.check('"ok":true' in got and "hums" in said, f"open_hill path= climbs the file ({got!r} {said[:160]})")
    got, said = words(path=f"{DIR}/nowhere.txt")
    R.check("cannot read path" in got, f"open_hill with a file that is not there answers err ({got!r})")
    got, said = words()
    R.check('"ok":true' in got and "hums" not in said and said, "open_hill alone climbs its own")


def snake(d):
    wid = opened(d, "snake")
    time.sleep(0.9)
    said = json.dumps(d.j("describe", id=wid))
    R.check("playing" in said, f"nobody steers and the snake goes on for a second ({said[:200]})")


def paint(d):
    wid = opened(d, "paint", w=90, h=30)
    d.ipc("paint_text", id=wid, x=3, y=2, text="kept", fg=14)
    first = painted(d, wid)
    d.ipc("move_window", id=wid, x=8, y=4)
    R.check(painted(d, wid) == first and "   kept" in first, "a painting is there after the window moved")
    d.ipc("resize_window", id=wid, width=100, height=34)
    R.check("   kept" in painted(d, wid), "and after it grew")
    d.ipc("paint_text", id=wid, x=40, y=20, text="edge", fg=14)
    d.ipc("resize_window", id=wid, width=70, height=16)
    now = painted(d, wid)
    R.check("   kept" in now and not any("edge" in row for row in now), f"and after it shrank ({now})")
    d.ipc("resize_window", id=wid, width=100, height=34)
    R.check(any("edge" in row for row in painted(d, wid)), "what the small window hid is there when it grows again")
    R.check(where(d, "Palette") is not None, "the palette is drawn")
    for _ in range(20):         # the screen may be read half drawn, or before the window grew
        x, y = where(d, "Palette") or (0, 0)
        rows = d.screen_with_colours().split("\n")
        if rows[y + 14] == rows[y + 16]: break
        time.sleep(0.1)
    R.check(rows[y + 14] == rows[y + 16], "its row under the colours is drawn like the blank row below the hint " + ("" if rows[y + 14] == rows[y + 16] else f"({rows[y + 14]!r} / {rows[y + 16]!r})"))

    # A block before a letter: the block has no letter of its own.
    mixed = write("mixed.wwp", '{ "version": 1, "cols": 40, "rows": 10, "cells": [\n'
                  ' { "x": 1, "y": 1, "uOn": true, "uFg": 4 },\n'
                  ' { "x": 3, "y": 1, "textChar": 81, "textFg": 7, "textBg": 0 },\n'
                  ' { "y": 2, "uOn": true },\n { "x": 5, "y": 3, "textChar": 90 } ] }\n')
    d.ipc("paint_load", id=wid, path=mixed)
    rows = painted(d, wid)
    R.check(rows[1] == " \u2580 Q", f"a loaded block does not take the next cell's letter ({rows[1]!r})")
    R.check(rows[2] == "", "a cell without its place is skipped")
    saved = f"{DIR}/back.wwp"
    d.ipc("paint_save", id=wid, path=saved)
    cells = json.loads(read(saved))["cells"]
    R.check([c for c in cells if c["x"] == 1] == [{"x": 1, "y": 1, "uOn": True, "uFg": 4}], f"and saves as it was ({cells})")


def launcher(d):
    wid = opened(d, "app_launcher", x=40, y=12, w=70, h=24)
    time.sleep(0.3)
    x, y = where(d, "Snake")
    click(d, x, y)
    said = json.dumps(d.j("describe", id=wid))
    R.check("Snake is highlighted" in said, f"a click on an app picks that app ({said[:200]})")
    x, y = where(d, "Games")
    click(d, x + 1, y)
    said = json.dumps(d.j("describe", id=wid))
    R.check("in games" in said, f"a click on a tab picks that tab ({said[:200]})")


def tilde(d):
    wid = d.editor(4, 3, 60, 10)
    d.ipc("send_text", id=wid, content="cd ~/desk ~tilde~ end", mode="replace")
    R.check(on_screen(d, "cd ~/desk ~tilde~ end"), "the editor draws every ~")


def apikey(d):
    d.person_keys("M-t")
    time.sleep(0.3)
    d.person_keys("k")
    R.check(on_screen(d, "Anthropic API key"), "the API Key dialog opens")
    d.person_type("typed-at-once")
    R.check(on_screen(d, "typed-at-once"), "what is typed at once goes into the key line")
    d.person_keys("Escape")
    time.sleep(0.8)
    R.check(answers(d, "get_canvas_size").startswith("{"), "Esc closes it")


def backrooms(d):
    d.person_keys("M-v")
    time.sleep(0.3)
    d.person_keys("b")
    R.check(on_screen(d, "Available") and on_screen(d, "cc-cat"), "the Backrooms TV dialog lists the primers")
    for name in ("cc-cat", "aa-moon", "bb-door"):   # chosen out of order
        x, y = where(d, name)
        click(d, x, y)
        click(d, *[v + 3 * (1 - i) for i, v in enumerate(where(d, "Add \u2192"))][:2])
        time.sleep(0.2)
    rows = [r for r in d.screen() if any(p in r for p in PRIMERS)]
    left = next(r.index("aa-moon") for r in rows if "aa-moon" in r)
    side = where(d, "Selected")[0]

    def chosen():
        out = []
        for y, r in enumerate(d.screen()):
            for p in PRIMERS:
                k = r.find(p, side - 1)
                if k >= 0:
                    out.append((p, k, y))
        return out
    listed = [p for p, _, _ in chosen()]
    R.check(sorted(listed) == PRIMERS and left < side, f"three primers are chosen ({listed})")
    for victim in (listed[-1], listed[0]):
        now = chosen()
        p, x, y = next(c for c in now if c[0] == victim)
        click(d, x, y)
        R.check(on_screen(d, f"this is {victim}"), f"the preview shows the one under the cursor ({victim})")
        bx, by = where(d, "Remove")
        click(d, bx + 1, by)
        rest = [c[0] for c in chosen()]
        R.check(rest == [c[0] for c in now if c[0] != victim], f"Remove takes that one ({victim}: {rest} left)")
    d.person_keys("Escape")
    time.sleep(0.8)
    R.check(answers(d, "get_canvas_size").startswith("{"), "Esc closes the dialog")


def menu(d):
    d.person_keys("M-v")
    time.sleep(0.3)
    d.person_keys("s")
    time.sleep(0.5)
    R.check("app_launcher" in [w["type"] for w in d.j("look_glance")["windows"]], "View, S is Applications")
    d.ipc("close_all")
    d.person_keys("M-v")
    time.sleep(0.3)
    d.person_keys("e")
    time.sleep(0.3)
    d.person_keys("s")
    time.sleep(0.5)
    R.check("snake" in [w["type"] for w in d.j("look_glance")["windows"]], "View, Games, S is Snake")


ONE_WINDOW = {f.__name__: f for f in (hill, snake, paint, launcher, tilde, apikey, backrooms, menu)}

if __name__ == "__main__":
    named = {"shell": group_shell, "workspace": group_workspace, "manage": group_manage, "signal": group_signal,
             **{n: alone(n) for n in ONE_WINDOW}}
    run_suite(R, named)
