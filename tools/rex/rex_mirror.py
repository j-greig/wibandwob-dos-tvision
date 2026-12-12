#!/usr/bin/env python3
"""Show a live Rex terminal (a block) in this terminal, and type into it. Inside a WibWob-DOS desk
terminal window this makes the desk a small retro Rex client:

    cmd:open_rex block=<id or label> [session=<name>] [fit=1]       # app: opens a window running this
    python3 tools/rex/rex_mirror.py BLOCK [-s SESSION] [--fit] [--fps N]

How it works, and why not a stream: Rex has a data connection for a block's output (API data.connect,
a WebSocket at /api/data with subprotocol rex.data.terminal.v1), but its framing is not documented and
`rex block stream` answers "not implemented" in Rex 1.0.1. So this polls the block's `format` method
(vt: escape sequences that redraw the screen with colours and the cursor) up to --fps times a second,
slowing to 2 a second while nothing changes, and redraws only on a change. Keys go back with the block's
`write` method. The block's program status (OSC 7501) is re-reported to this terminal, so the desk
window shows the Rex program's mark and the desk passes it up again.

--fit asks Rex to size the block to this terminal (it applies at once when no client owns the block).
Docs: docs/rex.md.
"""
from __future__ import annotations

import argparse
import base64
import json
import os
import re
import select
import shutil
import signal
import subprocess
import sys
import termios
import time
import tty


def rex_bin() -> str:
    return shutil.which("rex") or os.path.expanduser("~/.local/bin/rex")


def call(args: list[str], method: str, payload: dict | None = None) -> dict | None:
    argv = [rex_bin(), "block", "call", *args, method]
    if payload is not None:
        argv.append(json.dumps(payload))
    # stdin is the person's keyboard (raw): never let rex read it
    r = subprocess.run(argv, capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=10)
    if r.returncode != 0:
        return None
    try:
        return json.loads(r.stdout or "{}")
    except ValueError:
        return None


def status_seq(rec: dict) -> str:
    body = "state=" + rec.get("state", "idle")
    if rec.get("id"):
        body += ":id=" + rec["id"]
    for k in ("kind", "app"):
        if rec.get(k):
            body += f":{k}={rec[k]}"
    if rec.get("progress") is not None:
        body += f":progress={rec['progress']}"
    for k in ("title", "msg"):
        if rec.get(k):
            body += f":{k}=" + base64.b64encode(rec[k].encode()).decode()
    return f"\x1b]7501;{body}\x1b\\"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("block")
    ap.add_argument("-s", "--session")
    ap.add_argument("--fit", action="store_true")
    ap.add_argument("--fps", type=float, default=10)
    a = ap.parse_args()
    out = sys.stdout.buffer

    # Resolve labels once. A mirror of our own block would otherwise feed its
    # status (and keystrokes) straight back to itself, even after the job clears.
    info = subprocess.run([rex_bin(), "block", "inspect", a.block, "--json",
                           *(["-s", a.session] if a.session else [])],
                          capture_output=True, stdin=subprocess.DEVNULL, timeout=10)
    if info.returncode:
        sys.stderr.buffer.write(info.stderr)
        return 1
    block_id = json.loads(info.stdout)["block"]["block_id"]
    target = ["-b", block_id]
    watching_self = block_id == os.environ.get("REX_BLOCK")
    label = a.block if len(a.block) < 20 else a.block[-6:]
    out.write(f"\x1b]2;Rex: {label}{' in ' + a.session if a.session else ''}\x07".encode())

    def fit(*_):
        if a.fit and not watching_self:
            cols, rows = shutil.get_terminal_size()
            call(target, "resize", {"columns": cols, "rows": rows})
    fit()
    signal.signal(signal.SIGWINCH, fit)

    fd = sys.stdin.fileno()
    old = termios.tcgetattr(fd) if os.isatty(fd) else None
    if old:
        tty.setraw(fd)
    last, last_status, quiet_since = None, None, time.time()
    next_status = 0.0
    try:
        out.write(b"\x1b[?1049h\x1b[2J")
        while True:
            r = call(target, "format", {"format": "vt", "extra_cursor": True})
            if r is None:
                out.write(b"\x1b[0m\r\n[the Rex block closed or cannot be read]\r\n")
                out.flush()
                time.sleep(1.5)
                return 1
            content = r.get("content", "")
            if content != last:
                last, quiet_since = content, time.time()
                # paint over the old screen without clearing it first (no flicker): each row goes to its own
                # place and clears its end; autowrap is off, so a block wider than this terminal is cut at the
                # right edge. A taller block shows the rows that keep its cursor on screen.
                body, crow, ccol = content, 0, 0
                m = re.search(r"\x1b\[(\d+);(\d+)H$", body)
                if m:
                    body, crow, ccol = body[:m.start()], int(m.group(1)) - 1, int(m.group(2)) - 1
                lines = body.split("\r\n")
                cols, rows = shutil.get_terminal_size()
                top = max(0, crow - rows + 1)
                shown = lines[top:top + rows]
                frame = "\x1b[?25l\x1b[?7l"
                for i in range(rows):
                    frame += f"\x1b[{i + 1};1H\x1b[0m" + (shown[i] if i < len(shown) else "") + "\x1b[0m\x1b[K"
                frame += f"\x1b[?7h\x1b[{crow - top + 1};{ccol + 1}H\x1b[?25h"
                out.write(frame.encode("utf-8", "replace"))
                out.flush()
            now = time.time()
            if not watching_self and now >= next_status:   # the Rex program's status, re-reported here once a second
                next_status = now + 1.0
                st = call(target, "program_status") or {}
                recs = st.get("records", [])
                key = json.dumps(recs, sort_keys=True)
                if key != last_status:
                    seq = "\x1b]7501;state=clear\x1b\\" + "".join(status_seq(x) for x in recs)
                    out.write(seq.encode())
                    out.flush()
                    last_status = key
            wait = 1.0 / a.fps if now - quiet_since < 3 else 0.5
            ready, _, _ = select.select([fd], [], [], wait)
            if ready:
                data = os.read(fd, 4096)
                if not data:
                    return 0
                if watching_self:
                    continue
                call(target, "write", {"data": data.decode("utf-8", "replace")})
                quiet_since = time.time()
    finally:
        if old:
            termios.tcsetattr(fd, termios.TCSADRAIN, old)
        out.write(b"\x1b[?1049l")
        out.flush()


if __name__ == "__main__":
    sys.exit(main())
