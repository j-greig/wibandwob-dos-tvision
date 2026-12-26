#!/usr/bin/env python3
"""The twelve houses of "One cat" (docs/house.md): by themselves, then on two desks that never speak to each other. The drawings
are not in this repo, so the desks get twelve plain ones made here; tests/gap/one_cat.py compares the real ones.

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
        check(r.returncode == 0, "three hundred streets of houses: " + r.stdout.strip().split("\n")[0], r.stdout)


def tell(*desks):
    subprocess.run(["node", f"{REPO}/tools/gap/source.mjs", "--house", "invented", "--start", str(START), "--once",
                    *[d.sock for d in desks]], check=True, timeout=60)


def draw(path):
    """Twelve houses that are only their number, with what must show in each state."""
    W, H = 60, 40
    tab = lambda *a: "\t".join(map(str, a))
    out = [f"one cat {W} {H}"]
    for n in range(12):
        out += [tab("house", n, f"House {n + 1}", f"thing {n + 1}"), tab("at", 30, 20), tab("mind", 40, 30), tab("gift", f"gift {n + 1}", f"Gift {n + 1} has come.")]
        out += [tab("row", (f"floor {y} of house {n + 1}" if y % 4 == 0 else "").ljust(W), "w" * W) for y in range(H)]
        if n == 2:                                   # drawn on coloured paper, with nothing that comes through the wall
            out += [tab("state", k) + "\n" + tab(".", 28, 20, t, "W" * len(t), "b" * len(t)) for k, t in (("c", "CAT"), ("w", "WARM"), ("x", "COLD"))]
            continue
        for k in [*(f"c{i}" for i in range(4)), *(f"w{i}" for i in range(16)), *(f"x{i}" for i in range(3, 12))] if n == 0 else "cwx":
            text = {"c": "CAT", "w": "WARM", "x": "COLD"}[k[0]]
            out += [tab("state", k), tab(".", 28, 20, text, "W" * len(text)), tab("given", k), tab(".", 28, 22, "GIFT", "YYYY")]
    out += [tab("thing", f"thing {i}", "Y", f"  [{i}]  ", " " * 7, " " * 7) for i in range(13)]
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")


def main():
    alone()
    made = tempfile.NamedTemporaryFile(suffix=".txt")
    draw(made.name)
    env = {"WWDOS_HOUSES": made.name}
    a, b, bare = Desk(NAME + "a", cols=80, rows=50, env=env), Desk(NAME + "b", cols=160, rows=45, env=env), Desk(NAME + "c", cols=80, rows=30, env={"WWDOS_HOUSES": "/no/such/file"})
    state = lambda d: json.loads(d.ipc("house_state"))
    house = lambda d, n: state(d)["houses"][n - 1]
    clock = lambda d, t: d.ipc("house_clock", at=t, pace=0)
    text = lambda d: (time.sleep(.6), "\n".join(d.screen()))[1]
    try:
        for d in (a, b, bare):
            d.start()
        for d in (a, b):
            clock(d, START)
            check(state(d)["sold"] == 0 and state(d)["cat"] in range(1, 13), "before anything is sold she already goes from house to house")
            check('"id"' in d.ipc("open_house"), "and the twelve can be looked at")
        check(all(f"{n} House {n}" in text(a) for n in (1, 7, 12)), "each with its name")
        told = time.time()
        tell(a)
        for d in (a, b):
            clock(d, START + 9000)
        check(state(a)["sold"] == 3 and state(b)["sold"] == 0, "one desk has been told and the other has not", state(b)["sold"])
        tell(b)
        check(time.time() - told < 20, "telling takes no time")
        places = set()
        for t in range(START, START + 90000, 1777):
            for d in (a, b):
                clock(d, t)
            x, y = state(a), state(b)
            places.add(x["cat"])
            if x != y:
                check(False, f"both desks agree at {t}", f"{x['cat']} and {y['cat']}")
                break
        else:
            check(places == {12, 1, 2, 3, 4, 5, "everywhere"}, "two desks that never spoke agree on everything, whenever they are asked", places)
        n = json.loads(a.ipc("outside_state"))["sources"][0]["n"]
        tell(a)
        check(json.loads(a.ipc("outside_state"))["sources"][0]["n"] == n, "told twice, heard once")

        # START is 22:00 UTC, when she comes to house 12, and a house is sold every hour from then.
        clock(a, START + 60)
        one = state(a)
        check((one["cat"], house(a, 1)["is"], house(a, 1)["wall"]) == (12, "cold", "shut"), "the first lamp is lit and does nothing for its own house", house(a, 1))
        check(house(a, 2)["is"] == "kept warm" and house(a, 4)["is"] == "cold", "it keeps the houses either side warm", (house(a, 2), house(a, 4)))
        clock(a, START + 3660)
        check(house(a, 2)["wall"] == "open" and house(a, 1)["wall"] == "shut" and house(a, 3)["wall"] == "shut", "the second opens one wall, and the thing goes one way")
        clock(a, START + 11.5 * 3600)
        check(house(a, 12)["wall"] == "open" and house(a, 1)["wall"] == "open" and state(a)["cat"] == "everywhere", "the twelfth is next door to the first, and then she is in every house", state(a)["cat"])
        clock(a, START + 6.7 * 3600)
        check(house(a, 5)["lamp"] is False and house(a, 5)["wall"] == "open" and house(a, 6)["wall"] == "open", "a lamp put out leaves what came through", house(a, 5))

        # Pictures: the sheet that is shown is the one the state asks for.
        check(a.ipc("house_clock", at="22:00").startswith("err"), "a clock time is refused, not read as 22 seconds past 1970")
        clock(a, START + 3660)
        for k, words in ((12, ("CAT", "She is here")), (11, ("WARM", "Still warm")), (6, ("COLD", "has lost thing 6")), (2, ("GIFT", "Gift 2 has come"))):
            a.ipc("open_house_room", n=k, x=0, y=0, w=62, h=46)
            shown = text(a)
            check(f"{k}. House {k}" in shown and all(w in shown for w in words), f"house {k} shows {words[0]}", shown[-900:])
        a.ipc("open_house_room", n=3, x=0, y=0, w=62, h=46)
        check("WARM" in text(a), "a first or a later house may leave out what it has not got")
        check(any(c in a.screen_with_colours() for c in ("48;5;19m", "48;2;0;0;170m")), "and be drawn on coloured paper")
        a.ipc("open_house_room", n=12, x=0, y=0, w=30, h=20)
        check("CAT" in text(a), "a small window looks at where she sleeps")
        for _ in range(12):
            a.person_keys("Down")
        check("CAT" not in text(a), "the arrows move it")
        a.person_keys("Home")
        check("CAT" in text(a), "and Home goes back to her")
        said = a.ipc("look_glance")
        check("She is here" in said, "a resident is told what is written under the house", said[:300])
        bare.ipc("open_house")
        check("drawings are not on this desk" in text(bare) and state(bare)["drawings"] == "", "without the drawings the desk says so")
        check(bare.ipc("house_drawings", path=__file__).startswith("err") and bare.ipc("house_drawings", path=made.name) == "ok" and "7 House" in text(bare), "and takes them when they come")
        last = n
        for kv in (dict(of=13, value="00000000"), dict(of=3, value="zz")):
            last += 1
            check(a.ipc("outside", **{"from": "house", "n": last, "at": START + 90000, "what": "room", **kv}) == "ok" and state(a)["sold"] == 2, "nonsense changes nothing")
        check(a.ipc("outside", **{"from": "house", "what": "no way", "n": last + 1}).startswith("err"), "words only")
        check(a.ipc("outside", **{"from": "house", "what": "again"}) == "ok" and state(a)["sold"] == 0, "what was told can be taken back")

        # An event moves whatever is wired to it, and lands in the act log like anything that happens on a desk.
        a.ipc("open_tr808")
        a.ipc("wire", key="beat", to="tr808", run="tr808 action=tempo bpm={}")
        a.ipc("outside", **{"from": "clock", "what": "beat", "value": 97})
        check('"tempo":97' in a.ipc("tr808", action="state"), "a wire follows an event", a.ipc("tr808", action="state")[:120])
        check(a.alive() and b.alive() and bare.alive(), "the desks are still up")
    finally:
        for d in (a, b, bare):
            d.stop()
    print(f"{bad} wrong" if bad else "all pass")
    return bad > 0


if __name__ == "__main__":
    sys.exit(main())
