#!/usr/bin/env python3
"""One text through several windows (docs/pour.md), on a desk whose clock is stepped."""
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
from resident_lib import NO_LLM, Desk, wait  # noqa: E402

TEXT = "one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen"


def main():
    d = Desk(f"pour{os.getpid()}", cols=120, rows=40, env={**NO_LLM, "WWDOS_SOUND_OUT": "off", "WWDOS_RATE": "0"}).start()

    def ok(cmd, **kv):
        r = d.ipc(cmd, **kv)
        assert not r.startswith("err"), (cmd, kv, r)
        return r

    def pour():
        return d.j("pour_state")["streams"][0]

    def whole():
        """Every word is in one window or counted as having none, in the order that it was written."""
        s = pour()
        got = " ".join(w["text"] for w in s["windows"] if w["text"]).split()
        assert got == s["text"].split()[:len(got)] and len(got) + s["over"] == len(s["text"].split()), s
        return s

    try:
        ok("open_pour", text=TEXT, x=2, y=2, w=24, h=4)
        a = pour()["windows"][0]["id"]
        s = whole()
        assert s["windows"][0]["text"] == "one two three four five six seven eight" and s["over"] == 8, s
        ok("desk_step", ms=1500)             # the words pour in through the +N, on the desk's clock
        at = wait(lambda: [(y, l.index("+8")) for y, l in enumerate(d.screen()) if "+8" in l])
        assert at, "the last window says how many words have no room"

        # the person asks for the rest by a click on the number
        row, col = at[0]
        d.person_mouse("down", col, row)
        d.person_mouse("up", col, row)
        assert wait(lambda: len(pour()["windows"]) == 2), pour()
        ok("desk_step", ms=1500)
        s = whole()
        b = s["windows"][1]["id"]
        assert s["windows"][1]["text"].startswith("nine ten") and s["moving"] == 0, s

        # narrower: words leave for the next window, and are on their way for a moment
        ok("resize_window", id=a, width=18, height=4)
        s = whole()
        assert s["windows"][0]["text"] == "one two three four five six" and s["moving"], s
        ok("desk_step", ms=100)
        assert pour()["moving"], "a word takes its time"
        ok("desk_step", ms=1500)
        assert not pour()["moving"]
        ok("resize_window", id=a, width=60, height=4)
        assert whole()["windows"][0]["text"].endswith("sixteen"), pour()

        # typing in the first pushes words out of it, and the hands go with the caret
        ok("resize_window", id=a, width=24, height=4)
        ok("desk_step", ms=1500)
        ok("focus_window", id=a)
        d.person_keys("Home")
        d.person_type("zero and a half ")
        assert wait(lambda: pour()["text"].startswith("zero and a half one")), pour()
        assert whole()["windows"][0]["text"] == "zero and a half one two three four five", pour()
        ok("pour_edit", find="and a half ", put="")
        assert pour()["text"].startswith("zero one two")
        assert d.ipc("pour_edit", find="nothing like it", put="x").startswith("err")
        ok("pour_edit", find="zero ")
        d.person_keys("Down", "Down")
        assert wait(lambda: d.focused() == b), "down from the last row is the first row of the next window"

        # rolled up it holds nothing; closed, its words go on
        ok("roll", id=a, on=1, ms=0)
        ok("desk_step", ms=1500)
        assert whole()["windows"][0]["text"] == "", pour()
        ok("roll", id=a, on=0, ms=0)
        ok("desk_step", ms=1500)
        assert whole()["windows"][0]["text"].startswith("one two")
        ok("close_window", id=a)
        s = whole()
        assert len(s["windows"]) == 1 and s["windows"][0]["text"].startswith("one two"), s
        assert "one text runs through" in d.ipc("describe", id=b)

        ok("open_pour", stream="pour1", n=0, x=60, y=20, w=16, h=3)       # one put in front of it
        assert whole()["windows"][1]["id"] == b
        for w in whole()["windows"]:
            ok("close_window", id=w["id"])
        assert d.j("pour_state")["streams"] == []
        ok("open_pour", text="a\n\nverylongwordthatcannotfitinanywindow ok\n", x=2, y=2, w=12, h=9)
        assert "ok" in pour()["windows"][0]["text"] and pour()["over"] == 0, pour()
        ok("close_window", id=pour()["windows"][0]["id"])

        # big letters are as wide as they are, a gap after each, and 5 high; a word taken out leaves its place to the others, which glide there
        ok("open_pour", text="I do not miss you.", big=1, x=2, y=2, w=56, h=12)
        ok("desk_step", ms=1500)
        assert whole()["over"] == 0 and wait(lambda: any("▌" in l or "▐" in l for l in d.screen())), "the letters are drawn big"
        r = ok("pour_edit", find="not ", put="")
        assert r == "ok x=19 y=3", r
        assert pour()["text"] == "I do miss you." and pour()["moving"] == 2, pour()
        ok("desk_step", ms=1500)
        assert pour()["moving"] == 0
        ok("resize_window", id=pour()["windows"][0]["id"], width=20, height=7)
        assert whole()["windows"][0]["text"] == "I do", pour()
        ok("close_window", id=pour()["windows"][0]["id"])

        # big=2: twice that, a cell for each dot; letters never touch; the count is as big as the words, on a line that makes room for it
        ok("open_pour", text="Tom, you", big=2, tail="big", x=2, y=2, w=56, h=22, title="")
        ok("desk_step", ms=1500)

        def gaps():          # the screen may still be one drawing behind on a busy machine
            solid = [x for x in range(52) if any(l[4 + x:5 + x] == "█" for l in d.screen()[4:13])]
            return sum(b - a > 2 for a, b in zip(solid, solid[1:]))
        assert wait(lambda: gaps() == 6), "a gap of two cells after each letter: " + "\n".join(d.screen())
        assert whole()["over"] == 0
        ok("resize_window", id=pour()["windows"][0]["id"], width=46, height=12)
        ok("desk_step", ms=1500)
        assert whole()["windows"][0]["text"] == "Tom," and pour()["over"] == 1, pour()
        assert "█" in "".join(l[36:47] for l in d.screen()[4:14]) and not any("+1" in l for l in d.screen()), d.screen()
        ok("close_window", id=pour()["windows"][0]["id"])
        ok("open_pour", text="last", x=2, y=2, w=12, h=9)
        assert d.ipc("pour_more", stream="nobody").startswith("err")
    finally:
        d.stop()
    print("pour: ok")


if __name__ == "__main__":
    main()
