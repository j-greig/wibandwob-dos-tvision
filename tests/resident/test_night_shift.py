#!/usr/bin/env python3
"""The night shift (docs/night-shift.md): jobs at a set time, at the next start when the desk was closed, and what is told of them.

Starts its own silent desks and stops them after. About 20 s. Binary: WWDOS_BIN. Name: NIGHT_TEST_NAME.
Usage: python3 tests/resident/test_night_shift.py [jobs] [closed] [person]
"""
import os
import shutil
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, Results, run_suite, wait  # noqa: E402

NAME = os.environ.get("NIGHT_TEST_NAME", "nighttest")
R = Results()


def desk(suffix, night=None, **env):
    d = Desk(NAME + suffix, cols=100, rows=30, env={"WWDOS_SOUND_OUT": "null", **env})
    shutil.rmtree(d.home, ignore_errors=True)
    os.makedirs(d.home)
    if night:
        open(d.home + "/NIGHT.TXT", "w").write(night)
    return d.start()


def done(d):
    return [e["text"] for e in d.j("night_state")["done"]]


def night_window(d):
    return next((w for w in d.windows().values() if w["type"] == "night"), None)


def jobs():
    print("\n[jobs] putting them down, what they may do, and doing them at once")
    d = desk("a", WWDOS_NIGHT_CHECK="echo running; echo '41 passed, 1 failed'")
    try:
        for what, ok in (("tidy days=60", 1), ("check", 1), ("app a game about a moth", 1), ("do board_post text=good%20morning", 1), ("do open_terminal", 0), ("do exec_command name=open_terminal", 0),
                         ("do batch lines=cmd:open_terminal", 0), ("do open_text_view path=/etc/passwd", 0), ("app", 0), ("dance", 0), ("", 0)):
            r = d.ipc("night", action="add", at="03:00", what=what)
            R.check(r.startswith("{") == bool(ok), f"{'takes' if ok else 'refuses'} {what!r}" + ("" if ok else f": {r[4:70]}"))
        R.check(d.ipc("night", action="add", at="25:00", what="check").startswith("err"), "there is no 25:00")
        once = [j for j in d.j("night_state")["jobs"] if not j["every"]]
        R.check([j["what"] for j in once] == ["app a game about a moth"], "an idea is made once, the rest every night")
        d.ipc("night", action="now")
        got = done(d)
        R.check(len(got) == 4 and "everything was in its place" in got[0] and "all well" in got[1] and "moth" in got[2] and got[3] == "ran board_post", f"all of it, told in words ({got})")
        R.check(wait(lambda: any("41 passed, 1 failed" in t for t in done(d))), "the person's own check runs beside it, and its last line is told")
        R.check("good morning" in d.ipc("board_read"), "the note is on the board")
        R.check(len(d.j("night_state")["jobs"]) == 3, "what was for once is gone from the list")
        log = open(d.home + "/CHANGELOG.TXT").read()
        R.check("> open_app called=game-about-a-moth" in log and log.count("WIBWOB-DOS CHANGELOG") == 1, "CHANGELOG.TXT has it, with the command that shows it")
        R.check(d.j("find", text="changelog moth")["found"] if "found" in d.j("find", text="changelog moth") else "CHANGELOG" in d.ipc("find", text="changelog moth"), "and F9 finds that")
        d.ipc("open_night")
        d.person_keys("Down", "Down", "Down")
        d.person_keys("Down", "Down", "Down", "Down", "Down")
        R.check("made an app" in d.ipc("window_text", id=night_window(d)["id"]), "the window lists it")
        for _ in range(12):
            d.person_keys("Up")
        d.person_keys("Delete")
        R.check(len(d.j("night_state")["jobs"]) == 3, "Del on a heading does nothing")
        d.person_keys("Down", "Delete")
        R.check(wait(lambda: len(d.j("night_state")["jobs"]) == 2), "and on a job takes it off")
        d.person_text("t")
        R.check(wait(lambda: any(j["what"].startswith("tidy") for j in d.j("night_state")["jobs"])), "T puts the tidying back")
    finally:
        d.stop()


def closed():
    print("\n[closed] the desk was off at three in the morning")
    then = int(time.time()) - 30 * 3600
    d = desk("b", f"; by hand\n03:00 every tidy | {then}\n03:10 once app a tea timer | {then}\n03:20 every check\nnonsense\n04:00 every do open_terminal | {then}\n")
    try:
        R.check(wait(lambda: len(done(d)) == 2, 8), f"at the next start it does what was missed ({done(d)})")
        jobs_ = d.j("night_state")["jobs"]
        R.check([j["what"] for j in jobs_] == ["tidy", "check"] and not any(j["due"] for j in jobs_), "a job written by hand waits for its time, and a line that is no job is left out")
        w = wait(lambda: night_window(d))
        R.check(w and "tea timer" in d.ipc("window_text", id=w["id"]), "and the changelog is there at launch")
        d.person_keys("Up", "Up")
        R.check(d.j("night_state")["unread"] == 0, "once shown it is read")
        text = open(d.home + "/NIGHT.TXT").read()
        R.check(f"tidy | {then}" not in text, "it is written down as done")
        d.ipc("close_window", id=w["id"])
        d.stop()
        d.start()
        time.sleep(2.5)
        R.check(len(done(d)) == 2 and not night_window(d), "a second start does nothing twice and shows nothing again")
    finally:
        d.stop()


def person():
    print("\n[person] nobody is disturbed: it waits for quiet, and tells when somebody is there")
    skew = 50 - int(time.time()) % 60                         # ten seconds to the next minute
    d = desk("c", WWDOS_NIGHT_SKEW=str(skew), WWDOS_NIGHT_QUIET_MS="4000")
    try:
        ed = d.editor(2, 2, 40, 10, title="mine")
        now = int(time.time()) + skew
        d.ipc("night", action="add", at=time.strftime("%H:%M", time.localtime(now + 60 - now % 60)), what="check")
        R.check(not done(d), "a job is not done before its time")
        left = 60 - now % 60 + 1
        end = time.time() + left + 2
        while time.time() < end:                              # typing through the minute
            d.person_text("a")
            time.sleep(0.5)
        R.check(not done(d) and d.j("night_state")["jobs"][0]["due"], "while somebody types it waits")
        R.check(wait(lambda: done(d), 8), "when they stop it is done")
        R.check(not night_window(d), "and nothing opens while nobody is there")
        d.person_text("b")
        R.check(wait(lambda: night_window(d)), "with the next key the changelog comes")
        d.person_text("cd")
        time.sleep(0.4)
        R.check(d.text(ed)[0].rstrip().endswith("bcd"), f"and does not take the keys ({d.text(ed)[0][-12:]!r})")
    finally:
        d.stop()


if __name__ == "__main__":
    run_suite(R, {"jobs": jobs, "closed": closed, "person": person})
