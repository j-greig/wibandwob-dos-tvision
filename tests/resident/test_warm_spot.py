#!/usr/bin/env python3
"""The warm spot (docs/warm-spot.md): warmth earned by use, the mark, Scramble's walk and sleep, her tune.

Starts its own silent desktops (tmux -L <name>, socket /tmp/wibwob_<name>.sock) and stops them after.
Binary: WWDOS_BIN or build-resident/app/wwdos. Name: WARM_TEST_NAME (default warmtest).

Usage:
    python3 tests/resident/test_warm_spot.py
"""

import ast
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, REPO, Results  # noqa: E402

NAME = os.environ.get("WARM_TEST_NAME", "warmtest")
FAST = "threshold=5 half_life=600 notice=0.6 stretch=0.8 step_ms=80 stride=3 linger=2"
R = Results()


def desk(suffix="", rates=FAST, **env):
    return Desk(NAME + suffix, cols=110, rows=32,
                env={"WWDOS_WARM": "1", "WWDOS_SOUND_OUT": "null", "WWDOS_WARM_RATES": rates, **env}).start()


def wait(d, want, timeout=15.0):
    """Polls warm_spot until want(state) holds; the last state either way."""
    t0 = time.time()
    while True:
        st = d.j("warm_spot")
        if want(st) or time.time() - t0 > timeout:
            return st
        time.sleep(0.04)


def asleep_on(wid):
    return lambda s: s["scramble"]["doing"] == "asleep" and s["scramble"]["on"] == wid


def warmth(st, wid):
    return next((w["warmth"] for w in st["windows"] if w["id"] == wid), 0)


def drawn_asleep(d, st):
    """Her sleeping rows where the state says she is. A space in her is see-through, so only her ink is compared."""
    time.sleep(0.2)
    rows, x, feet = d.screen(), st["scramble"]["x"], st["scramble"]["y"] + 1   # the menu bar is row 0
    art = [" /ᐠ -w- ᐟ\\", "(        )∼∼", " \\______/"]
    return all(feet - 2 + i < len(rows) and all(c == " " or rows[feet - 2 + i][x + k] == c for k, c in enumerate(row))
               for i, row in enumerate(art))


def poses():
    print("\n[poses] she is copied, not redrawn")
    src = open(os.path.join(REPO, "app", "warm_spot.cpp"), encoding="utf-8").read()
    for name, primer in (("kAsleep", "scramble-asleep"), ("kSitting", "scramble-sitting"),
                         ("kTail", "scramble-blinking-tail-anim")):
        body = re.search(r"const %s =\n(.*?);\n" % name, src, re.S).group(1)
        text = "".join(ast.literal_eval(x.strip()) for x in body.splitlines())
        canon = open(os.path.join(REPO, "modules", "wibwob-2026", "primers", primer + ".txt"), encoding="utf-8").read()
        R.check(text == canon, f"{name} is {primer}.txt, byte for byte")


def warmth_and_walk():
    d = desk()
    try:
        a = d.editor(4, 8, 46, 12, "notes")
        b = d.editor(56, 14, 44, 12, "letter")

        print("\n[warmth] earned by use, one window at a time")
        st = d.j("warm_spot")
        R.check(st["warm"] == "" and st["scramble"]["doing"] == "away", f"a new desk is cold: {st['says']}")
        for _ in range(3):
            d.ipc("send_text", id=b, content="a page of words", actor="wob", source="resident")
            time.sleep(1.1)
        st = d.j("warm_spot")
        R.check(st["warm"] == b, f"a resident's acts warm its window: {st['windows']}")
        R.check(st["windows"][0]["by"] == "wob", "the state names who used it last")

        print("\n[mark] one character on the warm frame")
        time.sleep(0.2)
        s = d.screen()
        R.check(s[15][62] == "≈" and sum(l.count("≈") for l in s) == 1, f"one mark, on letter's frame: {s[15][54:80]!r}")

        print("\n[walk] she comes in from the far side, a few cells at a time")
        st = wait(d, lambda s: s["scramble"]["doing"] == "walking")
        seen = [(st["scramble"]["steps"], st["scramble"]["x"])]
        while st["scramble"]["doing"] == "walking" and len(seen) < 400:
            st = d.j("warm_spot")
            if st["scramble"]["steps"] != seen[-1][0]:
                seen.append((st["scramble"]["steps"], st["scramble"]["x"]))
        R.check(seen[0][1] == 3 * seen[0][0] - 11, f"from beyond the left edge: {seen[0][0]} steps took her to {seen[0][1]}")
        R.check(len(seen) > 15 and all(0 <= q[1] - p[1] <= 3 * (q[0] - p[0]) for p, q in zip(seen, seen[1:])),
                f"{len(seen)} places seen, never more than 3 cells a step")
        st = wait(d, asleep_on(b))
        R.check(asleep_on(b)(st) and st["scramble"]["perch"] == "title", f"asleep: {st['says']}")
        R.check(st["scramble"]["y"] == 13 and drawn_asleep(d, st), "in her canon sleeping pose, on the row above the title bar")
        R.check(d.focused() == b, "no focus changed for her")

        print("\n[bound] she goes where the window goes, and under what goes over it")
        d.ipc("move_window", id=b, x=50, y=16)
        time.sleep(1.3)
        st = d.j("warm_spot")
        R.check(asleep_on(b)(st) and st["scramble"]["y"] == 15 and drawn_asleep(d, st), "the window moved with her asleep on it")
        c = d.editor(48, 8, 60, 20, "over")
        time.sleep(0.4)
        s = "\n".join(d.screen())
        R.check("-w-" not in s and "≈" not in s, "a window in front hides her and the mark")
        d.ipc("close_window", id=c)

        print("\n[person] the person's keys warm another; the spot moves when it is warmer")
        h0 = warmth(d.j("warm_spot"), a)
        d.person_mouse("down", 20, 14)
        d.person_mouse("up", 20, 14)
        t0 = time.time()
        while time.time() - t0 < 3:
            d.person_type("the cat ")
        st = d.j("warm_spot")
        gained = warmth(st, a) - h0
        R.check(2 <= gained <= 5, f"a click and 3 s of fast typing are worth about 4: {gained:.1f}")
        R.check(st["warm"] == b and asleep_on(b)(st), "she sleeps on while letter is still the warmest")
        r = d.j("warm_window", id=a, by=40, actor="wib", source="resident")
        R.check(r["warm"] == a, f"a resident warms a window by hand: {r}")
        doings = []
        t0 = time.time()
        while time.time() - t0 < 12 and not asleep_on(a)(st):
            st = d.j("warm_spot")
            if not doings or doings[-1] != st["scramble"]["doing"]:
                doings.append(st["scramble"]["doing"])
            time.sleep(0.03)
        R.check(doings == ["asleep", "waking", "walking", "settling", "asleep"], f"in her own time: {doings}")
        R.check(asleep_on(a)(st) and drawn_asleep(d, st), "and sleeps on notes")

        print("\n[put down] the window under her closes")
        d.ipc("warm_window", id=b, by=-100)
        d.ipc("close_window", id=a)
        st = wait(d, lambda s: s["scramble"]["doing"] == "being put down", 3)
        y0 = st["scramble"].get("y")
        R.check(st["scramble"]["doing"] == "being put down", f"she is held: {st['says']}")
        st = wait(d, lambda s: s["scramble"]["doing"] == "asleep")
        R.check(st["scramble"]["on"] == "" and st["scramble"]["perch"] == "desk" and st["scramble"]["y"] > y0,
                f"let down to the desk (row {y0} to {st['scramble']['y']}) and asleep again")
        R.check(drawn_asleep(d, st), "still there to see")

        print("\n[call] a resident calls her; she stays a while")
        r = d.j("scramble_call", id=b, actor="wib", source="resident")
        R.check(r["ok"] and d.j("warm_spot")["scramble"]["called_by"] == "wib", f"called: {r['says']}")
        st = wait(d, asleep_on(b))
        R.check(asleep_on(b)(st) and st["warm"] == "", "she came to a cold window")
        st = wait(d, lambda s: s["scramble"]["called_to"] == "", 6)
        R.check(st["scramble"]["called_to"] == "" and st["scramble"]["on"] == b, "nothing else is warm, so she stays")

        print("\n[acts] what she did is in the log, and never warms a window")
        acts = [x["what"] for x in d.j("acts", limit=400)["acts"] if x["actor"] == "scramble"]
        for w in ("comes in and walks to", "lies down on", "is put down gently"):
            R.check(any(w in x for x in acts), f"log has: {w}")
        R.check(warmth(d.j("warm_spot"), b) < 1, "letter is cold under her")

        print("\n[home] sent home, and swept off")
        d.ipc("scramble_home")
        d.ipc("warm_window", id=b, by=50)
        time.sleep(1.5)
        R.check(d.j("warm_spot")["scramble"]["doing"] == "away" and "scramble-on-the-desk" not in d.ipc("sprite_state"),
                "at home she stays home, whatever is warm")
        d.ipc("scramble_call")
        st = wait(d, asleep_on(b))
        R.check(asleep_on(b)(st), "called with no id, she comes to the warm spot")
        d.ipc("warm_rates", notice=3)   # so that she is still away when the next checks look
        d.ipc("sprite_clear")
        st = wait(d, lambda s: s["scramble"]["doing"] == "away", 4)
        R.check(st["scramble"]["doing"] == "away", "sprite_clear sends her off, and the state says so")

        print("\n[witness] a witness watches and does not walk")
        d.ipc("resident_mode", who="scramble", mode="witness", actor="scramble", source="resident")
        d.ipc("warm_rates", notice=0.6)
        time.sleep(1.5)
        R.check(d.j("warm_spot")["scramble"]["doing"] == "away", "she stays where she is")
        d.ipc("resident_mode", who="scramble", mode="flow", actor="scramble", source="resident")

        print("\n[one cat] her own window")
        wait(d, lambda s: s["scramble"]["doing"] == "walking")
        d.ipc("open_scramble")
        st = wait(d, lambda s: s["scramble"]["doing"] == "in her window", 3)
        R.check(st["scramble"]["doing"] == "in her window" and "scramble-on-the-desk" not in d.ipc("sprite_state"),
                f"while it is open she is in it: {st['says']}")
        R.check(d.ipc("scramble_call", id=b).startswith("err"), "and cannot be in two places")

        d.ipc("open_scramble")   # small, tall, closed
        d.ipc("open_scramble")
        st = wait(d, asleep_on(b))
        R.check(asleep_on(b)(st), "closed, she comes out again")

        print("\n[rates] checked before any is set")
        R.check(d.ipc("warm_rates", threshold=9, stride=0).startswith("err stride") and
                d.j("warm_rates")["rates"]["threshold"] == 5, "a bad rate sets none")
        R.check(d.ipc("warm_window", id="w99").startswith("err") and d.ipc("warm_window", id=b, by="hot").startswith("err"),
                "no such window, no such warmth")
        R.check(d.alive(), "the desktop is up")
    finally:
        d.stop()


def decay_corner_ega():
    d = desk("b", "threshold=10 half_life=1.5 notice=0.3 stretch=0.3 step_ms=20 stride=12", WWDOS_THEME="ega")
    try:
        print("\n[decay] warmth leaves; EGA; a window at the top of the desk")
        a = d.editor(0, 0, 108, 29, "full")
        d.ipc("warm_window", id=a, by=100)
        time.sleep(0.3)
        s = d.screen()
        R.check(s[1][6] == "≈", f"the mark reads in EGA: {s[1][:20]!r}")
        st = wait(d, asleep_on(a))
        R.check(st["scramble"]["perch"] == "corner" and drawn_asleep(d, st), f"no room above: {st['says']}")
        h0, t0 = warmth(st, a), time.time()
        time.sleep(1.5)
        st = d.j("warm_spot")
        want = h0 * 0.5 ** ((time.time() - t0) / 1.5)
        R.check(abs(warmth(st, a) - want) < 0.15 * want + 0.3, f"half in a half-life: {h0} to {warmth(st, a)}")
        st = wait(d, lambda s: s["warm"] == "", 8)
        time.sleep(0.2)
        R.check(st["warm"] == "" and not any("≈" in l for l in d.screen()), "cold: no spot, no mark")
        R.check(asleep_on(a)(d.j("warm_spot")), "she sleeps on where it was")
    finally:
        d.stop()


def tune():
    d = desk("c")
    try:
        print("\n[tune] once, when she arrives")
        a = d.editor(4, 8, 46, 12, "notes")
        b = d.editor(56, 14, 44, 12, "letter")
        d.ipc("warm_window", id=a, by=30)
        R.check(d.j("hear", seconds=60)["heard"] == [], "nothing before she comes")
        wait(d, asleep_on(a))
        st = wait(d, lambda s: not s["tune"]["playing"], 8)
        heard = d.j("hear", seconds=60)["heard"]
        notes = [h["note"] for h in heard if h["patch"] == "chip"]
        R.check(st["tune"]["played"] == 1 and notes[:3] == ["E-5", "C-5", "G-4"] and notes[-1] == "C-5",
                f"a resident hears it: {' '.join(notes)}")
        R.check(heard and all(h["who"] == "scramble" for h in heard), "and hears that it is hers")
        loud = max(h["level"] for h in heard)

        d.ipc("warm_window", id=b, by=70)
        wait(d, asleep_on(b))
        R.check(d.j("warm_spot")["tune"]["played"] == 1, "a new spot soon after brings no tune")
        d.ipc("warm_rates", tune_rest=1)
        n = len(d.j("hear", seconds=60)["heard"])
        d.ipc("warm_window", id=a, by=70)
        d.ipc("warm_window", id=b, by=-50)
        st = wait(d, asleep_on(a))
        st = wait(d, lambda s: not s["tune"]["playing"], 8)
        more = d.j("hear", seconds=60)["heard"][n:]
        R.check(st["tune"]["played"] == 2 and more and max(h["level"] for h in more) < loud * 0.6,
                "after a long rest a new spot brings it softly")
        r = d.j("open_tracker", track="scramble-theme")
        R.check(r["ok"] and r["title"] == "scramble", "it opens in the tracker like any song")
    finally:
        d.stop()


def off():
    d = desk("d", WWDOS_WARM="0")
    try:
        print("\n[off] WWDOS_WARM=0")
        a = d.editor(4, 8, 46, 12, "notes")
        R.check(d.ipc("warm_window", id=a, by=90).startswith("err") and d.j("warm_spot")["on"] is False, "says it is off")
    finally:
        d.stop()
    d = desk("d", WWDOS_SCRAMBLE_TUNE="0")
    try:
        a = d.editor(4, 8, 46, 12, "notes")
        d.ipc("warm_window", id=a, by=90)
        st = wait(d, asleep_on(a))
        R.check(asleep_on(a)(st) and d.j("hear", seconds=60)["heard"] == [], "WWDOS_SCRAMBLE_TUNE=0: she comes in silence")
    finally:
        d.stop()


if __name__ == "__main__":
    poses()
    warmth_and_walk()
    decay_corner_ega()
    tune()
    off()
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)
