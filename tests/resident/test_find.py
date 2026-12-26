#!/usr/bin/env python3
"""The find box and tidy (docs/find.md): plain questions with known answers, the box itself, what a visitor may see.

    WWDOS_BIN=build/app/wwdos python3 tests/resident/test_find.py [questions box tidy]

Starts its own desktops (tmux -L findtest, or FIND_TEST_NAME). About 20 s, no model.
"""
import os
import shutil
import time

from resident_lib import Desk, Results, run_suite, wait

NAME = os.environ.get("FIND_TEST_NAME", "findtest")
R = Results()
DAY = 86400


def fill(home, papers):
    shutil.rmtree(home, ignore_errors=True)
    for d in ("APPS", "TAPES", "FORKS", "WIB", "WOB"):
        os.makedirs(f"{home}/{d}")
    os.makedirs(papers)

    def put(path, text, days=0):
        with open(path, "w") as f:
            f.write(text)
        t = time.time() - days * DAY
        os.utime(path, (t, t))
    put(f"{home}/APPS/shopping.app", "app Shopping\nlist things\nshow things 5\n", 90)
    put(f"{home}/APPS/shopping.kept", "things:\n- food for the snail\n- candles\n", 3)
    put(f"{home}/APPS/tea-timer.app", "app Tea timer\nabout Times a pot of tea.\ntext tea\n", 90)
    put(f"{home}/APPS/bread.app", "app Bread\nabout When to turn the loaf.\ntext bread\n", 1)
    put(f"{home}/TAPES/the-crash.cast", '{"version": 2, "width": 80, "height": 25}\n[0.1, "o", "secretscreenword"]\n[1.0, "m", "here it falls over"]\n', 1)
    put(f"{home}/TAPES/old-one.cast", '{"version": 2, "width": 80, "height": 25}\n[0.1, "m", "harbour lights"]\n', 200)
    put(f"{home}/WIB/NOTE.TXT", "i left the lamp on for the moth\n", 1)
    put(f"{home}/WOB/NOTE.TXT", "Counted forty windows. The moth was one of them.\n", 0)
    put(f"{home}/NOTEBOOK", "the private zebra\n")
    put(f"{papers}/harbour.md", "# The harbour\n\nBoats, mostly. A ledger of tides.\n", 40)
    put(f"{papers}/recipe.txt", "Baking: two cups of flour, water, patience.\n", 2)


def start():
    d = Desk(NAME, cols=120, rows=40, env={"WWDOS_FIND": f"/tmp/wibwob_{NAME}.papers"})
    shutil.rmtree(f"/tmp/wibwob_{NAME}.papers", ignore_errors=True)
    fill(d.home, f"/tmp/wibwob_{NAME}.papers")
    d.start()
    return d


QUESTIONS = (("the list with the snail", "app", "Shopping"), ("where did I write about tides", "file", "harbour.md"), ("tea timer", "app", "Tea timer"), ("the crash tape", "tape", "the-crash"),
             ("recording where it falls over", "tape", "the-crash"), ("what did wib write", "note", "WIB's NOTE.TXT"), ("harbor", "file", "harbour.md"), ("bake", "file", "recipe.txt"), ("snial", "app", "Shopping"),
             ("moth yesterday", "note", "WIB's NOTE.TXT"), ("what did we say about the ghost ship", "post", "general, pat"), ("the window about lemons", "window", "lemons"), ("app for bread", "app", "Bread"),
             ("how do I make it rain", "type", None), ("open the mycelium", "type", "mycelium"), ("harbour tape", "tape", "old-one"), ("shopp", "app", "Shopping"))


def questions():
    d = start()
    try:
        d.ipc("board_post", topic="general", by="pat", actor="pat", text="the ghost ship came in again last night")
        e = d.editor(2, 2, 40, 8, title="lemons")
        d.ipc("send_text", id=e, content="six lemons and a spoon")
        for text, kind, title in QUESTIONS:
            r = d.j("find", text=text)["found"]
            got = [(x["kind"], x["title"]) for x in r[:3]]
            R.check(r and r[0]["kind"] == kind and (title is None or r[0]["title"] == title), f"{text!r}: {got[:1]}" + ("" if r and r[0]["kind"] == kind and title in (None, r[0]["title"]) else f" of {got}, wanted {(kind, title)}"))
        R.check(d.j("find", text="the list with the snail")["found"][0]["line"] == "- food for the snail", "with the line that has it")
        R.check(d.j("find", text="xylophone")["found"] == [], "nothing is found of what is not there")
        R.check(not any("zebra" in x["line"] or x["kind"] == "notebook" for x in d.j("find", text="private zebra")["found"]), "the notebook is not looked in")
        R.check(d.j("find", text="secretscreenword")["found"] == [], "nor the pictures on a tape")
        shared = d.j("find", text="snail harbour ship lemons", where="open")["found"]
        R.check(shared and {x["kind"] for x in shared} <= {"post", "window", "type", "command"}, f"where=open keeps to what anybody may read: { {x['kind'] for x in shared} }")
        newest = d.j("find", text="")["found"]
        R.check(newest and newest[0]["kind"] in ("window", "post", "note"), "with nothing asked, the newest")
        before = [x["title"] for x in d.j("find", text="app")["found"] if x["kind"] == "app"]
        for _ in range(3):
            d.ipc("open_app", called="tea-timer")
        after = [x["title"] for x in d.j("find", text="app")["found"] if x["kind"] == "app"]
        R.check(before.index("Tea timer") > after.index("Tea timer") == 0, f"what is used comes up: {before}, then {after}")
        t = time.time()
        for _ in range(20):
            d.ipc("find", text="snail harbour")
        R.check(time.time() - t < 1.5, f"quick: {(time.time() - t) * 50:.0f} ms each")
        for text in ("%", "\" OR 1=1", "é漢字", "a" * 1900, "the of and"):
            R.check(d.ipc("find", text=text).startswith("{"), f"odd words do no harm: {text[:12]!r}")
    finally:
        d.stop()


def box():
    d = start()
    try:
        d.person_keys("F9")
        R.check(wait(lambda: any(w["type"] == "find" for w in d.windows().values()), 2), "F9 opens the box")
        w = d.focused()
        d.person_type("snail")
        R.check(wait(lambda: any("food for the snail" in r for r in d.screen()), 2), "typing finds")
        d.person_keys("Enter")
        R.check(wait(lambda: [x["type"] for x in d.windows().values()] == ["app"], 2), "Enter opens it and the box goes away")
        d.person_keys("F9")
        d.person_text("moth")
        R.check(wait(lambda: sum("NOTE.TXT" in r for r in d.screen()) == 2, 2), "both notes have the moth")
        d.person_keys("Down")
        d.person_keys("Enter")
        R.check(wait(lambda: any(x["type"] not in ("app", "find") for x in d.windows().values()), 2), f"the second one opens: {[x['type'] for x in d.windows().values()]}")
        d.person_keys("F9")
        d.person_type("zzz")
        d.person_keys("Escape")
        time.sleep(0.3)
        R.check(any(x["type"] == "find" for x in d.windows().values()), "Esc clears the words first")
        d.person_keys("Escape")
        R.check(wait(lambda: not any(x["type"] == "find" for x in d.windows().values()), 2), "and then shuts it")
        R.check(d.alive() and w, "the desk is still running")
    finally:
        d.stop()


def tidy():
    d = start()
    try:
        have = lambda: sorted(os.path.relpath(os.path.join(p, f), d.home) for p, _, fs in os.walk(d.home) for f in fs if any(x in p for x in ("APPS", "TAPES", "ARCHIVE")))  # noqa: E731
        was = have()
        plan = d.j("tidy")["files"]
        R.check(plan == ["APPS/tea-timer.app", "TAPES/old-one.cast"], f"it would put away what nobody touched: {plan}")
        R.check(have() == was, "a plan moves nothing")
        R.check(d.j("tidy", action="do")["files"] == plan and "ARCHIVE/APPS/tea-timer.app" in have(), "it does what the plan said")
        r = d.j("find", text="tea timer")["found"][0]
        R.check(r["title"] == "Tea timer" and r.get("away"), "what is put away is still found")
        R.check(d.j("tidy", action="back")["files"] == plan and have() == was, "and all of it comes back")
        d.j("tidy", action="do")
        d.person_keys("F9")
        d.person_type("tea timer")
        time.sleep(0.2)
        d.person_keys("Enter")
        R.check(wait(lambda: any(x["type"] == "app" for x in d.windows().values()), 2) and "APPS/tea-timer.app" in have(), "opened from the box, it goes back on its shelf")
        R.check(d.ipc("tidy", action="burn").startswith("err"), "there is no burning")
    finally:
        d.stop()


if __name__ == "__main__":
    run_suite(R, {"questions": questions, "box": box, "tidy": tidy})
