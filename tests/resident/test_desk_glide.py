#!/usr/bin/env python3
"""Windows that travel, roll up and are moved by a pointer (docs/desk-glide.md), stepped so nothing races."""
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
from resident_lib import NO_LLM, Desk, wait  # noqa: E402


def main():
    d = Desk(f"glide{os.getpid()}", cols=140, rows=45, env={**NO_LLM, "WWDOS_SOUND_OUT": "off", "WWDOS_RATE": "0"}).start()

    def at(i):
        w = d.windows()[i]
        return w["x"], w["y"], w.get("w", w.get("width")), w.get("h", w.get("height"))

    def ok(cmd, **kv):
        r = d.ipc(cmd, **kv)
        assert not r.startswith("err"), (cmd, kv, r)
        return r

    def step(ms):
        ok("desk_step", ms=ms)

    try:
        a, b, c = d.editor(2, 2, 40, 12, "one"), d.editor(60, 8, 40, 12, "two"), d.editor(80, 20, 40, 12, "three")
        ok("send_text", id=a, content="first line here")
        ok("glide", id=a, x=50, y=20, ms=400, ease="linear")
        assert at(a)[:2] == (2, 2), "it left before the clock moved"
        step(200)
        assert at(a)[:2] == (26, 11), at(a)
        assert abs(d.j("glide_state")["moving"][0]["x"] - 26) < 0.01
        step(200)
        assert at(a) == (50, 20, 40, 12), at(a)
        assert not d.j("glide_state")["moving"]

        was = [at(i) for i in (a, b, c)]
        ok("glide", line="cascade", ms=400, stagger=40)
        assert [at(i) for i in (a, b, c)] == was, "the cascade jumped"
        step(600)
        glided = [at(i) for i in (a, b, c)]
        ok("cascade")
        assert [at(i) for i in (a, b, c)] == glided, "a glide ends where the command would have put them"
        assert d.ipc("glide", line="nonsense").startswith("err")

        ok("move_window", id=a, x=2, y=20)
        ok("move_window", id=b, x=60, y=20)
        ok("glide", line=f"move_window id={a} x=2 y=4", ms=400, ease="linear")
        ok("glide", line=f"move_window id={b} x=60 y=4", ms=400, ease="linear")
        assert len(d.j("glide_state")["moving"]) == 2, "a second glide stopped the first"
        assert d.ipc("glide", line="nonsense").startswith("err") and len(d.j("glide_state")["moving"]) == 2
        step(420)
        assert at(a)[:2] == (2, 4) and at(b)[:2] == (60, 4), (at(a), at(b))

        # a glide is one step of whoever sent it, and an undo that glides leaves the redo alone
        for k, i in enumerate((a, b, c)):
            ok("move_window", id=i, x=2 + k * 45, y=4, w=40, h=12)
        step(20)
        kept = len(d.j("look_steps")["undo"])
        here = [at(i) for i in (a, b, c)]
        for x in (10, 20):
            ok("glide", id=f"{a},{b}", by_x=x, ms=300)
            for _ in range(10):
                step(40)
        undo = d.j("look_steps")["undo"]
        assert len(undo) == kept + 2 and undo[0]["by"] == "visitor", undo[:4]
        gone = [at(i) for i in (a, b, c)]
        for line in ("desk_undo", "desk_undo"):
            ok("glide", line=line, ms=300)
            for _ in range(10):
                step(40)
        assert [at(i) for i in (a, b, c)] == here, ([at(i) for i in (a, b, c)], here, undo[:4])
        assert len(d.j("look_steps")["redo"]) == 2, d.j("look_steps")["redo"]
        for line in ("desk_redo", "desk_redo"):
            ok("glide", line=line, ms=300)
            step(400)
        assert [at(i) for i in (a, b, c)] == gone
        ok("glide", id=a, x=4, y=3, w=40, h=12, ms=0)
        ok("focus_window", id=a)
        ok("roll", id=a, ms=200)
        step(100)
        assert 1 < at(a)[3] < 12, at(a)
        step(120)
        assert at(a)[3] == 1, at(a)
        shot = d.screen() if hasattr(d, "screen") else ""
        ok("roll", id=a, ms=0)
        step(20)
        assert at(a) == (4, 3, 40, 12), at(a)
        assert "first line here" in "".join(d.j("window_text", id=a)["lines"])
        ok("roll", id="all", on=1, ms=0)
        step(20)
        assert {at(i)[3] for i in (a, b, c)} == {1}
        ok("roll", id="all", on=0, ms=0)
        step(20)

        x, y = at(a)[:2]
        for wheel, tall in ((64, 1), (65, 12)):
            d.person_mouse("down", x + 10, y + 1, wheel)
            assert wait(lambda: d.j("glide_state")["moving"]), "the wheel on a title bar rolls it"
            step(220)
            assert at(a)[3] == tall, at(a)

        ok("glide", id=b, x=70, y=20, w=40, h=12, ms=0)
        ok("glide", id=c, x=95, y=28, w=40, h=12, ms=0)
        ok("pointer", x=5, y=30)
        ok("pointer", to=b, at="title", ms=200, do="down")
        step(220)
        ok("pointer", by_x=-20, by_y=-10, ms=200, do="up")
        step(220)
        assert at(b)[:2] == (50, 10), at(b)
        ok("pointer", to=b, at="title", ms=0)
        step(20)
        assert d.ipc("pointer", do="down") == f"ok it has hold of {b}", "where it stands already it acts at once, and says what it holds"
        ok("pointer", by_x=4, ms=100, do="up")
        step(120)
        assert at(b)[:2] == (54, 10), at(b)
        assert d.ipc("pointer", name="lost", x=1, y=33, do="down").startswith("err there is no window at 1 33")
        ok("pointer", name="lost", show=0)
        ok("pointer", to=b, at="close", ms=100, do="click")
        step(120)
        for _ in range(20):
            if b not in d.windows():
                break
            step(20)
        assert wait(lambda: b not in d.windows()), "the pointer pressed the close box"   # presses are queued in real time
        ok("pointer", show=0)
        assert "pointer" not in d.ipc("sprite_state")

        # a sprite on a window is with it in every frame, by whole cells and between them, and a far edge that stays stands still
        ok("glide", id=c, x=4, y=3, w=30, h=20, ms=0)
        ok("sprite", name="s", win=c, text="Q", x=0, y=0, air=2)
        ok("glide", id=c, x=40, y=14, w=30, h=9, ms=300)
        for _ in range(8):
            step(37)
            x, y, w, h = at(c)
            assert y + h == 23 and wait(lambda: d.screen()[y + 2][x + 1] == "Q", 3), (at(c), d.screen()[y + 2])
            on = d.j("desk_layers", file=f"{d.home}/layers")["layers"]
            its = [(k["x"] % 1, k["y"] % 1) for k in on if k["id"] == c]
            assert not on or (len(its) == 2 and max(abs(a - b) for a, b in zip(*its)) < .001), on
    finally:
        d.stop()
    print("desk glide: ok")


if __name__ == "__main__":
    main()
