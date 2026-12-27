#!/usr/bin/env python3
"""A pane that looks ahead shows what then happens, a plan changes it, and a copy leaves nothing behind (docs/desk-ahead.md)."""
import os
import struct
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
from resident_lib import NO_LLM, Desk, wait  # noqa: E402

QUIET = {**NO_LLM, "WWDOS_SOUND_OUT": "off"}


def desk(name, **env):
    return Desk(f"ahead{name}{os.getpid()}", cols=120, rows=40, env={**QUIET, **env}).start()


def frame(d, cmd="desk_frame", **kv):
    path = f"/tmp/wibwob_{d.name}.f"
    r = d.ipc(cmd, file=path, timeout=20, **kv)
    assert not r.startswith("err"), (cmd, kv, r)
    data = open(path, "rb").read()
    os.unlink(path)
    w, h = struct.unpack("<ii", data[:8])
    lamp = h - 1        # the API lamp in the status line is on real time
    return [[b"" if y == lamp else data[8 + 8 * (y * w + x):][:6] for x in range(w)] for y in range(h)]


def patch(f, x, y, w, h):
    """The inside of a window at desk x, y; screen rows are one further down."""
    return [row[x + 1:x + w - 1] for row in f[y + 2:y + h]]


def children(d):
    pid = subprocess.run(["tmux", "-L", d.name, "list-panes", "-F", "#{pane_pid}"], capture_output=True, text=True).stdout.split()[0]
    out = subprocess.run(["ps", "-eo", "pid,ppid,stat,comm"], capture_output=True, text=True).stdout.splitlines()[1:]
    rows = [r.split() for r in out]
    family = {pid}
    for _ in range(4):
        family |= {r[0] for r in rows if r[1] in family}
    return sorted(r[0] for r in rows if r[0] in family and r[3] == "wwdos")


def stepped():
    """On a stopped, seeded desk the future comes true to the cell."""
    d = desk("s", WWDOS_SEED="7", WWDOS_RATE="0")
    try:
        for i, t in enumerate(["orbit", "life", "snake", "mycelium"]):
            assert "err" not in d.ipc("create_window", type=t, x=i % 2 * 60, y=i // 2 * 19, w=56, h=18)
        # ink: the future in one colour
        grey = dict(x=70, y=22, w=30, h=12)
        dim = d.j("open_ahead", s=1, ink=8, hold=800, **grey)["id"]
        for _ in range(3):
            d.ipc("desk_step", ms=40)
        assert len({c[4:] for row in patch(frame(d), **grey) for c in row}) == 1, "ink=8 is one colour"
        d.ipc("close_window", id=dim)

        d.ipc("weather", action="snow")
        d.ipc("sprite", name="walker", text="o/", x=2, y=3, to_x=110, to_y=30, ms=5000, air=2, win="")
        d.ipc("later", ms="2500", line="move_window id=w1 x=20 y=9")
        told = frame(d, "desk_ahead", ms=4000)
        now = frame(d)
        assert told != now
        again = frame(d)
        assert again == now, f"looking changed the desk: {[(x, y, now[y][x], again[y][x]) for y in range(40) for x in range(120) if now[y][x] != again[y][x]][:5]}"
        d.ipc("desk_step", ms=4000)
        came = frame(d)
        wrong = [(x, y) for y in range(40) for x in range(120) if told[y][x] != came[y][x]]
        assert not wrong, f"{len(wrong)} cells came out differently, from {wrong[:3]}"
        assert d.windows()["w1"]["x"] == 20, "the plan ran"

        # a pane shows its own patch, stays that far ahead, and goes when it is closed
        at = dict(x=40, y=8, w=40, h=16)
        pane = d.j("open_ahead", s=2, **at)["id"]
        d.ipc("desk_step", ms=40)
        assert d.j("ahead_state")["copies"] == [{"s": 2, "ahead_ms": 2000, "shown": True}], "not two seconds ahead"
        # what was planned was known, so the copy lives on when it is done; what nobody planned ends it
        for i in range(700):
            d.ipc("later", ms=400 + i // 100 * 40, line="sprite name=planned text=o x=3 y=3")
        d.ipc("desk_step", ms=40)
        first = children(d)
        d.ipc("desk_step", ms=800)
        assert children(d) == first, "a planned command threw the copy away"
        d.ipc("sprite", name="planned", text="x", x=4, y=3)
        d.ipc("desk_step", ms=40)
        assert children(d) != first, "a command that nobody planned must be seen"
        for _ in range(10):
            d.ipc("desk_step", ms=40)
        told = patch(frame(d), **at)
        first = children(d)
        assert len(first) == 2, first
        d.ipc("desk_step", ms=40)
        assert children(d) == first, "nothing was done, so the same copy goes on"
        d.ipc("close_window", id=pane)
        d.ipc("desk_step", ms=1960)
        assert len(children(d)) == 1, children(d)
        came = patch(frame(d), **at)
        wrong = sum(a != b for r, s in zip(told, came) for a, b in zip(r, s))
        assert not wrong, f"the pane was wrong in {wrong} cells"

        # what somebody does changes what is to come
        d.ipc("later", ms="1000", line="close_all")
        d.ipc("open_ahead", s=2, x=0, y=0, w=60, h=20)
        d.ipc("desk_step", ms=40)
        empty = patch(frame(d), 0, 0, 60, 20)
        d.ipc("later", clear=1)
        d.ipc("desk_step", ms=40)
        assert patch(frame(d), 0, 0, 60, 20) != empty
    finally:
        d.stop()


def tried():
    """A command tried on a copy: its answer and its picture, and no trace of it here."""
    d = desk("t")
    try:
        d.j("create_window", type="text_editor", x=2, y=2, w=30, h=10)
        home = Path(d.home)
        before = sorted((str(p), p.stat().st_size) for p in home.rglob("*") if p.is_file())
        a = d.j("desk_ahead", ms=500, line="create_window type=orbit x=50 y=5 w=40 h=20")
        assert '"id":"w2"' in a["said"] and len(a["rows"]) == 40, a["said"]
        assert "file" not in d.j("desk_ahead", ms=0)
        for line in ("tape action=start called=ghost", "leave text=ghost", "board_post text=ghost", "desk_ahead ms=1"):
            d.j("desk_ahead", ms=300, line=line)
        assert len(d.windows()) == 1
        assert sorted((str(p), p.stat().st_size) for p in home.rglob("*") if p.is_file()) == before, "a copy wrote a file"
        assert len(children(d)) == 1
        d.ipc("later", ms=1500, line="window_title id=w1 title=turned")
        a = d.j("desk_ahead", ask="get_state", until="turned", ms=4000)
        assert a["changes"] and 1300 <= a["ms"] <= 1700 and "turned" in a["then"] and "turned" not in a["now"], a
        a = d.j("desk_ahead", ask="get_state", until="never", ms=300)
        assert not a["changes"] and a["ms"] == 300, a
        assert "err may" in d.ipc("desk_ahead", ask="cascade", may="look", actor="guest")
        d.ipc("later", clear=1)
        for bad in (dict(ms=-1), dict(ms=999999)):
            assert d.ipc("desk_ahead", **bad).startswith("err")
        assert d.ipc("later", ms=5).startswith("err") and d.ipc("open_ahead", s=0).startswith("err")
        assert "err may" in d.ipc("later", ms=5, line="open_terminal", may="desk", actor="guest")
        assert "err" not in d.ipc("desk_ahead", ms=5, line="cascade", may="desk", actor="guest")
    finally:
        d.stop()


def live():
    """At real pace, beside a terminal: the pane keeps up, the terminal keeps its words, the desk ends clean."""
    d = desk("l")
    try:
        d.ipc("open_terminal", x=0, y=20, w=50, h=15, exec="sh -c 'for i in 1 2 3 4 5 6 7 8; do echo word$i; sleep 0.3; done; sleep 30'")
        d.ipc("sprite", name="w", text="@@@", x=0, y=10, to_x=110, to_y=10, ms=11000, air=2, win="")
        d.ipc("open_ahead", s=3, x=60, y=2, w=30, h=16)
        assert wait(lambda: any(c["shown"] for c in d.j("ahead_state")["copies"]), 8), "not two seconds ahead"
        assert wait(lambda: "@@@" in d.screen()[11][61:89], 6), "\n".join(d.screen())
        x = [s for s in d.j("sprite_state")["sprites"] if s["name"] == "w"][0]["x"]
        assert x < 58, f"the walker is at {x} and was to be seen before it came"
        assert wait(lambda: "word8" in "\n".join(d.screen()), 5), "\n".join(d.screen())
        text = "\n".join(d.screen())
        assert all(f"word{i}" in text for i in range(1, 9)), text
        t = time.time()
        for _ in range(20):
            d.ipc("get_canvas_size")
        assert time.time() - t < 3, "the desk has become slow"
        kids = children(d)
        d.ipc("ahead_turn", by="-1")
        assert wait(lambda: [c["s"] for c in d.j("ahead_state")["copies"]] == [2], 5)
        assert len(kids) <= 3, kids
    finally:
        d.stop()
    assert not children_named(d), "a copy outlived its desk"


def refused():
    """A planned command that is wrong says so somewhere."""
    d = desk("no", WWDOS_SEED="7", WWDOS_RATE="0")
    try:
        d.ipc("later", ms=100, line="move_window id=nobody x=1 y=1")
        d.ipc("later", ms=100, line="get_state")
        d.ipc("desk_step", ms=300)
        said = d.j("ahead_state")["refused"]
        assert len(said) == 1 and "nobody" in said[0]["line"] and "not found" in said[0]["said"], said
        d.ipc("later", clear=1)
        assert not d.j("ahead_state")["refused"]
    finally:
        d.stop()


def children_named(d):
    out = subprocess.run(["pgrep", "-af", f"WIBWOB_INSTANCE={d.name}"], capture_output=True, text=True).stdout
    return [r for r in out.splitlines() if "pgrep" not in r]


def main():
    with ThreadPoolExecutor(4) as pool:
        for r in [pool.submit(f) for f in (stepped, tried, live, refused)]:
            r.result()
    print("ok: the future comes true to the cell, a plan changes it, a try leaves no trace, and it keeps up live")


if __name__ == "__main__":
    main()
