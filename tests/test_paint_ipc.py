#!/usr/bin/env python3
"""The paint canvas through the socket: create, cell, line, rect, text, grid, export, and what is refused.

Starts its own desktop (tmux and socket name PAINT_TEST_NAME, default painttest) and stops it after.

    WWDOS_BIN=build/app/wwdos python3 tests/test_paint_ipc.py
"""
import base64
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "resident"))
from resident_lib import Desk, Results, run_suite  # noqa: E402

R = Results()


def b64(data):
    return "base64:" + base64.b64encode(data).decode()


def test_paint(desk):
    print("paint")
    state = desk.ipc("get_state")
    R.check(len(state) > 0, "get_state returns non-empty response")
    R.check("windows" in state, "get_state contains windows key")
    r = desk.ipc("create_window", type="paint").lower()
    R.check("ok" in r or "success" in r, f"create_window type=paint succeeds ({r})")
    wins = [w for w in desk.state()["windows"] if "paint" in (w["title"] + w["type"]).lower()]
    R.check(len(wins) > 0, "Paint window appears in get_state")
    wid = wins[-1]["id"]

    def ok(cmd, **kv):
        want = "ok 6" if cmd == "paint_grid" else "ok"
        r = desk.ipc(cmd, id=wid, **kv)
        R.check(r.startswith(want), f"{cmd} returns {want} ({r[:60]!r})")

    ok("paint_cell", x=5, y=5, fg=14, bg=1)
    ok("paint_line", x0=0, y0=0, x1=10, y1=10)
    ok("paint_rect", x0=2, y0=2, x1=12, y1=8)
    ok("paint_text", x=3, y=3, text="HELLO", fg=15, bg=0)
    ok("paint_grid", x=1, y=8, w=3, h=2, chars=b64(b"AB  CD"), attrs=b64(bytes([0x0E, 0x30, 0, 0, 0x0B, 0x08])))
    out = desk.ipc("paint_export", id=wid)
    R.check("AB" in out, "paint_grid first row is in the export")
    R.check(" CD" in out, "paint_grid second row is in the export")
    r = desk.ipc("paint_grid", id=wid, x=0, y=0, w=4, h=4, chars=b64(b"x"), attrs=b64(b"x"))
    R.check(r.startswith("err"), f"paint_grid refuses too few bytes ({r[:60]!r})")
    R.check("text" in out, "paint_export returns JSON with text key")
    R.check("HELLO" in out, "exported text contains HELLO from paint_text")
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "paint_export.txt")
        ok("paint_export", path=path)
        R.check(os.path.exists(path) and "HELLO" in open(path).read(), "exported file contains HELLO")

    R.check("err" in desk.ipc("paint_cell", x=0, y=0), "paint_cell without id returns error")
    R.check("err" in desk.ipc("paint_cell", id="nonexistent_id", x=0, y=0), "paint_cell with bad id returns error")
    R.check("err" in desk.ipc("paint_text", id="x"), "paint_text with missing params returns error")
    R.check("new_paint_canvas" in desk.ipc("get_capabilities"), "new_paint_canvas in capabilities")


if __name__ == "__main__":
    run_suite(R, {"paint": test_paint}, Desk(os.environ.get("PAINT_TEST_NAME", "painttest")))
