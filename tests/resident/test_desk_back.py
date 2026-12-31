#!/usr/bin/env python3
"""The back of the desk (docs/yarn.md): the turn, the sockets and a person's hands on them, who walks there, and machines on strings."""
import sys
import time

from test_yarn import BIN, SteppedDesk, go, place, text, tie, wait, window, write, yarn


def rows(d):
    return ["".join(chr(c) for c in r if c) for r in d.step()[0]]


def strings(d):
    return {(y["from"], y["to"]): y for y in d.do("yarn_state")["yarns"]}


def turns(d):
    a, b = window(d, "text_editor", "Left", 4, 4), window(d, "text_editor", "Right", 100, 8)
    y = tie(d, a, b, slack=6)
    write(d, a, "mirror")
    go(d, 150)
    front, slack = rows(d), yarn(d, y)["slack"]
    d.do("desk_back")
    go(d, 14)
    half = d.do("desk_back_state")
    assert 0 < half["turned"] < 100, half
    go(d, 40)
    back = rows(d)
    assert d.do("desk_back_state")["turned"] == 100
    assert " Left " in back[6] and " Right " in back[10], back[6]
    assert "● Left" in back[12] and "Right ●" in back[8] and "○" in back[10], back[8:13]
    assert any("rorrim" in r for r in back) and not any("mirror" in r for r in back), "what is written shows the wrong way round"
    assert abs(yarn(d, y)["slack"] - slack) <= 1, (yarn(d, y), slack)
    write(d, a, "from behind")                                        # the desk goes on as it did
    go(d, 160)
    assert text(d, b)[-1] == ".from behind", text(d, b)
    new = window(d, "text_editor", "New", 60, 30)
    assert any(" New " in r for r in rows(d)) and "[■]" not in "".join(rows(d)), "one opened meanwhile shows its back"
    d.do("close_window", id=new)
    d.do("pan", dx=10, dy=0)
    go(d, 5)
    assert " Left " in rows(d)[6]
    d.do("pan_home")
    d.do("desk_back", on=0)
    go(d, 60)
    assert d.do("desk_back_state")["turned"] == 0 and rows(d)[8:9] != back[8:9] and any("mirror" in r for r in rows(d))
    assert front[4] == rows(d)[4]
    d.do("close_all")
    go(d, 50)


def drag(d, x, y, to_x, to_y):
    d.desk.person_mouse("down", x, y)
    for k in range(1, 9):
        d.desk.person_mouse("drag", x + (to_x - x) * k // 8, y + (to_y - y) * k // 8)
        time.sleep(.03)
    d.desk.person_mouse("up", to_x, to_y)
    time.sleep(.2)


def by_hand(d):
    d.do("desk_clock", rate=1)
    a, b, c = window(d, "text_editor", "a", 4, 4), window(d, "text_editor", "b", 100, 4), window(d, "text_editor", "c", 60, 30)
    d.desk.person_keys("M-o")
    assert wait(lambda: d.do("desk_back_state")["turned"] == 100, 4), d.do("desk_back_state")
    drag(d, 41, 8, 120, 9)                                            # from the free socket of a, to the back of b
    assert list(strings(d)) == [(a, b)], strings(d)
    d.do("yarn", **{"from": a, "to": b, "knots": "shout"})
    drag(d, 102, 8, 80, 36)                                           # pulled out there, and put into c
    assert list(strings(d)) == [(a, c)] and strings(d)[(a, c)]["knots"] == "shout", strings(d)
    was = place(d, b)
    drag(d, 120, 11, 116, 21)                                         # a back is taken anywhere
    assert place(d, b) == (was[0] - 4, was[1] + 10), (was, place(d, b))
    drag(d, 62, 34, 20, 44)                                           # and pulled out over nothing
    assert wait(lambda: not strings(d), 3), strings(d)
    d.desk.person_keys("F10")                                         # a menu lies over it
    d.desk.person_keys("Enter")
    assert wait(lambda: any("Open" in r for r in d.desk.screen()[:14]), 3), d.desk.screen()
    for _ in range(2):
        d.desk.person_keys("Escape")
        time.sleep(.6)                                                # or the next key makes it an Alt
    d.desk.person_keys("M-o")
    assert wait(lambda: d.do("desk_back_state")["turned"] == 0, 4), d.desk.screen()
    d.do("close_all")
    time.sleep(.3)
    d.do("desk_clock", rate=0)


def walks(d):
    ids = [window(d, "text_editor", t, x, y) for t, x, y in (("a", 4, 4), ("b", 60, 20), ("c", 110, 4))]
    ys = [tie(d, ids[0], ids[1], slack=5), tie(d, ids[1], ids[2], slack=5)]
    d.do("desk_back", on=1, now=1, walk="wib")
    seen, xs = set(), []
    for _ in range(500):
        go(d, 1)
        w = d.do("desk_back_state")["walking"][0]
        seen.add(w["on"])
        xs.append(w["x"])
    assert seen >= {*ys, ids[1]}, seen
    assert all(abs(p - q) <= 3 for p, q in zip(xs[2:], xs[3:])), "they walk, and do not jump"
    d.do("yarn_cut", all=1)
    go(d, 60)
    assert d.do("desk_back_state")["walking"], "with no string they wait"
    d.do("desk_back", on=0, walk="off")
    d.do("close_all")
    go(d, 60)
    assert d.desk.ipc("desk_back", walk="fred").startswith("err")


def machines(d):
    t = d.do("open_tr808", x=2, y=2, w=60, h=16, tempo=120)["id"]
    d.do("tr808", action="clear", all=1, id=t)
    for k in (0, 8):
        d.do("tr808", action="set_step", instrument="bd", step=k, active=1, id=t)
    d.do("tr808", action="set_step", instrument="ch", step=4, active=1, id=t)
    e, s = window(d, "text_editor", "e", 100, 2), window(d, "synth", "keys", 100, 30, w=50, h=14)
    k = d.do("open_tracker", x=2, y=30, w=50, h=14, text="# wwdos tracker\ntitle t\ntempo 120\nrpb 4\nchannels fm:lead\norder 0\npattern 0\n00 C-3 .. G08\n01 --- .. ...\n")["id"]
    y = tie(d, t, e, knots="only:bd")
    tie(d, k, s)
    d.do("tr808", action="play", id=t)
    d.do("tracker", action="play", id=k)
    go(d, 110)
    assert text(d, e) and set(text(d, e)) == {"bd"}, text(d, e)
    assert "C-3" in str(d.do("synth", action="state", id=s)["recent"]), "a note is played where it arrives"
    assert any(h["window"] == s for h in d.do("hear", seconds=2)["heard"])
    d.do("yarn", id=y, slack=40)
    go(d, 300)
    n = yarn(d, y)
    assert not n["carries"] and n["on_it"] + n["waiting"] <= 14 and n["lost"] >= 3, n   # what a slack one cannot hold is let go
    d.do("close_all")
    go(d, 50)


def main():
    only = sys.argv[1:]
    with SteppedDesk("back", binary=BIN, cols=160, rows=50) as d:
        for part in (turns, walks, machines, by_hand):
            if not only or part.__name__ in only:
                part(d)
                print("ok", part.__name__, flush=True)
    print("desk back: ok")


if __name__ == "__main__":
    main()
