#!/usr/bin/env python3
"""Things that cross (docs/crossings.md) between real desktops: two silent desks and the hub that links them.

Starts its own desks (tmux -L <name>, socket /tmp/wibwob_<name>.sock) and hub, and stops them after. About 40 s.
Binary: WWDOS_BIN or build-resident/app/wwdos. Name: GAP_TEST_NAME (default gaptest). Needs node 22 for the hub.

Usage:
    python3 tests/gap/live.py [windows] [film] [desks]
"""

import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "resident"))
from resident_lib import Desk, REPO, Results, run_suite, wait  # noqa: E402

NAME = os.environ.get("GAP_TEST_NAME", "gaptest")
CAT = "threshold=5 half_life=600 notice=0.6 stretch=0.5 step_ms=60 stride=4 linger=2"
R = Results()


def desk(suffix, **env):
    return Desk(NAME + suffix, cols=100, rows=30, env={"WWDOS_SOUND_OUT": "null", "WWDOS_WARM_RATES": CAT, **env}).start()


def thing(d, tid):
    return next((t for t in d.j("things")["things"] if t["id"] == tid), None)


def lying(d, tid):
    t = thing(d, tid)
    return t if t and t["mode"] == "lying" else None


def windows():
    print("\n[windows] on one desk: a seed jumps between windows, a beat sets what follows it")
    d = desk("a")
    try:
        ed = d.editor(2, 12, 30, 10, title="notes")
        drum = d.j("open_tr808", x=40, y=4, w=58, h=22, audio=0)["id"]
        seed = d.j("thing_make", kind="seed", x=10, y=0)["id"]
        t = wait(lambda: lying(d, seed))
        R.check(t and t["on"] == ed and t["soil"] == "text_editor", f"a seed falls and lands on the editor's frame ({t and t['says']})")
        R.check(wait(lambda: "has grown" in thing(d, seed)["says"], 8), "it grows there")
        rows = d.screen()
        R.check(all(any(c in r for r in rows[8:13]) for c in "note"), "on an editor the title climbs out of it, a letter at a time")
        d.ipc("move_window", id=ed, x=4, y=14)
        R.check(wait(lambda: thing(d, seed)["y"] == 13), "it goes where its window goes")
        R.check("err" in d.ipc("thing_send", id=seed, to="right"), "with no desk next door it cannot leave")
        d.ipc("thing_send", id=seed, to=drum)
        t = wait(lambda: lying(d, seed))
        R.check(t and t["on"] == drum and t["soil"] == "tr808" and "in" in t["says"], f"it jumps into the drum machine ({t and t['says']})")
        beat = d.j("thing_make", kind="beat", value="96", win=ed)["id"]
        wait(lambda: lying(d, beat))
        d.ipc("thing_send", id=beat, to=drum)
        R.check(wait(lambda: d.j("tr808", action="state", id=drum).get("tempo") == 96), "a beat of 96 sets the drum machine's tempo")
        d.ipc("share", key="tempo", value="132")
        R.check(d.j("tr808", action="state", id=drum).get("tempo") == 132, "and so does the shared value itself")
        R.check(d.ipc("share", key="tempo", value="1 id=w1").startswith("err"), "a value is one plain word")
        d.ipc("wire", key="mood", to=ed, run="window_title title={}")
        d.ipc("share", key="mood", value="soggy")
        R.check(d.windows()[ed]["title"] == "soggy", "this desk's own wire decides what a value does here")
        d.ipc("close_window", id=drum)
        t = wait(lambda: (lambda s: s if s and s["on"] != drum else None)(lying(d, seed)))
        R.check(t, f"its window closes under it: it falls and is still here ({t and t['says']})")
        rain = d.j("thing_make", kind="rain")["id"]
        R.check(wait(lambda: d.j("get_weather")["sky"] == "rain", 8), "rain rains")
        R.check(wait(lambda: thing(d, rain) is None, 12), "and is used up")
        R.check(d.ipc("thing_make", kind="virus").startswith("err"), "no other kinds")
        snail = d.j("thing_make", kind="drawing", text="abc", ink="9.f", paper="4.zz<", x=60, y=2)["id"]
        t = thing(d, snail)
        R.check(t["ink"] == "9.f" and t["paper"] == "4....", "a drawing keeps its colours, and only hex digits of them")
        d.ipc("thing_mend", id=snail, text="abcd", ink="1234")
        R.check(thing(d, snail)["ink"] == "1234" and thing(d, snail)["paper"] == "4....", "mending changes what is named")
    finally:
        d.stop()


def film():
    print("\n[film] a text film in colour")
    d = desk("f")
    path = f"/tmp/{NAME}-film.txt"
    try:
        with open(path, "w") as f:
            f.write("FPS=20\n\x1b[31;44mONE\x1b[0m\n----\nTWO\n----\nTHREE\n")
        wid = d.j("open_colour_film", path=path, title="film", x=4, y=2, w=30, h=8, first=0, last=0)["id"]
        R.check(wait(lambda: any("ONE" in r for r in d.screen())), "the part asked for is on the screen")
        R.check(d.ipc("film_play", id=wid, first=1, last=2, loop=0) == "ok" and wait(lambda: any("THREE" in r for r in d.screen())), "another part plays and rests on its last frame")
        R.check(d.ipc("film_play", id="nobody", first=0).startswith("err"), "no film, no play")
        R.check(d.ipc("open_colour_film", path="/nowhere.txt").startswith("err"), "no file, no window")
    finally:
        d.stop()
        if os.path.exists(path):
            os.remove(path)


def hub(a, b, ledger):
    return subprocess.Popen(["node", os.path.join(REPO, "tools/gap/hub.mjs"), f"wib={a.sock}", f"wob={b.sock}", "--ledger", ledger,
                             "--every", "100", "--cross", "1500", "--patience", "3000", "--away", "3000"], stdout=subprocess.PIPE, text=True)


def desks():
    print("\n[desks] two desks, one gap")
    a, b = desk("a", WWDOS_WARM="1"), desk("b", WWDOS_WARM="1")
    ledger = f"/tmp/wibwob_{NAME}.gap.json"
    if os.path.exists(ledger):
        os.remove(ledger)
    h = hub(a, b, ledger)
    book = lambda: json.load(open(ledger))["things"]  # noqa: E731
    try:
        R.check(wait(lambda: a.j("gap_state")["joined"] and b.j("gap_state")["joined"]), "both desks join")
        ed = b.editor(4, 10, 90, 12, title="ledger")
        seed = a.j("thing_make", kind="seed", x=80, y=20)["id"]
        wait(lambda: lying(a, seed))
        R.check(wait(lambda: a.ipc("thing_send", id=seed, to="right").startswith("{")), "a seed sets out to the right")
        R.check(wait(lambda: book().get(seed, {}).get("where") == "gap", 8), "it is in the gap")
        R.check(thing(a, seed)["mode"] == "held" and thing(b, seed) is None, "the sender holds it, unseen, until it is signed for")
        a.stop()
        b.stop()
        h.kill()
        h.wait()
        a.start(), b.start()
        h = hub(a, b, ledger)
        t = wait(lambda: lying(b, seed), 15)
        R.check(t and thing(a, seed) is None, f"desks and hub stopped in mid-crossing: there is still one of it ({t and t['says']})")
        R.check(t and t["travelled"] == 1, "it knows it has travelled")

        b.ipc("gap_door", open=0)
        ed = a.editor(4, 6, 60, 12, title="here")
        back = a.j("thing_make", kind="note", text="rain, eleven drops", name="label", x=70, y=2)["id"]
        wait(lambda: lying(a, back))
        wait(lambda: a.ipc("thing_send", id=back, to="right").startswith("{"))
        R.check(wait(lambda: book().get(back, {}).get("where") == "gap", 8), "a note leaves for a desk whose door is shut")
        R.check(wait(lambda: lying(a, back), 15) and thing(b, back) is None, "it waits, then walks home")
        b.ipc("gap_door", open=1)

        a.ipc("share", key="tempo", value="111")
        R.check(wait(lambda: any(v["value"] == "111" for v in b.j("share")["shared"])), "a value shared on one desk is known on the other")
        b.ipc("share", key="tempo", value="77")
        R.check(wait(lambda: any(v["value"] == "77" for v in a.j("share")["shared"])), "and back")

        R.check(a.j("gap_state")["cat"] and not b.j("gap_state")["cat"], "Scramble is on the first desk only")
        R.check(b.ipc("scramble_call", id="front").startswith("err she is on another desk"), "nobody drags her")
        a.ipc("warm_window", id=ed, by=30)
        wait(lambda: a.j("warm_spot")["scramble"]["doing"] == "asleep", 15)
        be = b.editor(10, 8, 60, 12, title="warm")
        b.ipc("warm_window", id=be, by=95)
        R.check(wait(lambda: book()["scramble"]["where"] == "gap", 20), "it is warmer next door: she gets up and goes")
        R.check(wait(lambda: b.j("warm_spot")["scramble"]["doing"] == "asleep", 25), "and lies down there")
        seen = [sum(bool(re.search("ᐠ", r)) for r in d.screen()) for d in (a, b)]
        R.check(seen[0] == 0 and seen[1] >= 1, f"there is one of her ({seen})")
        b.ipc("gap_sign", kind="light", about="#7")
        R.check(any("light for #7" in t["name"] for t in b.j("things")["things"]), "a light is left on for a neighbour")
        a.ipc("gap_leave")
        R.check(a.j("warm_spot")["says"].find("another desk") < 0, "a desk that leaves the gap has a cat of its own again")
    finally:
        h.kill()
        a.stop()
        b.stop()


if __name__ == "__main__":
    run_suite(R, {"windows": windows, "film": film, "desks": desks})
