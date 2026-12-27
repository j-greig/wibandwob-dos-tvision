#!/usr/bin/env python3
"""Niff's garden and the door (docs/garden-and-door.md).

Starts its own desktops (tmux -L <name>, socket /tmp/wibwob_<name>.sock), silent and without a model.
GARDEN_TEST_NAME names them. The garden's clock is run fast by WWDOS_GARDEN_SCALE where a test waits for the sprout.

    WWDOS_BIN=build/app/wwdos python3 tests/resident/test_garden_door.py [canon] [slow] [sprout] [door] [places]
"""
import json
import os
import shutil
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from resident_lib import REPO, Desk, Results, no_model_env, run_suite, wait  # noqa: E402

R = Results()
NAME = os.environ.get("GARDEN_TEST_NAME", f"gardentest{os.getpid()}")
SPROUT = [",", ")", "(", ")", "(", ")", "'"]
DAY = 86400


def desk(keep=False, **env):
    d = Desk(NAME, cols=120, rows=36, env={**no_model_env(), "WWDOS_SOUND_OUT": "null", **env})
    if not keep:
        shutil.rmtree(d.home, ignore_errors=True)
    return d.start()


def read(path):
    with open(os.path.join(REPO, path), encoding="utf-8") as f:
        return f.read()


def stem(rows):
    """The sprout's characters in a garden's rows, soil up: the column two thirds along, above the three rows of soil."""
    x = 36 * 2 // 3
    out = []
    for row in reversed(rows[:9]):
        c = row[x:x + 1].strip()
        if not c:
            break
        out.append(c)
    return out


def heard(d, wid, seconds=60):
    return d.j("hear", window=wid, seconds=seconds)


def canon():
    niff = read("modules/wibwob-2026/primers/being-niff-small.txt").split("\n")
    code = read("app/garden.cpp")
    R.check(all(f'"{row}"' in code for row in niff if row), "Niff is the canon drawing, whole")
    for slug in ("castle", "library"):
        head, picture = read(f"places/{slug}.place").split("---\n", 1)
        art = next(l[5:] for l in head.split("\n") if l.startswith("art: "))
        R.check(picture == read(art), f"{slug}: the picture is the whole of {art}")
    gate = json.loads(read("tools/door/disks/GATE/GAME.JSON"))["rooms"]["doorway"]["art"]
    R.check(read("places/gate.place").split("---\n", 1)[1].rstrip("\n").split("\n") == gate, "gate: the picture is the disk's doorway")


def slow():
    d = desk()
    try:
        s = d.j("garden")
        R.check(s["report"] == "nothing yet" and not s["dug"] and s["id"] == "", "before anybody looked: nothing yet")
        R.check(not os.path.exists(d.home + "/GARDEN.TXT"), "reading the state digs nothing")
        wid = d.j("open_garden")["id"]
        s = d.j("garden")
        R.check(s["id"] == wid and s["dug"] and s["sprouts"] == 0 and s["height"] == 0, "opened: the soil is dug, no sprout")
        R.check(d.j("open_garden")["id"] == wid, "there is one garden: opening it again gives the same window")
        R.check("nothing yet" in d.text(wid)[-1] and stem(d.text(wid)) == [], "the window says nothing yet")
        R.check(wait(lambda: any("₍ᐢ..ᐢ₎" in row for row in d.screen()), 3), "Niff is on the screen")
        bed = read(d.home + "/GARDEN.TXT")
        for key in ("Enter", "Space", "g", "Up"):
            d.person_keys(key)
        R.check(d.ipc("garden", action="water").startswith("err"), "there is no command to water it")
        # Rain on the window's title bar is told, and grows nothing.
        d.j("weather", action="rain", rate=200, seed=3)
        s = wait(lambda: (lambda g: g if g["rained_s_ago"] is not None else None)(d.j("garden")), 12)
        R.check(s and "it rained on the garden" in s["says"], "rain on the window: it rained on the garden")
        R.check(s and s["height"] == 0 and s["age_s"] < 60, "and nothing grew faster")
        d.j("weather", action="off")
        now = read(d.home + "/GARDEN.TXT")
        R.check([l for l in bed.split("\n") if l.startswith("dug")] == [l for l in now.split("\n") if l.startswith("dug")],
                "keys and rain leave the day it was dug alone")
        # The garden goes on while the desk is off: a bed dug six days ago has two characters of sprout.
        d.stop()
        time.sleep(2)
        with open(d.home + "/GARDEN.TXT", "w") as f:
            f.write(f"dug {time.time() - 6 * DAY:.3f}\nrained 0\nhummed 0\n")
        d = desk(keep=True)
        s = d.j("garden")
        R.check(s["height"] == 2 and s["age"] == "6 days", "a restart six days on: two characters")
        with open(d.home + "/GARDEN.TXT") as f:
            R.check("dug" in f.read(), "the file is still there")
        d.stop()
        time.sleep(2)
        with open(d.home + "/GARDEN.TXT", "w") as f:
            f.write(f"dug {time.time() - 900 * DAY:.3f}\n")
        d = desk(keep=True)
        s = d.j("garden")
        R.check(s["height"] == 7 and s["sprouts"] == 1, "years on: one sprout, seven characters, and no more")
    finally:
        d.stop()
        time.sleep(1)


def sprout():
    d = desk(WWDOS_GARDEN_SCALE=str(DAY))   # a day a second
    try:
        wid = d.j("open_garden")["id"]
        heights = []
        t0 = time.time()
        while time.time() - t0 < 14:
            h, rows = d.j("garden")["height"], d.text(wid)
            if not heights or heights[-1] != h:
                heights.append(h)
            if stem(rows) not in (SPROUT[:h], SPROUT[:h + 1]):   # it may have grown between the two reads
                R.check(False, f"the sprout is {stem(rows)} at height {h}")
                break
            time.sleep(0.2)
        R.check(len(heights) > 3 and heights == list(range(len(heights))), f"it grows one character at a time: {heights}")
        s = d.j("garden")
        R.check(s["sprouts"] == 1 and s["report"] == "one sprout", "one sprout")
        h = heard(d, wid)
        notes = [n for n in h["heard"] if n["who"] == "niff"]
        R.check(s["hums"] >= 1 and len(notes) >= 3 and s["hummed_s_ago"] is not None, "Niff hums, and hear gives the notes")
        R.check(all(n["patch"] == "hum" and n["level"] < 0.2 for n in notes), "softly")
        R.check(wait(lambda: any("~" in r for r in d.text(wid)), 8), "a ~ goes up from the hum")
        # The door shows the same bed.
        door = d.j("open_door", place="garden", open=1)["id"]
        a, b = d.j("garden"), d.j("door", id=door)["garden"]
        R.check(abs(a["age_s"] - b["age_s"]) < DAY and b["height"] - a["height"] in (0, 1), "a door onto the garden: the same garden")
        d.ipc("close_window", id=wid)
        R.check(d.j("garden")["id"] == "" and d.alive(), "the garden's window can close")
        n = d.j("garden")["hums"]
        R.check(wait(lambda: d.j("garden")["hums"] > n, 12), "Niff still hums while the door is open")
        wait(lambda: heard(d, door, 5)["heard"], 5)
        d.j("door", action="close", id=door)
        time.sleep(1)
        n = d.j("garden")["hums"]
        R.check(not heard(d, door, 1)["sounding"], "the door closes on the hum")
        time.sleep(6)
        R.check(d.j("garden")["hums"] == n, "and nobody hums to an empty desk")
    finally:
        d.stop()
        time.sleep(1)


def door():
    d = desk(WWDOS_DOOR_HOUR="12")
    try:
        R.check(d.j("door")["id"] == "" and not d.j("door")["open"], "no door on the desk yet")
        wid = d.j("open_door", place="grate", x=10, y=2)["id"]
        s = d.j("door")
        R.check(s["id"] == wid and not s["open"] and "picture" not in s and "the grate" in s["says"], "a closed door tells its plate and no more")
        R.check(any("│ the grate │" in r for r in d.text(wid)) and any("╔════" in r for r in d.text(wid)), "a door in box characters with a nameplate")
        time.sleep(1)
        R.check(not heard(d, wid)["heard"], "and it is quiet")
        d.person_keys("Enter")
        s = wait(lambda: (lambda x: x if x["open"] else None)(d.j("door")), 5)
        R.check(s and any("╪╪╪" in r for r in s["picture"]), "Enter opens it: the grate is behind it")
        R.check(s and s["sounds"] == ["drip", "frogs"], "and the state names its sounds")
        got = wait(lambda: (lambda n: n if {x["patch"] for x in n} == {"drip", "frogs"} else None)(heard(d, wid)["heard"]), 12)
        R.check(got and all(x["who"] == "the grate" for x in got), "hear window= gives the drip and the frogs, by the grate")
        R.check(d.windows()[wid]["title"] == "the grate", "the frame carries the place's name")
        d.j("door", action="to", place="castle")
        time.sleep(1)
        n = heard(d, wid)
        R.check(any(x["patch"] == "wind" for x in n["sounding"]), "to place=castle: its wind sounds")
        s = d.j("door", action="close")
        time.sleep(3)
        R.check(not s["open"] and not heard(d, wid, 1)["sounding"], "closed: the long wind stops too")
        count = len(heard(d, wid)["heard"])
        d.person_keys("Right")
        R.check(wait(lambda: d.j("door")["place"] == "courtyard", 4), "the arrow keys turn it onto the next place")
        d.person_mouse("down", 30, 12)
        d.person_mouse("up", 30, 12)
        s = wait(lambda: (lambda x: x if x["open"] else None)(d.j("door")), 5)
        R.check(s and s["place"] == "courtyard", "a click opens it")
        R.check(s and any(r.find("░░░░░░") == 17 for r in s["picture"]), "at noon the warm spot is in the middle")
        R.check(wait(lambda: len(heard(d, wid)["heard"]) > count, 4), "the courtyard has its air")
        # A big picture moves slowly through a small doorway, and is read whole.
        d.ipc("close_window", id=wid)
        time.sleep(3)
        R.check(not heard(d, wid, 1)["sounding"], "a closed window is silent")
        two = d.j("create_window", type="castle_door", place="castle", open=1, x=2, y=1)["id"]
        time.sleep(0.5)
        before = d.screen()
        R.check(any("|WWW" in r for r in before), "the look starts at the flag")
        R.check(wait(lambda: not any("|WWW" in r for r in d.screen()), 12), "and goes slowly down the tower")
        R.check("|WWW" in d.text(two)[0] and len(d.text(two)) == 33, "window_text has the whole picture")
        # Two doors, and who opened them.
        three = d.j("open_door", place="library", x=60, y=1)["id"]
        d.j("door", action="open", id=three, actor="wib", source="resident")
        R.check(d.j("door", id=two)["place"] == "castle" and d.j("door", id=three)["place"] == "library", "id= picks a door")
        R.check(d.windows()[two]["type"] == "castle_door", "the window type is castle_door")
        acts = d.ipc("acts", limit=60)
        R.check("door action=open" in acts and "door action=state" not in acts, "the act log has the opening and not the reading")
        for bad in ({"action": "to", "place": "nowhere"}, {"action": "to", "place": "../CLAUDE"}, {"action": "to"}, {"action": "knock"},
                    {"action": "open", "id": "w99"}):
            R.check(d.ipc("door", **bad).startswith("err"), f"refused: {bad}")
        R.check(d.ipc("open_door", place="nowhere").startswith("err no place"), "no door onto nowhere")
    finally:
        d.stop()
        time.sleep(1)


def places():
    d = desk(WWDOS_DOOR_HOUR="23")
    try:
        ps = d.j("door", action="list")["places"]
        R.check([p["place"] for p in ps] == ["castle", "courtyard", "garden", "gate", "grate", "library"], "six places")
        for p in ps:
            R.check("error" not in p and p["name"] and p["says"] and p["sounds"], f"{p['place']} is whole")
            if p["art"]:
                R.check(os.path.exists(os.path.join(REPO, p["art"])), f"{p['place']}: its art is on the shelf")
            s = d.j("door", action="open", place=p["place"])
            R.check(s["open"] and s["place"] == p["place"] and s["picture"], f"{p['place']} opens")
            if p["place"] == "courtyard":
                R.check(not any("░" in r for r in s["picture"]), "at night there is no warm spot")
        d.ipc("move_window", id=d.j("door")["id"], x=1, y=1)
        for w, h in ((24, 10), (100, 34), (30, 12)):
            d.ipc("resize_window", id=d.j("door")["id"], width=w, height=h)
            for p in ps:
                d.j("door", action="to", place=p["place"])
            d.j("door", action="close")
            d.j("door", action="open")
        R.check(d.alive(), "small and large doors open on every place")
    finally:
        d.stop()


if __name__ == "__main__":
    run_suite(R, {"canon": canon, "slow": slow, "sprout": sprout, "door": door, "places": places})
