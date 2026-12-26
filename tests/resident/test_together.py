#!/usr/bin/env python3
"""The desk features on one desk at once: the warm spot, the weather, undo, the layout check, came_back, Left for
you, the notebooks, pan, the mosh, a film and a workspace. Each has a suite of its own; this one asks whether they
stay out of each other's way. About 60 s, no model.

WWDOS_BIN picks the binary; TOGETHER_TEST_NAME the tmux and socket name.
"""
import json
import os
import re
import shutil
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from resident_lib import Desk, Results, no_model_env, run_suite, wait  # noqa: E402

R = Results()
NAME = os.environ.get("TOGETHER_TEST_NAME", "togethertest")
RATES = "threshold=5 half_life=600 notice=0.6 stretch=0.8 step_ms=80 stride=3 linger=600"
WIB = {"actor": "wib", "source": "resident"}
SECRET = "the kettle knows"
WATER = "▁▂▃▄▅▆▇≈"


def desk():
    shutil.rmtree(f"/tmp/wibwob_{NAME}.home", ignore_errors=True)
    return Desk(NAME, cols=130, rows=42, env={**no_model_env(), "WWDOS_SOUND_OUT": "null", "WWDOS_WARM": "1",
                                             "WWDOS_WARM_RATES": RATES, "WWDOS_AWAY_MS": "1500"})


def asleep(d, wid):
    return wait(lambda: (lambda s: s["doing"] == "asleep" and s["on"] == wid and s)(d.j("warm_spot")["scramble"]), 20)


def findings(d, *but):
    return [f for f in d.j("look_layout")["findings"] if f["kind"] not in ("free",) + but]


def of_type(d, t):
    return [w for w in d.state()["windows"] if w["type"] == t]


def owner_of(d, title):
    return next((w["owner"] for w in d.j("look_glance")["windows"] if w["title"] == title), None)


def choose(d, letter):
    for key in ("M-t", "d", letter):
        d.person_keys(key)
        time.sleep(0.3)


def rain_on_a_sleeper(d):
    print("\n[rain] Scramble asleep on a window in the rain")
    a = d.editor(5, 10, 50, 12, title="notes")
    d.ipc("send_text", id=a, content="the roof is tin")
    d.ipc("scramble_call", id=a)
    s = asleep(d, a)
    R.check(s and s["perch"] == "title", "she lies along the top of it")
    acts = d.j("came_back")["since"]
    d.j("weather", action="rain", rate=90, seed=4, clock=0)
    w = d.j("weather", action="step", n=200)
    R.check([x["id"] for x in w["windows"]] == [a], f"it rains on it: {w['says']}")
    time.sleep(0.4)
    rows, x, feet = d.screen(), s["x"], s["y"] + 1
    art = [" /ᐠ -w- ᐟ\\", "(        )∼∼", " \\______/"]
    R.check(all(c == " " or rows[feet - 2 + i][x + k] == c for i, row in enumerate(art) for k, c in enumerate(row)),
            "no drop and no pool covers her")
    R.check(any(c in WATER for c in rows[feet]), "and the pool lies on either side of her")
    R.check(findings(d) == [], f"the layout check has nothing to say: {[f['text'] for f in findings(d)]}")
    R.check(d.j("look_steps")["undo"] == [], "nothing that fell or walked is an undo step")
    everything = "".join(d.ipc(c) for c in ("look_glance", "look_changes", "window_text", "describe", "get_state"))
    everything += d.ipc("window_text", id=a) + d.ipc("describe", id=a)
    R.check(not any(c in everything for c in WATER), "the look commands do not see the water")
    now = d.j("came_back")
    R.check(not now["here"] and now["last_seen"] == "" and not any("scramble:" in c for c in now["since"]),
            f"neither she nor the rain is the person: {now['since']}")
    R.check(len(acts) <= len(now["since"]), "what the visitor did is still told")

    print("\n[pan] the camera moves with all of it there")
    before = d.windows()[a]
    d.ipc("pan_to", x=3, y=2)
    d.j("weather", action="step", n=2)
    time.sleep(0.4)
    s2 = d.j("warm_spot")["scramble"]
    R.check(s2["doing"] == "asleep" and (s2["x"], s2["y"]) == (s["x"] - 3, s["y"] - 2), f"she stays on her window: {s2['x']},{s2['y']}")
    R.check(d.j("get_weather")["windows"][0]["water"] > 5, "and the pool stays on it")
    R.check(d.j("look_steps")["undo"] == [], "a pan is no undo step")
    d.ipc("pan_home")
    R.check(d.windows()[a]["x"] == before["x"], "home again")

    print("\n[undo] a move with her on it")
    d.ipc("move_window", id=a, x=20, y=14, **WIB)
    time.sleep(0.8)
    d.j("weather", action="step", n=20)
    s3 = d.j("warm_spot")["scramble"]
    R.check(s3["on"] == a and s3["x"] == s["x"] + 15, "she rides along")
    steps = d.j("look_steps")["undo"]
    R.check(len(steps) == 1 and steps[0]["by"] == "wib", f"one step, wib's: {[x['what'] for x in steps]}")
    d.j("desk_undo", **WIB)
    R.check((d.windows()[a]["x"], d.windows()[a]["y"]) == (5, 10), "undone")

    print("\n[mosh] and out the other side")
    d.ipc("mosh_on")
    time.sleep(1.5)
    d.j("weather", action="step", n=20)
    d.ipc("mosh_off")
    time.sleep(1.0)
    R.check((d.windows()[a]["x"], d.windows()[a]["y"]) == (5, 10) and not of_type(d, "mosh_shard"), "the window is where it was")
    R.check(d.j("look_steps")["undo"] == [], "the mosh left no undo step")
    R.check(asleep(d, a), "she is asleep on it")
    d.j("weather", action="off")
    d.ipc("scramble_home")
    d.ipc("close_all")


def books(d):
    print("\n[books] a notebook and a sheet beside the rest")
    d.j("notebook", action="write", text=SECRET, **WIB)
    nb = d.j("open_notebook", who="wib", x=2, y=5)["id"]
    lv = d.j("open_leave", x=60, y=5)["id"]
    ed = d.editor(2, 24, 40, 10, title="ed")
    d.ipc("send_text", id=ed, content="hm")
    d.j("warm_window", id=ed, by=60)
    R.check(wait(lambda: "≈" in d.screen()[25][2:42], 5), f"the warm mark is in the editor's frame: {d.screen()[25][:44]}")
    asleep(d, ed)
    R.check(findings(d) == [], f"a closed notebook, a clean sheet and a marked window are no findings: {[f['text'] for f in findings(d)]}")
    d.ipc("move_window", id=lv, x=66, y=6, **WIB)
    time.sleep(0.8)
    d.j("desk_undo", **WIB)
    R.check(d.windows()[lv]["x"] == 60, "a window of one size can be put back like any other")
    d.j("leave", action="draw", text="hello", x=3, y=3, **WIB)
    R.check(findings(d) == [], f"nor is a drawing: {[f['text'] for f in findings(d)]}")
    d.j("notebook", action="open_cover", **WIB)
    d.j("weather", action="drizzle", seed=2, clock=0)
    d.j("weather", action="step", n=60)
    time.sleep(0.4)
    R.check(any(SECRET in r for r in d.screen()), "wib opened the cover on the desk")
    told = {c: d.ipc(c) for c in ("look_glance", "look_changes", "look_layout", "describe", "acts", "get_state", "came_back",
                                  "look_steps", "warm_spot", "get_weather", "person_events", "leave")}
    told.update({c + " id": d.ipc(c, id=nb) for c in ("window_text", "describe", "look_window")})
    R.check([c for c, r in told.items() if "kettle" in r] == [], "no command passes the page on")
    d.ipc("mosh_on")
    time.sleep(1.2)
    told = {c: d.ipc(c) for c in ("look_glance", "describe", "get_state", "look_layout", "mosh_status")}
    d.ipc("mosh_off")
    time.sleep(0.8)
    R.check([c for c, r in told.items() if "kettle" in r] == [], "nor while the mosh throws its pieces about")
    film = f"/tmp/wibwob_{NAME}.cast"
    d.j("desk_record", action="start", file=film)
    d.j("weather", action="step", n=10)
    time.sleep(0.8)
    d.j("desk_record", action="stop")
    shot = "".join(json.loads(line)[2] for line in open(film, encoding="utf-8").read().splitlines()[1:])
    R.check("kettle" not in shot and any(c in shot for c in WATER), "a film has the rain and not the page")
    os.remove(film)
    R.check("kettle" not in open(d.log, errors="replace").read(), "stderr does not hold it either")
    d.j("weather", action="off")

    print("\n[workspace] saved and opened with the new windows")
    path = f"/tmp/wibwob_{NAME}.workspace.json"
    d.ipc("move_window", id=lv, x=70, y=8)
    was = sorted((w["type"], w["title"], w["x"], w["y"], w["w"], w["h"]) for w in d.state()["windows"])
    R.check(d.ipc("export_state", path=path) == "ok", "saved")
    R.check("kettle" not in open(path).read(), "without the page")
    d.ipc("close_all")
    R.check(d.ipc("open_workspace", path=path) == "ok", "opened")
    now = sorted((w["type"], w["title"], w["x"], w["y"], w["w"], w["h"]) for w in d.state()["windows"])
    R.check(was == now, "every window is back where it was" + ("" if was == now else f": {was} {now}"))
    R.check(d.j("leave")["lines"][3] == "   hello", "the sheet still has its drawing")
    R.check(d.ipc("open_workspace", path=path) == "ok" and len(d.state()["windows"]) == len(was), "opening it over itself makes no second set")
    os.remove(path)
    d.ipc("close_all")


def menu(d):
    print("\n[menu] Tools > Desk things")
    def walk(items, trail=()):
        for m in items:
            yield trail + (m.get("name") or m.get("label") or "",), m
            yield from walk(m.get("items") or [], trail + (m.get("name") or m.get("label") or "",))
    src = "".join(open(os.path.join(os.path.dirname(__file__), "..", "..", "app", f), encoding="utf-8").read()
                  for f in ("came_back.cpp", "desk_undo.cpp", "desk_weather.cpp", "layout_check.cpp", "leave_window.cpp",
                            "notebook_window.cpp", "warm_spot.cpp"))
    labels = [m for line in re.findall(r"f\.menu = (.*?);\n", src) for m in re.findall(r'\{"([^"]*~[^"]*)", "', line)]
    letters = [re.search("~(.)~", m).group(1).lower() for m in labels]
    R.check(len(labels) >= 9 and len(set(letters)) == len(letters), f"every item has a letter of its own: {letters}")
    there = json.dumps(d.j("resident_menu"), ensure_ascii=False)
    R.check(all(m.replace("~", "").split("  ")[0] in there for m in labels), "and is in the menu")

    ed = d.editor(5, 10, 50, 12, title="under")
    d.ipc("send_text", id=ed, content="x")
    time.sleep(0.8)
    d.ipc("move_window", id=ed, x=9, y=12, **WIB)
    time.sleep(0.8)
    choose(d, "u")
    R.check(d.windows()[ed]["x"] == 5, "Undo")
    choose(d, "r")
    R.check(d.windows()[ed]["x"] == 9, "Redo")
    for letter, title in (("l", "Left for you"), ("y", "Layout check"), ("w", "While you were away"), ("n", "Wib's notebook")):
        choose(d, letter)
        R.check(wait(lambda: owner_of(d, title), 3) == "person", f"{title}, opened by the person")
    choose(d, "c")
    R.check(d.j("warm_spot")["scramble"]["called_by"] == "person", "Call Scramble is the person's call")
    choose(d, "h")
    R.check("at home" in d.j("warm_spot")["says"], "Send Scramble home")
    choose(d, "t")
    R.check(d.j("get_weather")["on"], "Weather on")
    choose(d, "t")
    R.check(not d.j("get_weather")["on"], "and off")
    d.ipc("close_all")

    print("\n[menu] a resident chooses an item")
    for mode in ("flow", "follow"):
        d.ipc("resident_mode", mode=mode, **WIB)
        d.queue("resident_menu", choose="Tools>Desk things>Left for you", **WIB)
        by = wait(lambda: owner_of(d, "Left for you"), 3)
        R.check(by == "wib", f"in {mode} it is the resident's own act, not the person's: {by}")
        d.ipc("close_all")
    d.ipc("resident_mode", mode="flow", **WIB)


def keys(d):
    print("\n[keys] Alt-Z and Alt-Y")
    a = d.editor(3, 3, 40, 10, title="a")
    time.sleep(0.8)
    d.ipc("move_window", id=a, x=30, y=12, **WIB)
    time.sleep(0.8)
    d.ipc("focus_window", id=a)
    d.person_type("abc")
    d.person_keys("M-z")
    time.sleep(0.5)
    R.check(d.windows()[a]["x"] == 3 and d.text(a) == ["abc"], f"undo the desk's step, not the editor's text: {d.text(a)}")
    d.person_keys("M-y")
    time.sleep(0.5)
    R.check(d.windows()[a]["x"] == 30, "and redo it")
    d.ipc("open_terminal", exec="cat -v", x=60, y=3, w=50, h=12)
    time.sleep(1.0)
    d.person_keys("M-z")
    time.sleep(0.2)
    d.person_keys("Enter")
    time.sleep(0.6)
    R.check("^[z" in d.ipc("terminal_read") and d.windows()[a]["x"] == 30, "a terminal's program gets its own Alt-Z")
    d.ipc("close_all")

    print("\n[frameless] a drawing with no frame has no warm mark on it")
    for bare in ("1", "0"):
        i = d.j("exec_command", name="open_primer", path="modules/wibwob-2026/primers/scramble-sitting.txt",
                x=20, y=10, w=40, h=12, frameless=bare, want_id=1)["id"]
        d.j("warm_window", id=i, by=60)
        if bare == "1":
            time.sleep(1.5)
            R.check(not any("≈" in r for r in d.screen()), "frameless: no mark")
            R.check(not d.j("look_layout", kind="title_cut")["findings"], "and no title to cut")
        else:
            R.check(wait(lambda: any("≈" in r for r in d.screen()), 5), "with a frame: the mark")
        d.ipc("close_all")

    print("\n[away] a walk while nobody is there")
    b = d.editor(60, 15, 40, 10, title="b")
    time.sleep(2.0)
    d.ipc("scramble_call", id=b, **WIB)
    asleep(d, b)
    d.j("weather", action="snow")
    time.sleep(1.0)
    c = d.j("look_back")
    R.check(not c["here"], "her walk and the snow are not the person")
    d.person_keys("Down")
    time.sleep(0.4)
    c = d.j("look_back")
    R.check(c["here"] and c["latest"]["how"] == "a key", "the key is")
    R.check(not any("scramble" in x.split(" ")[0] for x in c["latest"]["changes"]), f"what changed: {c['latest']['changes']}")
    d.j("weather", action="off")


if __name__ == "__main__":
    run_suite(R, {"rain": rain_on_a_sleeper, "books": books, "menu": menu, "keys": keys}, desk())
