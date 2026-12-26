#!/usr/bin/env python3
"""The desk's one clock: it stops, steps and repeats itself, and a slow desk is slow all over (docs/desk-clock.md)."""
import os
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(Path(__file__).resolve().parent)]
from resident_lib import NO_LLM, Desk  # noqa: E402

MOVING = ["orbit", "torus", "life", "snake", "mycelium", "deep_signal"]


def frame(d, name, ms=0):
    path = f"/tmp/wibwob_{d.name}.{name}"
    r = d.ipc("desk_step", ms=ms, file=path) if ms else d.ipc("desk_frame", file=path)
    assert r.strip() in ("ok", '"ok"'), r
    data = open(path, "rb").read()
    os.unlink(path)
    return data


def show(k):
    """One desk of everything that moves, stepped 60 frames."""
    d = Desk(f"clock{os.getpid()}{k}", cols=160, rows=50, env={**NO_LLM, "WWDOS_SOUND_OUT": "off", "WWDOS_SEED": "7", "WWDOS_RATE": "0"}).start()
    try:
        d.ipc("desk_clock", wall="2026-12-26T03:00")
        for i, t in enumerate(MOVING):
            r = d.ipc("create_window", type=t, x=i % 3 * 52, y=i // 3 * 23, w=50, h=22)
            assert "err" not in r, (t, r)
        d.ipc("sprite", name="walker", text="o/", x=2, y=3, to_x=140, to_y=30, ms=2400, air=2, win="")
        d.ipc("weather", action="snow")
        out = [frame(d, "a", 40) for _ in range(60)]
        still = frame(d, "s")
        time.sleep(0.6)
        assert frame(d, "s") == still, "a stopped desk moved by itself"
        d.ipc("pointer", x=1, y=1)
        d.ipc("pointer", x=41, y=1, ms=400, ease="linear")
        d.ipc("desk_step", ms=200, hands=1)
        assert abs(d.j("glide_state")["pointers"][0]["x"] - 21) < 0.1, "hands go on"
        assert '"wall":"2026-12-26T03:00:02"' in d.ipc("desk_clock"), d.ipc("desk_clock")
        return out
    finally:
        d.stop()


def slow():
    """At a quarter of the pace a two second walk takes eight."""
    d = Desk(f"slow{os.getpid()}", env=NO_LLM).start()
    try:
        d.ipc("desk_clock", rate="0")
        ms = d.j("desk_clock")["ms"]
        d.ipc("desk_clock", catch=600, over=300)
        d.ipc("desk_step", ms=200)
        assert abs(d.j("desk_clock")["ms"] - ms - 600) <= 2, "it gains two for each one"
        assert abs(d.j("desk_clock")["catching"] - 200) <= 2
        d.ipc("desk_step", ms=400)
        assert abs(d.j("desk_clock")["ms"] - ms - 1200) <= 2, "and then goes at its own pace"
        assert d.ipc("desk_clock", catch=-500, over=400).startswith("err")
        d.ipc("desk_clock", rate="0.25")
        d.ipc("sprite", name="w", text="x", x=0, y=3, to_x=100, to_y=3, ms=2000, air=2, win="")
        time.sleep(2.0)
        x = [s for s in d.j("sprite_state")["sprites"] if s["name"] == "w"][0]["x"]
        assert 15 < x < 40, f"after 2 real seconds the walker is at {x} of 100"
        d.ipc("desk_clock", rate="16")
        time.sleep(0.4)
        x = [s for s in d.j("sprite_state")["sprites"] if s["name"] == "w"][0]["x"]
        assert x == 100, x
        assert d.ipc("desk_clock", rate="-1").startswith("err")
        assert d.ipc("desk_step", ms="0").startswith("err")
    finally:
        d.stop()


def main():
    with ThreadPoolExecutor(3) as pool:
        a, b, c = pool.submit(show, "a"), pool.submit(show, "b"), pool.submit(slow)
        c.result()
        a, b = a.result(), b.result()
    moved = len({x for x in a})
    assert moved > 50, f"only {moved} of 60 frames differ"
    bad = [i for i in range(60) if a[i] != b[i]]
    if bad:
        import struct
        w, h = struct.unpack("<ii", a[0][:8])
        i = bad[0]
        cells = [((k - 8) // 8 % w, (k - 8) // 8 // w) for k in range(8, len(a[i]), 8) if a[i][k:k + 8] != b[i][k:k + 8]]
        raise AssertionError(f"two runs differ in {len(bad)} frames, first {i}, {len(cells)} cells, such as {[(x, y, a[i][8 + 8 * (y * w + x):][:6], b[i][8 + 8 * (y * w + x):][:6]) for x, y in cells[:6]]}")
    print("desk clock: ok")


if __name__ == "__main__":
    main()
