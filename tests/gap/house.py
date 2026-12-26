#!/usr/bin/env python3
"""The house of twelve rooms (docs/house.md): by itself, then on two desks that never speak to each other.

usage: python3 tests/gap/house.py      about 20 s; WWDOS_BIN picks the binary, HOUSE_TEST_NAME the desks' names
"""
import json
import os
import subprocess
import sys
import tempfile
import time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(REPO, "tests", "resident"))
from resident_lib import Desk  # noqa: E402

NAME = os.environ.get("HOUSE_TEST_NAME", "housetest")
START = 1766700000
bad = 0


def check(ok, what, more=""):
    global bad
    bad += not ok
    print(("ok    " if ok else "WRONG ") + what + ("" if ok or more == "" else f": {more}"), flush=True)


def alone():
    with tempfile.TemporaryDirectory() as d:
        exe = os.path.join(d, "life")
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++14", "-O2", "-Wall", "-o", exe,
                        f"{REPO}/tests/gap/house_life.cpp", f"{REPO}/app/house_life.cpp"], check=True)
        r = subprocess.run([exe], capture_output=True, text=True)
        check(r.returncode == 0, "two hundred thousand looks at sixty houses: " + r.stdout.strip().split("\n")[0], r.stdout)


def tell(*desks):
    subprocess.run(["node", f"{REPO}/tools/gap/source.mjs", "--house", "invented", "--start", str(START), "--once",
                    *[d.sock for d in desks]], check=True, timeout=60)


def main():
    alone()
    a, b = Desk(NAME + "a", cols=80, rows=50), Desk(NAME + "b", cols=160, rows=45)
    state = lambda d: json.loads(d.ipc("house_state"))
    try:
        a.start(); b.start()
        for d in (a, b):
            check(state(d)["lit"] == 0 and state(d)["cat"] == 0, "before anything is told there is no room and no cat")
            check('"id"' in d.ipc("open_house"), "the house opens all the same")
        told = time.time()
        tell(a)
        for d in (a, b):
            d.ipc("house_clock", at=START + 9000, pace=0)
        check(state(a)["lit"] == 3 and state(b)["lit"] == 0, "one desk has been told and the other has not", state(b)["lit"])
        tell(b)
        check(time.time() - told < 20, "telling takes no time")
        places = set()
        for t in range(START, START + 80000, 1777):
            for d in (a, b):
                d.ipc("house_clock", at=t)
            x, y = state(a), state(b)
            places.add(x["cat"])
            if x != y:
                check(False, f"both desks agree at {t}", f"{x['cat']} and {y['cat']}")
                break
        else:
            check(len(places) > 5, "two desks that never spoke agree on everything, whenever they are asked", places)
        n = json.loads(a.ipc("outside_state"))["sources"][0]["n"]
        tell(a)
        check(json.loads(a.ipc("outside_state"))["sources"][0]["n"] == n, "told twice, heard once")

        # Pictures: a room by itself, and what each of its bytes does.
        check(a.ipc("house_clock", at="22:00").startswith("err"), "a clock time is refused, not read as 22 seconds past 1970")
        a.ipc("house_clock", at=START + 41000)
        a.ipc("open_house_room", n=state(a)["cat"], x=0, y=0, w=40, h=14)
        time.sleep(.3)
        text = "\n".join(a.screen())
        check("ﻌ" in text and f"Room {state(a)['cat']}" in text, "she can be seen in the room she is in")
        said = a.ipc("look_glance")
        check("Scramble is in room" in said, "and a resident is told where she is", said[:200])
        at, last = START + 60000, n
        def happens(**kv):
            nonlocal last, at
            last += 1
            at += 60
            r = a.ipc("outside", **{"from": "house", "n": last, "at": at, **kv})
            a.ipc("house_clock", at=at + 1)
            return r
        happens(what="room", of=2, value="0f0c0b00")
        two = state(a)["rooms"][1]
        check((two["lamp"], two["door"], two["radio"], two["curtain"], two["paper"], two["table"]) == (False, "shut", False, "drawn", 12, "a letter to nobody"), "four bytes say how a room is", two)
        happens(what="room", of=9, value="00000005")
        a.ipc("house_clock", at=at + 300)
        check(state(a)["cat"] == 9, "she comes when she is called", state(a)["cat"])
        check(happens(what="room", of=13, value="00000000") == "ok" and happens(what="room", of=3, value="zz") == "ok" and state(a)["lit"] == 12, "nonsense about the house changes nothing")
        check(a.ipc("outside", **{"from": "house", "what": "no way", "n": last + 1}).startswith("err"), "words only")
        check(a.ipc("outside", **{"from": "house", "what": "again"}) == "ok" and state(a)["lit"] == 0, "what was told can be taken back")

        # An event moves whatever is wired to it, and lands in the act log like anything that happens on a desk.
        a.ipc("open_tr808")
        a.ipc("wire", key="beat", to="tr808", run="tr808 action=tempo bpm={}")
        a.ipc("outside", **{"from": "clock", "what": "beat", "value": 97})
        check('"tempo":97' in a.ipc("tr808", action="state"), "a wire follows an event", a.ipc("tr808", action="state")[:120])
        check(a.alive() and b.alive(), "both desks are still up")
    finally:
        a.stop(); b.stop()
    print(f"{bad} wrong" if bad else "all pass")
    return bad > 0


if __name__ == "__main__":
    sys.exit(main())
