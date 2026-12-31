#!/usr/bin/env python3
"""Yarn between windows (docs/yarn.md): what goes along a string, what stops it, what it pulls, and a person's hands on it."""
import os
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
from cells_paint import read_cells  # noqa: E402
from deskstep import SteppedDesk  # noqa: E402
from resident_lib import DEFAULT_BIN, wait  # noqa: E402

BIN = os.environ.get("WWDOS_BIN", str(ROOT / DEFAULT_BIN))


def go(d, n):
    for _ in range(n):
        d.step(False)


def window(d, kind, title, x, y, w=40, h=10, **kv):
    i = d.do("open_" + kind, **kv)["id"]
    d.do("resize_window", id=i, width=w, height=h)
    d.do("move_window", id=i, x=x, y=y)
    d.do("window_title", id=i, title=title)
    return i


def tie(d, a, b, **kv):
    return d.do("yarn", **{"from": a, "to": b, **kv})["id"]


def text(d, i):
    return [line for line in d.do("window_text", id=i)["lines"] if line]


def write(d, i, line):                   # a line with Enter after it; the one being written is not sent
    d.do("send_text", id=i, content=line + "\n.", mode="append")


def yarn(d, i):
    return next(y for y in d.do("yarn_state")["yarns"] if y["id"] == i)


def place(d, i):
    w = next(w for w in d.do("get_state")["windows"] if w["id"] == i)
    return w["x"], w["y"]


def carries(d):
    a, b, c = (window(d, "text_editor", t, x, y) for t, x, y in (("a", 2, 2), ("b", 70, 4), ("c", 70, 30)))
    write(d, a, "old news")
    y1, y2, y3 = tie(d, a, b), tie(d, b, c, knots="shout"), tie(d, c, a)
    write(d, a, "the moon owes me sugar")
    go(d, 20)
    ch = d.step()[0]
    rows = ["".join(chr(c) for c in r if c) for r in ch]
    assert yarn(d, y1)["on_it"] and any("moon" in r[44:70] for r in rows), "the words can be seen between the windows"
    go(d, 150)
    assert text(d, b) == [".the moon owes me sugar"], text(d, b)
    assert text(d, c) == [".THE MOON OWES ME SUGAR"], text(d, c)      # on through the second string, and past its knot
    assert text(d, a) == ["old news", ".the moon owes me sugar", "."], "a ring does not go round for ever"
    assert [yarn(d, y)["carried"] for y in (y1, y2, y3)] == [5, 5, 0]
    d.do("yarn_cut", all=1)
    go(d, 50)
    assert d.do("yarn_state")["yarns"] == [] and all(w in d.desk.windows() for w in (a, b, c))
    for w in (a, b, c):
        d.do("close_window", id=w)


def hangs(d):
    a, b = window(d, "text_editor", "a", 2, 2), window(d, "text_editor", "b", 100, 4)
    y = tie(d, a, b)
    d.do("move_window", id=b, x=66, y=4)
    go(d, 60)
    assert not yarn(d, y)["carries"], yarn(d, y)
    write(d, a, "wait for me")
    go(d, 200)
    s = yarn(d, y)
    assert s["on_it"] == 3 and s["words"].split()[::-1] == ["wait", "for", "me"] and not text(d, b), s
    d.do("move_window", id=b, x=100, y=4)                             # pulled tight, they go through
    go(d, 120)
    assert text(d, b) == ["wait for me"], text(d, b)
    d.do("move_window", id=b, x=66, y=4)
    go(d, 5)
    d.do("yarn", id=y, slack=1)                                       # or the slack is taken in
    write(d, a, "again")
    go(d, 120)
    assert text(d, b)[-1] == ".again", text(d, b)

    was = place(d, a)                                                 # further than it is long: the other window comes along
    d.do("move_window", id=b, x=110, y=4)
    go(d, 3)
    assert place(d, a)[0] > was[0] + 30, (was, place(d, a))
    assert place(d, b) == (110, 4)
    far = yarn(d, y)
    assert far["apart"] <= far["length"] + 1, far
    d.do("desk_undo")
    d.do("tile")                                                      # both were moved: it is tied again, and pulls nobody
    go(d, 3)
    at = place(d, a), place(d, b)
    go(d, 20)
    assert at == (place(d, a), place(d, b)) and yarn(d, y)["carries"]
    d.do("pan", dx=30, dy=8)
    go(d, 20)
    assert yarn(d, y)["apart"] == far["apart"] or yarn(d, y)["carries"], "a pan pulls nothing"
    d.do("pan_home")
    d.do("close_window", id=b)
    go(d, 50)
    assert d.do("yarn_state")["yarns"] == []
    d.do("close_window", id=a)


def knots(d):
    a, b = window(d, "text_editor", "a", 2, 2), window(d, "text_editor", "b", 70, 4)
    y = tie(d, a, b)
    said = ["Ice and Snow", "nothing here", "a lamp"]
    for knot, want in (("quiet", ["ice and snow", "nothing here", "a lamp"]), ("backwards", ["ecI dna wonS", "gnihton ereh", "a pmal"]),
                       ("first", ["Ice", "nothing", "a"]), ("long", ["nothing"]), ("only:snow", ["Ice and Snow"]), ("not:snow,shout", ["NOTHING HERE", "A LAMP"])):
        d.do("send_text", id=b, content="", mode="replace")
        d.do("yarn", id=y, knots=knot)
        d.do("yarn_send", id=y, text="\n".join(said))
        go(d, 130)
        assert text(d, b) == want, (knot, text(d, b))
    for bad in ({"knots": "loud"}, {"colour": 16}, {"len": 0}, {"id": "y99"}):
        assert d.desk.ipc("yarn", **{"id": y, **bad}).startswith("err"), bad
    assert d.desk.ipc("yarn", **{"from": a, "to": a}).startswith("err")
    assert d.desk.ipc("yarn", **{"from": a, "to": "w99"}).startswith("err")
    d.do("close_window", id=a)
    d.do("close_window", id=b)
    go(d, 50)


def takes(d):
    """What each kind of window does with a line."""
    a = window(d, "text_editor", "a", 2, 2)
    f = window(d, "figlet_text", "loud", 70, 2, text="hm")
    c = window(d, "cube", "cube", 70, 30)
    p = window(d, "pour", "pour", 2, 30, text="once")
    e = window(d, "text_editor", "e", 110, 30, w=30)
    for w in (f, c, p):
        tie(d, a, w)
    tie(d, a, e, do="window_title id=" + e + " title=%28{words}%29")
    write(d, a, "good evening & id=" + c)
    go(d, 130)
    said = "good evening & id=" + c
    assert text(d, f) == [said]
    titles = {w["id"]: w["title"] for w in d.do("get_state")["windows"]}
    assert titles[c] == said and titles[e] == f"({said})", titles
    assert " ".join(text(d, p)) == "once " + said, text(d, p)

    path = f"/tmp/yarn{os.getpid()}.json"                             # a saved desk keeps its strings, and not what they run
    try:
        assert d.desk.ipc("export_state", path=path) == "ok"
        d.do("close_all")
        go(d, 50)
        assert d.do("yarn_state")["yarns"] == []
        assert d.desk.ipc("import_state", path=path) == "ok"
        go(d, 5)
    finally:
        os.unlink(path)
    back = d.do("yarn_state")["yarns"]
    kinds = {w["id"]: w["type"] for w in d.do("get_state")["windows"]}
    assert sorted(kinds[y["to"]] for y in back) == sorted(["figlet_text", "cube", "pour", "text_editor"]), back
    assert all(y["do"] == "" and y["carries"] for y in back), back
    d.do("close_all")
    go(d, 50)


def follows(d):
    a, b = window(d, "text_editor", "a", 2, 2), window(d, "text_editor", "b", 420, 160)
    y = tie(d, a, b)
    write(d, a, "a long way")
    d.do("yarn_follow", id=y)
    go(d, 80)
    x, row = place(d, b)
    assert 0 <= x <= 160 and 0 <= row <= 50, (x, row)
    assert d.desk.focused() == b, d.desk.focused()
    d.do("yarn_follow")                                               # from the last window, back
    go(d, 80)
    assert d.do("pan_state")["x"] < 60 and d.desk.focused() == a, d.do("pan_state")
    d.do("pan_home")
    go(d, 500)
    assert text(d, b) == ["a long way"], "it arrives where nobody can see"
    d.do("close_all")
    go(d, 50)


def press(d, x, y, button=0):
    d.desk.person_mouse("down", x, y, button)
    if button < 64:
        d.desk.person_mouse("up", x, y, button)


def string_at(d, col):
    d.do("desk_frame", file=f"{d.dir}/h")
    ch = read_cells(f"{d.dir}/h")[0]
    return next(r for r in range(1, 48) if 0x2801 <= ch[r, col] <= 0x28FF)


def by_hand(d):
    """A person ties, plucks, reels and cuts with the mouse, in real time."""
    d.do("desk_clock", rate=1)
    a, b = window(d, "text_editor", "a", 2, 2), window(d, "text_editor", "b", 80, 2)
    d.do("focus_window", id=a)
    d.do("yarn_start")
    d.desk.person_mouse("move", 70, 20)                               # it hangs from the pointer until a window is clicked
    time.sleep(.3)
    press(d, 90, 6)
    y = wait(lambda: d.do("yarn_state")["yarns"], 3)
    assert y and (y[0]["from"], y[0]["to"]) == (a, b), y
    y = y[0]["id"]
    time.sleep(1.6)
    long = yarn(d, y)["length"]
    press(d, 60, string_at(d, 60), 65)                                # the wheel, down
    assert wait(lambda: yarn(d, y)["length"] == long + 3, 3), yarn(d, y)
    time.sleep(1.2)
    time.sleep(1.5)
    press(d, 60, string_at(d, 60))
    assert wait(lambda: "pluck" in str(d.do("hear")), 3), d.do("hear")["summary"]
    time.sleep(1.5)
    press(d, 60, string_at(d, 60), 2)                                 # the right button
    assert wait(lambda: not d.do("yarn_state")["yarns"], 4), d.do("yarn_state")
    tie(d, a, b)                                                      # typed, and sent with Enter; then dragged by the title
    d.do("focus_window", id=a)
    d.desk.person_type("by hand")
    d.desk.person_keys("Enter")
    assert wait(lambda: text(d, b) == ["by hand"], 6), text(d, b)
    was = place(d, a)
    d.desk.person_mouse("down", 100, 3)
    for x in range(102, 130, 3):
        d.desk.person_mouse("drag", x, 5)
        time.sleep(.06)
    assert place(d, a)[0] > was[0] + 15, "it comes along while the other is still held"
    d.desk.person_mouse("up", 129, 5)
    d.do("focus_window", id=a)
    d.do("yarn_start")
    d.desk.person_keys("Escape")
    assert wait(lambda: d.do("yarn_state")["loose"] is None, 3)


def terminal(d):
    t = d.do("open_terminal", x=2, y=2, w=60, h=12, exec="sh -c 'read x; seq 3; read x; echo two words; read x'")["id"]
    e = window(d, "text_editor", "e", 100, 2)
    tie(d, t, e)
    y = tie(d, e, t, run=1)
    time.sleep(.5)
    d.do("yarn_send", id=y, text="go")
    assert wait(lambda: text(d, e)[-1:] == ["3"], 8), text(d, e)
    d.do("yarn_send", id=y, text="on")
    assert wait(lambda: text(d, e)[-1:] == ["two words"], 8), text(d, e)


def machines(d):
    """A knob that a string turns, and a note that goes from one machine to the other."""
    a = d.do("open_tb303", x=2, y=2, play=1, pattern="C C! . Eb", cutoff=50)["id"]
    m = d.do("open_ms20", x=2, y=28)["id"]
    e = window(d, "text_editor", "ball", 120, 10, w=20, h=6)
    y = tie(d, a, e, turn="cutoff", slack=24)
    cut = lambda: d.do("tb303", action="state", id=a)["knobs"]["cutoff"]
    go(d, 10)
    assert cut() < 8, cut()
    d.do("yarn", id=y, slack=12)
    go(d, 10)
    assert 40 < cut() < 60, cut()
    d.do("yarn", id=y, slack=0)
    go(d, 10)
    assert cut() > 90, cut()
    assert yarn(d, y)["turn"] == "cutoff"
    assert d.desk.ipc("yarn", id=y, turn="nose").startswith("err")
    n = tie(d, a, m)
    go(d, 150)
    assert yarn(d, n)["carried"] > 3, yarn(d, n)
    assert any(h["window"] == m for h in d.do("hear", seconds=4)["heard"])
    f = window(d, "text_editor", "f", 120, 30, w=20, h=6)
    assert d.desk.ipc("yarn", **{"from": e, "to": f, "turn": "cutoff"}).startswith("err")
    d.do("close_all")
    go(d, 50)


def main():
    only = sys.argv[1:]
    with SteppedDesk("yarn", binary=BIN, cols=160, rows=50) as d:
        for part in (carries, hangs, knots, takes, follows, by_hand, terminal, machines):
            if not only or part.__name__ in only:
                part(d)
                print("ok", part.__name__, flush=True)
    print("yarn: ok")


if __name__ == "__main__":
    main()
