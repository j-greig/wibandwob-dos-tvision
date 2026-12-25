#!/usr/bin/env python3
"""Three wishes of Wib & Wob: came_back, desk_undo / desk_redo, layout_check.

Starts its own desktops (tmux -L <name>, socket /tmp/wibwob_<name>.sock) and stops them after. The person's
side goes in through tmux (keys, SGR mouse), the residents' through the socket. No model is called.
Binary: WWDOS_BIN or build-resident/app/wwdos. Name: DESK2_TEST_NAME (default desk2test).

Usage: python3 tests/resident/test_desk_senses2.py [undo] [layout] [back]
"""

import json
import os
import shutil
import socket
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import Desk, Results  # noqa: E402

R = Results()
NAME = os.environ.get("DESK2_TEST_NAME", "desk2test")
WIB = {"actor": "wib", "source": "resident"}
WOB = {"actor": "wob", "source": "resident"}
RUN = 0.65   # longer than the half second that joins an author's changes into one step


def rects(d):
    return {i: (w["x"], w["y"], w["w"], w["h"]) for i, w in d.windows().items()}


def order(d):
    return [w["id"] for w in d.j("look_glance")["windows"]]


def ed(d, x, y, w, h, title, who=WIB):
    return d.j("create_window", type="text_editor", x=x, y=y, w=w, h=h, title=title, **who)["id"]


def steps(d):
    return d.j("look_steps")["undo"]


# ---------------------------------------------------------------- undo

def test_undo(d):
    print("\n[undo] one step at a time")
    R.check(d.ipc("desk_undo").startswith("err nothing to undo"), "an untouched desk has nothing to undo")
    a, b, c = ed(d, 2, 1, 30, 8, "A"), ed(d, 40, 4, 30, 8, "B"), ed(d, 80, 10, 30, 8, "C")
    time.sleep(0.2)
    R.check(steps(d) == [], "opening windows is not a step")
    d.ipc("move_window", id=a, x=10, y=20, **WIB)
    time.sleep(RUN)
    d.ipc("resize_window", id=b, width=44, height=12, **WOB)
    time.sleep(RUN)
    s = steps(d)
    R.check([(x["by"], x["windows"]) for x in s] == [("wob", [b]), ("wib", [a])], f"two steps, newest first, with authors: {[x['what'] for x in s]}")

    print("\n[undo] refuses another author's step, then undoes and redoes")
    r = d.ipc("desk_undo", by="wib", **WIB)
    R.check(r.startswith("err the step to undo is wob's"), f"by=wib does not undo wob's step: {r}")
    u = d.j("desk_undo", **WIB)
    R.check(u["by"] == "wob" and u["restored"] == [b] and rects(d)[b] == (40, 4, 30, 8), f"B is its old size: {u['undone']}")
    R.check(rects(d)[a] == (10, 20, 30, 8), "A was not touched by that undo")
    d.j("desk_undo", **WIB)
    R.check(rects(d)[a] == (2, 1, 30, 8), "the second undo puts A back")
    d.j("desk_redo", **WIB)
    d.j("desk_redo", **WIB)
    R.check(rects(d)[a] == (10, 20, 30, 8) and rects(d)[b] == (40, 4, 44, 12), "two redos bring both changes again")
    R.check(d.ipc("desk_redo").startswith("err nothing to redo"), "then there is nothing to redo")

    print("\n[undo] tile and batch are one step each")
    before = rects(d)
    d.ipc("tile", **WOB)
    time.sleep(RUN)
    R.check(rects(d) != before and steps(d)[0]["by"] == "wob" and len(steps(d)[0]["windows"]) == 3, f"tile: {steps(d)[0]['what']}")
    d.j("desk_undo")
    R.check(rects(d) == before, "one undo takes the whole tile back")
    n = len(steps(d))
    lines = f"cmd:move_window id={a} x=1 y=1\ncmd:move_window id={b} x=50 y=1\ncmd:move_window id={c} x=100 y=30"
    d.ipc("batch", lines=lines, **WIB)
    time.sleep(0.2)
    R.check(len(steps(d)) == n + 1 and rects(d) != before, "a batch of three moves is one step")
    d.j("desk_undo")
    R.check(rects(d) == before, "one undo takes the batch back")

    print("\n[undo] the stack")
    o = order(d)
    d.ipc("focus_window", id=o[-1], **WIB)
    time.sleep(RUN)
    R.check(order(d) == [o[-1]] + o[:-1], "a resident brings the back window to the front")
    u = d.j("desk_undo")
    R.check(order(d) == o and u["restacked"], f"undo restores the stack: {u['undone']}")

    print("\n[undo] the person's drag is one step, theirs; Alt-Z and Alt-Y")
    d.ipc("focus_window", id=a)
    time.sleep(RUN)
    n = len(steps(d))
    x, y, _, _ = rects(d)[a]
    d.person_mouse("down", x + 10, y + 1)
    for k in range(1, 9):
        d.person_mouse("drag", x + 10 + k, y + 1 - k // 2)
        time.sleep(0.12)
    d.person_mouse("up", x + 18, y - 3)
    time.sleep(0.3)
    s = steps(d)
    R.check(rects(d)[a][:2] == (x + 8, y - 4), f"the drag moved A to {rects(d)[a][:2]}")
    R.check(len(s) == n + 1 and s[0]["by"] == "person", f"a second-long drag is one step by the person: {s[0]}")
    d.person_keys("M-z")
    time.sleep(0.3)
    R.check(rects(d)[a][:2] == (x, y), "Alt-Z puts it back")
    acts = d.j("acts", by="person", limit=4000)["acts"]
    R.check(any(q["what"] == "desk_undo" and q["source"] == "console" for q in acts), "the undo is logged as the person's")
    d.person_keys("M-y")
    time.sleep(0.3)
    R.check(rects(d)[a][:2] == (x + 8, y - 4), "Alt-Y does it again")
    d.person_keys("M-z")
    time.sleep(0.3)

    print("\n[undo] a pan is not a step, and undo works in world cells")
    n, here = len(steps(d)), rects(d)
    d.ipc("pan", dx=30, dy=5, **WIB)
    time.sleep(0.3)
    R.check(len(steps(d)) == n, "the pan added no step")
    d.ipc("move_window", id=c, x=60, y=15, **WIB)
    time.sleep(RUN)
    d.ipc("pan", dx=-10, dy=0, **WIB)
    d.j("desk_undo")
    R.check(rects(d)[c] == (here[c][0] - 20, here[c][1] - 5) + here[c][2:], "C is back at its world place under the moved camera")
    d.ipc("pan_home")
    R.check(rects(d) == here, "and at home every window stands where it did")

    print("\n[undo] a desk mosh is not a step")
    n = len(steps(d))
    d.ipc("mosh_on")
    time.sleep(1.5)
    R.check(d.ipc("desk_undo").startswith("err the desk mosh is on"), "undo waits while the mosh runs")
    R.check([f["fix"] for f in d.j("look_layout")["findings"] if f["kind"] == "mosh"] == ["mosh_off"], "and the layout check says what is on")
    d.ipc("mosh_off")
    time.sleep(0.4)
    R.check(len(steps(d)) == n and rects(d) == here, "the shards came and went without a step")

    print("\n[undo] zoom")
    front = order(d)[0]
    was = rects(d)[front]
    d.person_mouse("down", was[0] + was[2] - 4, was[1] + 1)   # the zoom icon on its frame
    d.person_mouse("up", was[0] + was[2] - 4, was[1] + 1)
    time.sleep(0.3)
    zoomed = rects(d)[front]
    R.check(zoomed != was and steps(d)[0]["what"].startswith("zoomed"), f"the zoom icon: {steps(d)[0]['what']}")
    d.j("desk_undo")
    R.check(rects(d)[front] == was, "undo unzooms")
    d.j("desk_redo")
    R.check(rects(d)[front] == zoomed, "redo zooms again")
    d.j("desk_undo")

    print("\n[undo] closed windows are named, not reopened")
    d.ipc("move_many", moves=f"{a},5,5;{b},45,5", **WIB)
    time.sleep(RUN)
    d.ipc("close_window", id=b, **WOB)
    d.ipc("close_window", id=c, **WOB)
    time.sleep(0.2)
    u = d.j("desk_undo")
    R.check(u["restored"] == [a] and [x["window"] for x in u["not_restored"]] == [b], f"A went back, B could not: {u['not_restored']}")
    R.check("wob" in u["not_restored"][0]["reason"] and "cannot be reopened" in u["not_restored"][0]["reason"], "the reason says who closed it")
    R.check([x["window"] for x in u["closed_since"]] == [c], "C, closed since, is named too")
    d.ipc("close_window", id=a)
    r = d.ipc("desk_undo")
    R.check(r.startswith("err nothing to undo; passed over"), f"steps whose windows are gone are passed over: {r[:90]}")

    print("\n[undo] the Laws of Jam, and the menu")
    a = ed(d, 5, 5, 30, 8, "A2")
    time.sleep(0.2)
    d.ipc("move_window", id=a, x=30, y=9, **WIB)
    time.sleep(RUN)
    d.ipc("resident_mode", mode="witness", **WOB)
    r = d.ipc("desk_undo", **WOB)
    R.check("WITNESS" in r and rects(d)[a][:2] == (30, 9), f"a witness may not undo: {r}")
    R.check(d.j("look_steps", **WOB)["undo"][0]["by"] == "wib", "but may look at the steps")
    d.ipc("resident_mode", mode="flow", **WOB)
    d.j("desk_undo", **WOB)
    acts = d.j("acts", by="wob", limit=4000)["acts"]
    R.check(any(q["what"].startswith("desk_undo") and q["result"] == "ok" for q in acts), "wob's undo is logged as an act")
    d.j("desk_redo", **WOB)
    d.person_keys("M-t")
    time.sleep(0.3)
    d.person_keys("d")
    time.sleep(0.3)
    R.check(any("Undo desk step" in l for l in d.screen()), "Tools > Desk things holds Undo desk step")
    d.person_keys("u")
    time.sleep(0.4)
    R.check(rects(d)[a][:2] == (5, 5), "choosing it undoes")
    d.person_keys("M-z")
    d.person_keys("M-z")
    time.sleep(0.4)
    R.check(any("nothing to undo" in l for l in d.screen()), "with nothing left the person is told")
    R.check("dialog" in d.ipc("desk_redo"), "nobody restacks the desk under an open box")
    d.person_keys("Enter")
    time.sleep(0.2)
    R.check(not any("nothing to undo" in l for l in d.screen()), "one box, however often the key is pressed")
    d.ipc("close_all")


# ---------------------------------------------------------------- layout

def kinds(r, k):
    return [f for f in r["findings"] if f["kind"] == k]


def send(d, fix):
    name, *args = fix.split(" ")
    return d.ipc(name, **dict(a.split("=", 1) for a in args))


def test_layout(d):
    print("\n[layout] a clean desk")
    d.ipc("close_all")
    d.ipc("pan_home")
    r = d.j("layout_check")
    R.check(r["clean"] and r["windows"] == 0, "an empty desk is clean")
    f = kinds(r, "free")
    R.check(len(f) == 1 and (f[0]["w"], f[0]["h"]) == (r["desk"]["w"], r["desk"]["h"]), "all of it is free")

    print("\n[layout] overlap")
    low = ed(d, 10, 5, 40, 10, "Low")
    d.ipc("send_text", id=low, content="x" * 30, **WIB)
    top = ed(d, 12, 6, 24, 6, "Top")
    d.ipc("send_text", id=top, content="hello", **WIB)
    time.sleep(0.2)
    before, screen = rects(d), d.screen()
    r = d.j("look_layout")
    o = kinds(r, "overlap")
    R.check(len(o) == 1 and o[0]["windows"] == [top, low] and o[0]["on_top"] == top and o[0]["cells"] == 24 * 6, f"one overlap: {o}")
    R.check(o[0]["hidden_text"] == 24, f"the top line's covered characters are counted: {o[0]['hidden_text']}")
    R.check(rects(d) == before and d.screen() == screen, "looking changed nothing")
    send(d, o[0]["fix"])
    R.check(not kinds(d.j("look_layout"), "overlap"), f"its fix parts them: {o[0]['fix']}")

    print("\n[layout] off the desk")
    d.ipc("move_window", id=low, x=145, y=5)
    o = kinds(d.j("look_layout"), "off_desk")
    R.check(len(o) == 1 and o[0]["cells_off"] == 25 * 10, f"25 of its 40 columns are off the desk: {o}")
    send(d, o[0]["fix"])
    R.check(not kinds(d.j("look_layout"), "off_desk"), f"its fix brings it in: {o[0]['fix']}")
    d.ipc("pan", dx=-400, dy=0)
    o = kinds(d.j("look_layout"), "off_desk")
    R.check(len(o) == 2 and all(f["fix"] == "pan_home" for f in o), "with the camera away the fix is to bring the camera home")
    d.ipc("pan_home")

    print("\n[layout] cut off and empty")
    long = ed(d, 60, 20, 24, 6, "A title much longer than its frame")
    o = [f for f in d.j("look_layout")["findings"] if f["windows"] == [long]]
    R.check({f["kind"] for f in o} >= {"title_cut", "empty"}, f"a long title and an empty page: {[f['text'] for f in o]}")
    e = kinds(d.j("look_layout", **WIB), "empty")[0]
    R.check(e["fix"] == f"close_window id={long}", "its owner is told how to close it")
    R.check(kinds(d.j("look_layout", **WOB), "empty")[0]["fix"] == "", "anyone else is not")
    t = kinds(d.j("look_layout"), "title_cut")[0]
    send(d, t["fix"])
    R.check(not kinds(d.j("look_layout"), "title_cut") and any("than its frame" in l for l in d.screen_soon()), f"its fix shows the whole title: {t['fix']}")
    d.ipc("send_text", id=long, content="\n".join(f"line {i} " + "word " * 12 for i in range(20)))
    time.sleep(0.2)
    R.check(not [f for f in kinds(d.j("look_layout"), "content_cut") if f["windows"] == [long]], "an editor that wraps and scrolls is not called cut")
    d.ipc("close_window", id=long)
    art = "/tmp/wibwob_%s_art.txt" % d.name
    with open(art, "w") as f:
        f.write("\n".join("=" * 50 for _ in range(4)))
    p = d.j("create_window", type="frame_player", path=art, x=60, y=25, w=30, h=8)["id"]
    time.sleep(0.2)
    o = kinds(d.j("look_layout"), "content_cut")
    R.check(len(o) == 1 and o[0]["windows"] == [p] and o[0]["cut_right"] >= 22, f"a drawing wider than its window: {o}")
    send(d, o[0]["fix"])
    R.check(not kinds(d.j("look_layout"), "content_cut"), f"its fix shows all of it: {o[0]['fix']}")
    d.ipc("close_window", id=p)

    print("\n[layout] a figure standing on a window")
    x, y, _, _ = rects(d)[low]
    d.ipc("sprite", name="figure", text="ooo\nooo", x=x + 1, y=y + 1, air=1, win="")
    o = kinds(d.j("look_layout"), "sprite_on_window")
    R.check(len(o) == 1 and o[0]["windows"] == [low] and o[0]["cells"] == 6 and o[0]["hidden_text"] == 3, f"it covers three letters: {o}")
    send(d, o[0]["fix"])
    R.check(not kinds(d.j("look_layout"), "sprite_on_window"), f"its fix finds it a floor: {o[0]['fix']}")
    d.ipc("sprite_clear")

    print("\n[layout] fix=1 is one step, and undoable")
    d.ipc("close_all")
    ids = [ed(d, 10 + 3 * i, 3 + 2 * i, 36, 10, f"P{i}") for i in range(5)]
    for i in ids:
        d.ipc("send_text", id="auto", content="words")
    time.sleep(RUN)
    before = rects(d)
    n = len(steps(d))
    R.check(d.ipc("look_layout", fix="1").startswith("err"), "the looking command does not fix")
    r = d.j("layout_check", fix="1", **WOB)
    R.check(r["counts"]["overlap"] == 10 and r["fixed"], f"ten overlaps found, moved {r['fixed']}")
    R.check(not kinds(d.j("look_layout"), "overlap"), "none is left")
    s = steps(d)
    R.check(len(s) == n + 1 and s[0]["by"] == "wob", f"one step, wob's: {s[0]['what']}")
    d.j("desk_undo")
    R.check(rects(d) == before, "one undo takes all of it back")
    d.ipc("resident_mode", mode="witness", **WOB)
    R.check("WITNESS" in d.ipc("layout_check", fix="1", **WOB) and "findings" in d.j("look_layout", **WOB), "a witness may look, not fix")
    d.ipc("resident_mode", mode="flow", **WOB)
    d.ipc("close_all")


# ---------------------------------------------------------------- came back

def listen(d):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.connect(d.sock)
    s.sendall(b"cmd:subscribe_events\n")
    s.settimeout(0.3)
    return s


def events(s, name, secs):
    buf, t0 = b"", time.time()
    while time.time() - t0 < secs:
        try:
            buf += s.recv(65536)
        except socket.timeout:
            pass
    got = [json.loads(l) for l in buf.decode().split("\n") if l.strip()]
    return [e["payload"] for e in got if e.get("event") == name]


def test_back(name, binary=None):
    d = Desk(name + "b", binary, env={"WWDOS_AWAY_MS": "2000"})
    shutil.rmtree(d.home, ignore_errors=True)
    d.start()
    try:
        print("\n[back] nobody yet")
        r = d.j("came_back")
        R.check(not r["here"] and r["latest"] is None and r["last_seen"] == "", f"a new desk has seen nobody: {r['text']}")
        d.person_keys("Escape")
        time.sleep(0.8)
        r = d.j("came_back")
        R.check(r["here"] and r["latest"] is None, f"the first key is an arrival, not a return: {r['text'][0]}")

        print("\n[back] away, and what moved")
        a, b, c = ed(d, 2, 1, 30, 8, "Stays"), ed(d, 40, 1, 30, 8, "Moves"), ed(d, 80, 1, 30, 8, "Closes")
        time.sleep(0.2)
        d.person_keys("Escape")
        time.sleep(0.8)
        sub = listen(d)
        d.ipc("move_window", id=b, x=44, y=9, **WOB)
        e = ed(d, 2, 20, 30, 8, "Opens", WIB)
        x = ed(d, 50, 20, 30, 8, "Brief", WIB)
        d.ipc("close_window", id=x, **WIB)
        d.ipc("close_window", id=c, **WOB)
        d.ipc("pan", dx=3, dy=0, **WOB)
        d.ipc("pan_home", **WOB)
        time.sleep(2.2)
        r = d.j("look_back")
        want = ['wob moved %s "Moves" from 40,1 to 44,9' % b, 'wib opened %s "Opens" (text_editor)' % e, 'wob closed %s "Closes"' % c,
                'wib opened %s "Brief" and closed it again' % x]
        R.check(not r["here"] and all(w in r["since"] for w in want), f"while nobody is there the changes gather: {r['since']}")
        R.check(not any(a in s for s in r["since"]), "the window nobody touched is not mentioned")
        d.person_keys("Escape")
        got = events(sub, "came_back", 1.0)
        sub.close()
        r = d.j("came_back")
        l = r["latest"]
        R.check(r["here"] and l and 2 <= l["away_s"] <= 6 and l["closed_s"] == 0 and l["how"] == "a key", f"back after {l and l['text']}")
        R.check(all(w in l["changes"] for w in want), "the return keeps what changed")
        R.check(len(got) == 1 and got[0]["changes"] == l["changes"], "one came_back event was pushed, with the same telling")

        print("\n[back] a click and a mouse move count as somebody; a visitor on the socket does not")
        time.sleep(2.3)
        d.ipc("move_window", id=a, x=3, y=1)
        R.check(not d.j("came_back")["here"], "a visitor's act does not make the person present")
        d.person_text("\x1b[<35;100;45M")
        time.sleep(0.4)
        r = d.j("came_back")
        R.check(r["here"] and r["latest"]["how"] == "the mouse" and len(r["earlier"]) == 1, f"the mouse: {r['latest']['text']}")
        r = d.j("came_back", action="show")
        time.sleep(0.4)
        R.check("While you were away" in "\n".join(d.screen()) and "The person is here" in "\n".join(d.text(r["id"])), "action=show opens the telling as a window")
        d.ipc("close_window", id=r["id"])

        print("\n[back] across a restart")
        d.person_keys("Escape")
        time.sleep(0.8)
        d.ipc("move_window", id=a, x=8, y=2, **WOB)
        time.sleep(0.3)
        R.check(d.quit(), "the person chose Exit")
        time.sleep(3)
        d.start()
        r = d.j("came_back")
        R.check(not r["here"] and r["last_seen"] and any("closed" in t for t in r["text"]), f"after the restart: {r['text'][:2]}")
        R.check(len(r["earlier"]) == 1, "the earlier returns were kept on disk")
        d.person_keys("Escape")
        time.sleep(0.8)
        r = d.j("came_back")
        l = r["latest"]
        R.check(l["closed_s"] >= 2 and l["away_s"] >= l["closed_s"] - 1 and len(r["earlier"]) == 2, f"a return across the restart: {l['text']}")
    finally:
        d.stop()


Desk.screen_soon = lambda self: (time.sleep(0.25), self.screen())[1]


def main():
    want = set(sys.argv[1:]) or {"undo", "layout", "back"}
    if want & {"undo", "layout"}:
        d = Desk(NAME)
        d.start()
        try:
            if "undo" in want:
                test_undo(d)
            if "layout" in want:
                test_layout(d)
        finally:
            d.stop()
        time.sleep(3)   # the old app unlinks its socket as it goes
    if "back" in want:
        test_back(NAME)
    print(f"\n{R.passed} passed, {R.failed} failed")
    return 1 if R.failed else 0


if __name__ == "__main__":
    sys.exit(main())
