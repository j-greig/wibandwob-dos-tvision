#!/usr/bin/env python3
"""Windows that push each other along (docs/solid.md), stepped so nothing races."""
import os
import random
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
from resident_lib import NO_LLM, Desk, wait  # noqa: E402

COLS, ROWS = 140, 45


def main():
    d = Desk(f"solid{os.getpid()}", cols=COLS, rows=ROWS, env={**NO_LLM, "WWDOS_SOUND_OUT": "off", "WWDOS_RATE": "0"}).start()

    def at(i):
        w = d.windows()[i]
        return w["x"], w["y"], w.get("w", w.get("width")), w.get("h", w.get("height"))

    def ok(cmd, **kv):
        r = d.ipc(cmd, **kv)
        assert not r.startswith("err"), (cmd, kv, r)
        return r

    def step(ms=40):
        ok("desk_step", ms=ms)

    def put(i, x, y, w, h):
        ok("glide", id=i, x=x, y=y, w=w, h=h, ms=0)
        step(20)

    def overlaps():
        r = [(w["x"], w["y"], w.get("w", w.get("width")), w.get("h", w.get("height"))) for w in d.windows().values()]   # all at one moment
        return [(p, q) for n, p in enumerate(r) for q in r[n + 1:]
                if p[0] < q[0] + q[2] and q[0] < p[0] + p[2] and p[1] < q[1] + q[3] and q[1] < p[1] + p[3]]

    def fresh_row():
        ok("solid", on=0)
        put(a, 2, 5, 30, 12), put(b, 40, 5, 30, 12), put(c, 80, 5, 30, 12)
        ok("solid", on=1)

    try:
        a, b, c = d.editor(2, 5, 30, 12, "one"), d.editor(40, 5, 30, 12, "two"), d.editor(80, 5, 30, 12, "three")
        assert d.j("solid_state")["on"] is False
        assert d.ipc("solid", id=a, stay=1).startswith("err"), "stay means nothing while windows are not solid"
        assert d.ipc("solid", id="w99", stay=1).startswith("err")

        # a pushes b, b pushes c, and no frame on the way shows one over another
        fresh_row()
        ok("glide", id=a, x=30, ms=400, ease="linear")
        for _ in range(12):
            step()
            assert not overlaps(), overlaps()
        assert at(a)[0] == 30 and at(b)[0] == 60 and at(c)[0] == 90, (at(a), at(b), at(c))
        assert at(b)[2] == at(c)[2] == 30
        assert b in next(w for w in d.j("solid_state")["windows"] if w["id"] == a)["touches"]

        # and it is one step to undo
        ok("desk_undo")
        step()
        assert [at(i)[0] for i in (a, b, c)] == [2, 40, 80], [at(i) for i in (a, b, c)]

        # against the edge they squeeze, and then the one that pushes can go no further
        ok("glide", id=a, x=139, ms=400, ease="linear")
        for _ in range(12):
            step()
            assert not overlaps(), overlaps()
        assert (at(b)[2], at(c)[2]) == (12, 12) and at(c)[0] + 12 == COLS and at(a) == (COLS - 24 - 30, 5, 30, 12), [at(i) for i in (a, b, c)]
        squeezed = next(w for w in d.j("solid_state")["windows"] if w["id"] == c)
        assert squeezed["w"] == 12 and squeezed["full_w"] == 30
        # given room they grow back
        ok("glide", id=a, x=2, ms=0)
        step(2500)
        assert at(b)[2] == at(c)[2] == 30 and not overlaps(), (at(b), at(c))

        # one that stays: a stops at it, and stretching stops at it too
        fresh_row()
        ok("solid", id=b, stay=1)
        ok("glide", id=a, x=60, ms=200)
        step(300)
        assert at(b) == (40, 5, 30, 12) and at(a) == (10, 5, 30, 12), (at(a), at(b))
        ok("resize_window", id=a, width=50, height=12)
        step()
        assert at(a) == (10, 5, 30, 12), at(a)
        # and it can still stretch, to both sides
        ok("glide", id=b, x=30, w=60, ms=200)
        step(300)
        assert at(b)[:1] + at(b)[2:3] == (30, 60) and at(a)[0] == 0 and at(c)[0] == 90 and not overlaps(), (at(a), at(b), at(c))

        # a window that opens makes room for itself; up and down work as left and right do
        fresh_row()
        new = d.editor(34, 6, 30, 12, "four")
        step()
        assert not overlaps(), overlaps()
        ok("close_window", id=new)
        fresh_row()
        put(b, 2, 20, 30, 12)
        ok("glide", id=a, y=12, ms=200)
        step(300)
        assert at(b)[1] == 24 and not overlaps(), (at(a), at(b))

        # never squeezed: least=0
        fresh_row()
        ok("solid", id=f"{b},{c}", least=0)
        ok("glide", id=a, x=139, ms=200)
        step(300)
        assert at(b)[2] == at(c)[2] == 30 and at(a)[0] == COLS - 90, [at(i) for i in (a, b, c)]

        # those that overlap when it is turned on are left alone, and so is a cascade
        ok("solid", on=0)
        put(a, 2, 5, 30, 12), put(b, 10, 8, 30, 12), put(c, 80, 5, 30, 12)
        ok("solid", on=1)
        step(200)
        assert at(a)[:2] == (2, 5) and at(b)[:2] == (10, 8)
        ok("cascade")
        step(400)
        was = [at(i) for i in (a, b, c)]
        ok("solid", on=0)
        ok("cascade")
        assert [at(i) for i in (a, b, c)] == was, (was, [at(i) for i in (a, b, c)])

        # by hand: the pointer drags a by its title, a real drag on the desk
        fresh_row()
        ok("focus_window", id=a)
        ok("desk_clock", rate=1)
        d.person_mouse("down", 14, 6)
        for x in range(16, 46, 3):
            d.person_mouse("drag", x, 6)
        wait(lambda: at(a)[0] == 31, 3)
        d.person_mouse("up", 43, 6)
        assert at(a)[0] == 31 and at(b)[0] == 61 and at(c)[0] == 91, [at(i) for i in (a, b, c)]
        ok("desk_undo")
        assert [at(i)[0] for i in (a, b, c)] == [2, 40, 80], [at(i) for i in (a, b, c)]
        ok("desk_clock", rate=0)

        # chance: six windows, several on their way at once, and never one over another
        rnd = random.Random(8)
        fresh_row()
        crowd = [a, b, c] + [d.editor(x, 24, 26, 10, f"n{x}") for x in (2, 40, 80)]
        step()
        ok("solid", id=b, stay=1)
        for n in range(200):
            w = rnd.choice(crowd)
            ok("glide", id=w, x=rnd.randrange(0, 110), y=rnd.randrange(0, 30), w=rnd.randrange(12, 60), h=rnd.randrange(4, 14), ms=rnd.choice((120, 400)))
            for _ in range(3):
                step()
                assert not overlaps(), (n, w, overlaps())
        print("solid windows: all passed")
    finally:
        d.stop()


main()
