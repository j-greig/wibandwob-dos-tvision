#!/usr/bin/env python3
"""The tape (docs/tape.md): record a desk, read it, scrub it, go back to a moment of it, play it into a clean desk.

    WWDOS_BIN=build/app/wwdos python3 tests/resident/test_tape.py [record replay once]

Starts its own desktops (tmux -L tapetest, or TAPE_TEST_NAME). About 25 s.
"""
import json
import os
import shutil
import subprocess
import sys
import time

from resident_lib import REPO, Desk, Results, run_suite, wait

NAME = os.environ.get("TAPE_TEST_NAME", "tapetest")
R = Results()


def fresh(name=NAME, **env):
    d = Desk(name, cols=120, rows=36, env=env)
    shutil.rmtree(d.home, ignore_errors=True)
    return d


def film(d, called="one"):
    """A small show: an editor somebody types in, a window a visitor opens and moves, a mark."""
    d.j("tape", action="start", called=called)
    e = d.editor(2, 2, 40, 10)
    wait(lambda: d.focused() == e, 3)
    d.person_type("hello tape")
    wait(lambda: any("hello tape" in r for r in d.screen()), 3)
    time.sleep(1.0)                                        # the desk is noted soon after the last key
    d.ipc("tape", action="mark", text="the middle")
    middle = d.j("tape_state")["seconds"]
    d.ipc("move_window", id=e, x=20, y=14)
    m = d.j("create_window", type="quadra", x=70, y=3, w=30, h=20, actor="wib", source="resident")["id"]
    time.sleep(0.4)
    d.ipc("close_window", id=m)
    time.sleep(0.3)
    d.j("tape", action="stop")
    return e, middle


def record():
    d = fresh().start()
    try:
        R.check(not d.j("tape_state")["recording"], "no tape runs until somebody asks")
        e, middle = film(d)
        s = d.j("tape_state")
        R.check(not s["recording"] and s["acts"] == 4 and s["inputs"] == 10 and s["frames"] > 5 and s["seconds"] > middle, f"four commands and ten keys: {s}")
        t = d.j("tape_read", called="one", at=99)
        R.check((t["width"], t["height"]) == (120, 36) and t["seconds"] > middle, "the tape has the desk's size and length")
        R.check([a["what"].split()[1] for a in t["acts"]] == ["create_window", "move_window", "create_window", "close_window"], "the commands in order")
        R.check(t["acts"][2]["what"].startswith("wib:"), "each with who ran it")
        R.check([m["text"] for m in t["marks"]] == ["the middle"], "and the mark")
        R.check(any("hello tape" in r for r in d.j("tape_read", called="one", at=middle)["screen"]), "the picture at a moment has what was typed")
        R.check(not any("hello" in r for r in d.j("tape_read", called="one", at=0)["screen"]), "and before it was typed it has not")
        head = json.loads(open(f"{d.home}/TAPES/one.cast").readline())
        R.check(head["version"] == 2 and head["width"] == 120, "the file is an asciinema v2 cast")
        for bad in ({"action": "fly"}, {"action": "stop"}, {"action": "mark"}):
            R.check(d.ipc("tape", **bad).startswith("err"), f"refused: {bad}")
        R.check(d.ipc("tape_read", called="nothing").startswith("err"), "no such tape is an error")
        R.check(d.ipc("tape_read", called="../../etc/passwd").startswith("err"), "a tape's name is not a path")
        d.j("tape", action="start", called="secret")
        d.ipc("notebook", action="write", text="a private line")
        d.j("tape", action="stop")
        R.check("private line" not in "".join(l for l in open(f"{d.home}/TAPES/secret.cast") if '"c"' in l[:24]), "a command that keeps its words keeps them here")
        window(d, middle)
        fork(d, e, middle)
        export(d)
    finally:
        d.stop()


def window(d, middle):
    w = d.j("open_tape", called="one", x=0, y=0, w=120, h=34)["id"]
    d.ipc("tape_show", id=w, at=middle)
    R.check(wait(lambda: any("hello tape" in r for r in d.screen())), "the window shows the desk as it was")
    R.check(wait(lambda: any("the middle" in r for r in d.screen())), "with the mark's words under it")
    d.ipc("tape_show", id=w, at=99)
    R.check(wait(lambda: any("close_window" in r for r in d.screen())), "at the end, the last command")
    d.j("tape_show", id=w, line="marks")
    R.check(wait(lambda: any("the middle" in r for r in d.screen()) and not any("close_window" in r for r in d.screen())), "line=marks: only the words somebody wrote")
    R.check(d.ipc("tape_show", id=w, line="both").startswith("err"), "no other line")
    d.j("tape_show", id=w, line="acts", at=middle)
    d.person_keys("Home")
    R.check(wait(lambda: not any("hello tape" in r for r in d.screen()), 3), "Home goes to the start")
    d.person_keys("Down", "Down", "Down")
    R.check(wait(lambda: any("wib: create_window" in r for r in d.screen()), 3), "Down goes from act to act")
    d.person_keys("Home")
    d.person_text(" ")
    R.check(wait(lambda: any("hello tape" in r for r in d.screen()), 6), "Space plays it")
    d.ipc("resize_window", id=w, width=50, height=14)
    time.sleep(0.2)
    R.check(sum("▀▀▀▀" in r for r in d.screen()) > 6, "a small window shows it small")
    d.ipc("close_window", id=w)


def fork(d, e, middle):
    d.editor(5, 5, 30, 8, title="now")
    r = d.j("tape_fork", called="one", at=middle)
    ws = list(d.windows().values())
    R.check(len(ws) == 1 and (ws[0]["x"], ws[0]["y"]) == (2, 2), f"back to the middle: one editor where it was: {ws}")
    R.check(wait(lambda: any("hello tape" in x for x in d.screen()), 2), "with its words in it")
    R.check(os.path.exists(r["before"]) and "now" in open(r["before"]).read(), "the desk that was there is kept")
    d.j("tape_fork", called="one", at=middle + 0.35)
    R.check(sorted(w["type"] for w in d.windows().values()) == ["quadra", "text_editor"], "a later moment runs the commands between")


def export(d):
    f = d.j("tape_export", called="one", **{"as": "film"})
    text = open(f["file"]).read()
    R.check(text.startswith("FPS=10\n") and text.count("----\n") == f["count"] - 1, "a text film, the format the players read")
    R.check(d.j("open_colour_film", path=f["file"])["id"], "which the desk's own player opens")
    t = d.j("tape_export", called="one", **{"as": "text"})
    R.check(len(open(t["file"]).read().splitlines()) == 4, "and what happened, as text")


def replay():
    d = fresh().start()
    try:
        film(d, "bug")
        want = d.windows()
        tape = open(f"{d.home}/TAPES/bug.cast").read()
        screen = d.screen()
    finally:
        d.stop()
    time.sleep(1)
    c = fresh(NAME + "2", WWDOS_TAPE_PLAY="bug", WWDOS_TAPE_SPEED="2")
    os.makedirs(f"{c.home}/TAPES")
    open(f"{c.home}/TAPES/bug.cast", "w").write(tape)
    c.start()
    try:
        done = wait(lambda: c.j("tape_state").get("played"), 20)
        R.check(done and done["inputs"] == 10 and done["left_out"] == 0, f"a clean desk plays the keys and the commands: {done}")
        place = lambda ws: sorted((w["type"], w["x"], w["y"], w["w"], w["h"]) for w in ws.values())  # noqa: E731
        R.check(place(c.windows()) == place(want), "and ends with the same windows")
        # The menu bar's face and the status line are the desk's own; the rows between are the tape's.
        R.check([r[:120] for r in c.screen()[1:34]] == [r[:120] for r in screen[1:34]], "and the same screen")
    finally:
        c.stop()


def once():
    """Lines on a desk with no socket: what an agent does where a sandbox refuses Unix sockets."""
    out = f"/tmp/{NAME}-once.png"
    r = subprocess.run([sys.executable, f"{REPO}/tools/tape.py", "once", out, "create_window type=text_editor x=2 y=1 w=40 h=10",
                        'send_text id=w1 content="hello once"', "no_such_command"], capture_output=True, text=True)
    R.check("hello once" in r.stdout and os.path.getsize(out) > 0, f"lines without a socket: the screen as text and a picture: {r.stderr[-300:]}")
    R.check(r.returncode == 1 and r.stdout.count("refused:") == 1 and "refused: no_such_command" in r.stdout, "and the line that was refused")


if __name__ == "__main__":
    run_suite(R, {"record": record, "replay": replay, "once": once})
