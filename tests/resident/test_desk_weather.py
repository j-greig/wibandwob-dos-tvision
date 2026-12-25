#!/usr/bin/env python3
"""Desk weather tests: rain on title bars and nowhere inside a window, fronts, snow, and a clean end.

Starts its own desktop (tmux -L <name>, socket /tmp/wibwob_<name>.sock) and stops it after. No model is called.
Time is held (clock=0) and moved with action=step, so minutes of weather take milliseconds.

    WWDOS_BIN=build/app/wwdos python3 tests/resident/test_desk_weather.py     # about 15 s
"""
import json
import os
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from resident_lib import Desk, Results  # noqa: E402

R = Results()
NAME = os.environ.get("WEATHER_TEST_NAME", f"weathertest{os.getpid()}")
WATER = set("▁▂▃▄▅▆▇≈")
COLS, ROWS = 120, 40


def coloured(d):
    r = subprocess.run(["tmux", "-L", d.name, "capture-pane", "-p", "-N", "-e", "-t", d.name],
                       capture_output=True, text=True)
    return r.stdout


def same(d, before, what):
    """Compares the terminal's desk rows with an earlier capture, and says where they differ. The menu bar is left
    out: the face at its right end blinks."""
    now = coloured(d)
    where = [(y, a, b) for y, (a, b) in enumerate(zip(before.split("\n"), now.split("\n"))) if y and a != b]
    R.check(not where, what + (f": row {where[0][0]}\n    {where[0][1]!r}\n    {where[0][2]!r}" if where else ""))


def settle():
    time.sleep(0.3)   # a flush goes out at most every 17 ms; tmux needs a moment to parse it


def weather(d, action, **kv):
    return d.j("weather", action=action, **kv)


def steady(state):
    """The state without what depends on how often the screen was flushed."""
    return {k: v for k, v in state.items() if k not in ("cells_sent", "show_us")}


def on(state, wid):
    return next((w for w in state["windows"] if w["id"] == wid), None)


def rows_of(screen, w):
    """A window's rows on the screen: desk row 0 is screen row 1."""
    return [screen[w["y"] + 1 + r][w["x"]:w["x"] + w["w"]] for r in range(w["h"])]


def inside(screen, w):
    return [r[1:-1] for r in rows_of(screen, w)[1:-1]]


path = ":".join(p for p in os.environ["PATH"].split(":") if not os.path.exists(os.path.join(p, "claude")))
d = Desk(NAME, cols=COLS, rows=ROWS, env={"PATH": path, "WWDOS_SOUND_OUT": "null"}).start()
try:
    time.sleep(0.8)
    notes = d.editor(10, 6, 40, 9, title="notes")
    ledger = d.editor(30, 20, 50, 10, title="ledger")
    top = d.editor(84, 0, 30, 8, title="top")
    d.ipc("send_text", id=notes, content="the roof is tin")
    d.ipc("focus_window", id=ledger)
    settle()
    dry_screen, dry_colours = d.screen(), coloured(d)
    wins = d.windows()

    print("off until asked")
    s = d.j("get_weather")
    R.check(s["on"] is False and s["says"] == "the weather is off", "the weather is off at start")
    R.check(d.ipc("weather", action="step", n=1).startswith("err"), "step without weather is an error")
    for bad in ({"action": "hail"}, {"action": "front", "kind": "fog"}, {"action": "front", "from": "north"},
                {"action": "rain", "rate": 900}, {"action": "rain", "wind": 3}, {"action": "front", "ms": 5}):
        r = d.ipc("weather", **bad)
        R.check(r.startswith("err") and not d.j("get_weather")["on"], f"{bad} is refused and starts nothing: {r[:50]}")

    print("rain")
    d.ipc("look_glance", reader="t")
    d.ipc("look_changes", reader="t")
    study = d.ipc("look_study", x=0, y=0, w=COLS, h=30)
    glance = d.j("look_glance")["windows"]
    weather(d, "rain", seed=7, clock=0)
    first = weather(d, "step", n=160)
    settle()
    wet = d.screen()
    R.check(first["sky"] == "rain" and first["step"] == 160 and first["drops"] > 5, "rain falls")
    R.check(all(on(first, w) and on(first, w)["falling_on"] and on(first, w)["water"] > 1 for w in (notes, ledger, top)),
            "state: it rains on every window under the sky, and water lies on each")
    R.check("raining on" in first["says"] and "notes" in first["says"], f"in a sentence: {first['says']}")
    for wid in (notes, ledger):
        w = wins[wid]
        above = wet[w["y"]][w["x"]:w["x"] + w["w"]]
        R.check(sum(c in WATER for c in above) > w["w"] // 2, f"a pool stands on the title bar of {w['title']}: {above}")
    bar = rows_of(wet, wins[top])[0]
    R.check("≈" in bar and " top " in bar, f"with no row above it, the pool shows in the bar's line, never in the title: {bar}")
    R.check(all(inside(wet, wins[w]) == inside(dry_screen, wins[w]) for w in wins), "not one mark inside a window")
    R.check(all(re.search(r" %s " % wins[w]["title"], rows_of(wet, wins[w])[0]) for w in wins), "every title is whole")
    R.check(wet[0] == dry_screen[0] and wet[ROWS - 1] == dry_screen[ROWS - 1], "the menu bar and the status line stay dry")
    n = wins[notes]
    seen = set()
    for _ in range(12):
        weather(d, "step", n=3)
        time.sleep(0.06)
        sc = d.screen()
        for r in range(n["h"]):
            seen.add(sc[n["y"] + 1 + r][n["x"] - 1])
            seen.add(sc[n["y"] + 1 + r][n["x"] + n["w"]])
    R.check({"'", "."} <= seen, "water runs down the outside of the frame")

    print("the same seed")
    weather(d, "off")
    weather(d, "rain", seed=7, clock=0)
    again = weather(d, "step", n=160)
    R.check(steady(again) == steady(first), "the same seed and steps give the same weather")
    weather(d, "off")
    weather(d, "rain", seed=8, clock=0)
    R.check(steady(weather(d, "step", n=160)) != steady(first), "another seed does not")
    weather(d, "off")
    weather(d, "rain", seed=7, clock=0, rate=1)
    R.check(weather(d, "step", n=160)["water"] < first["water"] / 3, "a low rate rains less")

    print("the residents' senses")
    weather(d, "rain", seed=7)             # with time running
    time.sleep(1.5)
    ch = d.j("look_changes", reader="t")
    lists = [k for k, v in ch.items() if isinstance(v, list) and v]
    R.check(not lists, f"look_changes says nothing of the rain: {json.dumps(ch)[:200]}")
    R.check(d.ipc("look_study", x=0, y=0, w=COLS, h=30) == study, "look_study reads the desk without it")
    R.check(d.j("look_glance")["windows"] == glance, "look_glance is unchanged")
    s0 = d.j("get_weather")
    time.sleep(2)
    s1 = d.j("get_weather")
    ran = s1["step"] - s0["step"]
    R.check(15 <= ran <= 28, f"the clock moves it, a step each 80 ms ({ran} in 2 s)")
    each = (s1["cells_sent"] - s0["cells_sent"]) / max(1, ran)
    R.check(each < COLS * ROWS * 0.12, f"a step sends {each:.0f} of {COLS * ROWS} cells")

    print("windows that move")
    s = weather(d, "rain", seed=7, clock=0)
    s = weather(d, "step", n=200)
    had, drops = on(s, notes)["water"], s["drops"]
    d.ipc("pan", dx=3, dy=1)
    s = d.j("get_weather")
    R.check(on(s, notes)["water"] == had and s["drops"] == drops, "a pan keeps every pool where it lies")
    d.ipc("pan_home")
    d.ipc("move_window", id=notes, x=14, y=8)
    s = d.j("get_weather")
    R.check(not on(s, notes) or on(s, notes)["water"] == 0, "a moved window drops its pool")
    R.check(s["drops"] > drops + 5, f"which falls ({drops} drops, then {s['drops']})")
    d.ipc("move_window", id=notes, x=10, y=6)
    extra = d.editor(4, 26, 20, 6, title="brief")
    weather(d, "step", n=100)
    drops = d.j("get_weather")["drops"]
    d.ipc("close_window", id=extra)
    s = d.j("get_weather")
    R.check(on(s, extra) is None and s["drops"] > drops, "a closed window lets go of its water")

    print("a menu")
    d.ipc("focus_window", id=ledger)
    weather(d, "off")
    d.person_keys("M-f")
    time.sleep(0.4)
    menu = d.screen()
    d.person_keys("Escape")
    time.sleep(0.6)
    weather(d, "rain", seed=7, rate=80)
    time.sleep(2)
    d.person_keys("M-f")
    time.sleep(0.4)
    rained = d.screen()
    box = [r for r in range(1, ROWS) if any(ch in menu[r] for ch in "┌├└") and menu[r] != dry_screen[r]]
    last = max(box) if box else 0
    edge = max(menu[r].find("┐") for r in range(1, 3)) + 1
    R.check(last > 3 and all(menu[r][:edge] == rained[r][:edge] for r in range(1, last + 1)), "an open menu stays dry")
    d.person_keys("Escape")
    time.sleep(0.6)
    weather(d, "off")

    print("a front")
    s = weather(d, "front", kind="rain", seed=5, clock=0, ms=40000, **{"from": "west"})
    s = weather(d, "step", n=90)
    R.check(s["front"]["from"] == "west" and 0 < s["front"]["x1"] < COLS * 0.6, f"it comes in from the west: {s['front']}")
    R.check(on(s, notes) and not on(s, top), "the west windows get wet first")
    s = weather(d, "step", n=330)
    R.check(on(s, top) and on(s, top)["falling_on"] and not (on(s, notes) or {}).get("falling_on"),
            f"later it rains in the east and has stopped in the west: {s['says']}")
    s = weather(d, "step", n=2000)
    R.check(s["on"] is False and s["front"] is None, "it passes, the desk dries, and the weather is off again")
    settle()
    same(d, dry_colours, "the screen is as it was, colours too")
    s = weather(d, "front", kind="drizzle", seed=5, clock=0, ms=40000, **{"from": "east"})
    s = weather(d, "step", n=90)
    R.check(s["sky"] == "drizzle" and s["wind"] < 0 and s["front"]["x0"] > COLS * 0.4, "and one from the east")
    weather(d, "off")

    print("snow")
    weather(d, "snow", seed=3, clock=0)
    s = weather(d, "step", n=600)
    settle()
    lies = on(s, notes)
    R.check(lies["snow"] > 20 and lies["water"] == 0, f"snow settles on a title bar: {lies}")
    R.check(all(inside(d.screen(), wins[w]) == inside(dry_screen, wins[w]) for w in wins), "and inside no window")
    weather(d, "clear")
    s = weather(d, "step", n=100)
    R.check(on(s, notes)["snow"] < lies["snow"] and on(s, notes)["water"] > 0, "under a clear sky it melts into water")
    s = weather(d, "step", n=3000)
    R.check(s["on"] is False, "and is gone")

    print("weather of its own")
    s = weather(d, "own", seed=4, clock=0)
    kinds, spells = set(), 0
    for _ in range(80):
        s = weather(d, "step", n=250)
        kinds.add(s["sky"])
        spells += s["front"] is None
    R.check(s["own"] and s["on"] and len(kinds) >= 3 and spells > 5, f"front after front with clear spells between: {sorted(kinds)}")
    weather(d, "off")

    print("with a desk mosh, and in a film of the desk")
    d.ipc("mosh_tempo", bpm=0)
    settle()
    weather(d, "rain", seed=7)
    d.ipc("mosh_on", way="tear")
    d.ipc("mosh_screen", value="on")
    for _ in range(6):
        d.ipc("mosh_step", hits="kick,snare")
        time.sleep(0.2)
    R.check(d.j("get_weather")["on"] and d.alive(), "it rains through a mosh")
    d.ipc("mosh_panic")
    film = f"/tmp/{NAME}.cast"
    d.ipc("desk_record", action="start", file=film, fps=10)
    time.sleep(1.5)
    d.ipc("desk_record", action="stop")
    weather(d, "off")
    settle()
    same(d, dry_colours, "off, both leave the screen as it was, colours too")
    shot = "".join(json.loads(l)[2] for l in open(film, encoding="utf-8").read().splitlines()[1:])
    R.check(any(c in shot for c in WATER), "desk_record films the weather")
    os.remove(film)

    print("the person's menu")
    for key in ("M-t", "d", "t"):
        d.person_keys(key)
        time.sleep(0.4)
    s = d.j("get_weather")
    R.check(s["on"] and s["own"] and s["front"], f"Tools > Desk things > Weather sends a front: {s['says']}")
    for key in ("M-t", "d", "t"):
        d.person_keys(key)
        time.sleep(0.4)
    R.check(not d.j("get_weather")["on"], "and again takes it away")

    print("who may")
    d.ipc("resident_mode", mode="witness", actor="wit", source="resident")
    r = d.ipc("weather", action="rain", actor="wit", source="resident")
    R.check("refused" in r and not d.j("get_weather")["on"], "a witness may not make it rain")
    R.check(json.loads(d.ipc("get_weather", actor="wit", source="resident"))["on"] is False, "but may look at the sky")
finally:
    d.stop()
print(f"{R.passed} passed, {R.failed} failed")
sys.exit(1 if R.failed else 0)
