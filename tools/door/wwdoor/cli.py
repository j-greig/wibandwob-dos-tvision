"""The door's keeper commands (run by Wib and Wob's wake or by James, never by visitors).

    door.py shelf                        the disks on the shelf, and any that failed to load
    door.py triage [--days 7]            tickets, SCOREBOARD.md and DIGEST.json in the door's home
    door.py sandbox [--bin PATH]         play every queued guest disk once (a story needs a desk binary)
    door.py review                       list the queue
    door.py review QID accept|reject [--by NAME] [--why TEXT]
    door.py static OUT                   the recorded tier: a folder for any static host (Cloudflare Pages)
    door.py visit [--url URL]            one scripted visit through MCP (the smoke test)
"""
from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

from .door import Door


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(prog="door.py")
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("shelf")
    t = sub.add_parser("triage")
    t.add_argument("--days", type=float, default=7.0)
    s = sub.add_parser("sandbox")
    s.add_argument("--bin", default=os.environ.get("WWDOS_BIN", ""))
    r = sub.add_parser("review")
    r.add_argument("qid", nargs="?")
    r.add_argument("verdict", nargs="?", choices=["accept", "reject"])
    r.add_argument("--by", default=os.environ.get("USER", "keeper"))
    r.add_argument("--why", default="")
    st = sub.add_parser("static")
    st.add_argument("out")
    st.add_argument("--fire-seconds", type=float, default=60.0)
    st.add_argument("--guestbook", action="store_true", help="publish GUESTS.TXT too (visitor words, public)")
    v = sub.add_parser("visit")
    v.add_argument("--url", default="")
    a = ap.parse_args(argv)
    door = Door()

    if a.cmd == "shelf":
        for card in door.shelf()["disks"]:
            print(f"{card['id']:10} {card['kind']:6} {card['origin']:5} {card['title']}")
        for bad in door.bad_disks:
            print("unreadable:", bad)
        return 0
    if a.cmd == "triage":
        from .triage import run
        d = run(door.home, a.days)
        print((door.home / "SCOREBOARD.md").read_text())
        print(f"digest: {door.home / 'DIGEST.json'} ({len(d['tickets'])} tickets)")
        return 0
    if a.cmd == "sandbox":
        from .sandbox import Queue
        for res in Queue(door.home).play_all(a.bin):
            print(json.dumps(res, ensure_ascii=False))
        return 0
    if a.cmd == "review":
        from .sandbox import Queue
        q = Queue(door.home)
        if not a.qid:
            for qid, state in q.items():
                print(f"{qid}  {state.get('state'):8} {state.get('kind', ''):6} {state.get('title', '')}"
                      f"{'  FLAGGED' if state.get('flags') else ''}")
            return 0
        if not a.verdict:
            print(json.dumps(q.state_of(a.qid), indent=1, ensure_ascii=False))
            return 0
        print(json.dumps(q.review(a.qid, a.verdict == "accept", a.by, a.why), ensure_ascii=False))
        return 0
    if a.cmd == "static":
        from .static import build
        print(json.dumps(build(door, Path(a.out), a.fire_seconds, a.guestbook), indent=1))
        return 0
    if a.cmd == "visit":
        here = Path(__file__).resolve().parents[1]
        cmd = [sys.executable, str(here / "visitor.py")] + (["--url", a.url] if a.url else [])
        return subprocess.call(cmd)
    return 2
