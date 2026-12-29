#!/usr/bin/env python3
"""Tapes of the desk, from outside it (docs/tape.md): what is on one, a video of it, and whether it still plays the same.

    python3 tools/tape.py list                              the tapes in WWDOS_HOME (default ~/.wwdos)
    python3 tools/tape.py read TAPE [--at 12.5]             what happened, or the screen at a moment
    python3 tools/tape.py mp4 TAPE -o film.mp4 [--scale 2]  a video (tools/cast_to_video.py; needs uv and ffmpeg)
    python3 tools/tape.py replay TAPE [--bin wwdos] [--speed 4] [--show]
        plays it into a clean desk of its own and compares the last screen. Exit 0 when it is the same.
    python3 tools/tape.py once OUT.png 'create_window type=text_editor x=2 y=1 w=40 h=10' 'send_text id=w1 content="hello"'
        a desk for where Unix sockets are blocked (no tmux, no IPC): it starts in a pty, does the lines in order, and is
        gone. The last screen as text and as OUT.png, and which lines were refused. Exit 1 when any was.
        '@2.5 open_cube' runs that line 2.5 s after the start; the ones after it follow at --gap. '-' reads lines from stdin.
        A film: lines 'desk_record action=start file=/tmp/a.cast' and, later, 'desk_record action=stop'; then cast_to_video.py.
        Refused lines are not named while it films: try the lines without the recording first.

TAPE is a name from the list or a path to a .cast. A bug report is a tape and the line that replays it.
"""
import argparse
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import time

from rexdesk import DEFAULT_BIN, Desk

HOME = os.environ.get("WWDOS_HOME") or os.path.expanduser("~/.wwdos")
HERE = os.path.dirname(os.path.abspath(__file__))


def find(tape):
    for path in (tape, os.path.join(HOME, "TAPES", tape), os.path.join(HOME, "TAPES", tape + ".cast")):
        if os.path.isfile(path):
            return path
    sys.exit(f"no tape {tape} in {HOME}/TAPES")


def events(path):
    """The head of a cast and its events, without a last line that was cut off."""
    with open(path, "rb") as f:      # bytes: the last line can be cut off inside a letter
        head = json.loads(f.readline())
        out = []
        for line in f:
            if line.endswith(b"\n"):
                out.append(json.loads(line))
    return head, out


def clock(s):
    return f"{int(s) // 60}:{s % 60:04.1f}"


def cmd_list(_):
    folder = os.path.join(HOME, "TAPES")
    for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
        if name.endswith(".cast"):
            head, ev = events(os.path.join(folder, name))
            kinds = [e[1] for e in ev]
            print(f"{name[:-5]:32} {head['width']}x{head['height']}  {clock(ev[-1][0] if ev else 0)}  "
                  f"{kinds.count('c')} commands  {kinds.count('p')} keys and clicks")


def cmd_read(a):
    _, ev = events(find(a.tape))
    if a.at is not None:
        with player(a, play=False) as d:
            print("\n".join(d.ipc_json("tape_read", called="tape", at=a.at)["screen"]))
        return
    for t, kind, text in ev:
        if kind == "m":
            print(f"{clock(t)}  -- {text}")
        elif kind == "c":
            c = json.loads(text)
            args = " ".join(f"{k}={v[:40]!r}" if " " in v or len(v) > 40 else f"{k}={v}" for k, v in c["kv"].items())
            print(f"{clock(t)}  {c['by']}: {c['name']} {args}{'' if c['ok'] else '  (refused)'}")


def cmd_mp4(a):
    sys.exit(subprocess.call(["uv", "run", os.path.join(HERE, "cast_to_video.py"), find(a.tape), "-o", a.out, "--scale", str(a.scale), "--fps", str(a.fps)]))


def player(a, play=True):
    """A clean desk the size of the tape, with the tape in it."""
    path = find(a.tape)
    head, _ = events(path)
    env = {"WWDOS_WARM": "0", **({"WWDOS_TAPE_PLAY": "tape", "WWDOS_TAPE_SPEED": str(a.speed)} if play else {})}
    d = Desk(f"tape{os.getpid()}", cols=head["width"], rows=head["height"], env=env, binary=getattr(a, "bin", None), backend="tmux")
    shutil.rmtree(d.home, ignore_errors=True)
    os.makedirs(os.path.join(d.home, "TAPES"))
    shutil.copy(path, os.path.join(d.home, "TAPES", "tape.cast"))
    return d


def cmd_replay(a):
    _, ev = events(find(a.tape))
    end = ev[-1][0] if ev else 0
    with player(a) as d:
        t0 = time.time()
        while not (played := d.ipc_json("tape_state").get("played")):
            if time.time() - t0 > end / a.speed + 30:
                sys.exit("the desk did not finish the tape")
            time.sleep(0.2)
        want = d.ipc_json("tape_read", called="tape", at=end)["screen"]
        got = [r.rstrip() for r in d.capture().split("\n")]
        if a.show:
            print("\n".join(got))
    # The menu bar's face and the status line belong to the desk that plays, not to the tape.
    differ = [y for y in range(1, len(want) - 1) if (got[y] if y < len(got) else "") != want[y]]
    print(f"{played['acts']} commands and {played['inputs']} keys and clicks played, {played['left_out']} left out; "
          + ("the last screen is the same" if not differ else f"{len(differ)} of {len(want)} rows differ: {differ[:12]}"))
    sys.exit(1 if differ else 0)


def cmd_once(a):
    out = os.path.abspath(a.out)
    ans = os.path.splitext(out)[0] + ".ans"
    if os.path.exists(ans):
        os.unlink(ans)
    lines = [x for x in (sys.stdin.read().splitlines() if a.lines == ["-"] else a.lines) if x.strip() and not x.startswith("#")]
    ev, t = [], 0.5
    for line in lines:
        name, *words = shlex.split(line)
        if name.startswith("@"):
            at = float(name[1:])
            if ev and at < ev[-1][0]:
                sys.exit(f"earlier than the line before it: {line}")
            t, name, words = at, words[0], words[1:]
        if bad := [w for w in words if "=" not in w]:
            sys.exit(f"not name=value: {' '.join(bad)}   in: {line}")
        ev.append((t, name, dict(w.split("=", 1) for w in words)))
        t += a.gap
    end = t + a.wait
    # A tape says which lines were refused, and puts a red dot in the menu bar: it stops before the picture, and there is none in a film.
    filming = any(name == "desk_record" for _, name, _ in ev)
    ev += [] if filming else [(end - 0.4, "tape", {"action": "stop"})]
    ev.append((end, "screenshot", {"path": ans}))
    d = Desk(f"once{os.getpid()}", cols=a.cols, rows=a.rows, backend="pty", cmd=[DEFAULT_BIN],
             env={"WWDOS_WARM": "0", "WWDOS_TAPE_PLAY": "lines", "WWDOS_TAPE_ALLOW": "out", "WWDOS_TAPE": "0" if filming else "done"})
    folder = os.path.join(d.home, "TAPES")
    os.makedirs(folder)
    with open(os.path.join(folder, "lines.cast"), "w") as f:
        print(json.dumps({"version": 2, "width": a.cols, "height": a.rows}), file=f)
        print(json.dumps([0, "o", " "]), file=f)      # a tape without a frame is no tape
        for t, name, kv in ev:
            act = {"by": a.actor, "source": "visitor", "name": name, "id": "", "ok": True, "kv": kv}
            print(json.dumps([round(t, 3), "c", json.dumps(act, separators=(",", ":"))]), file=f)      # the desk reads it without blanks
    try:
        with d:
            t0 = time.time()
            while not os.path.exists(ans) and time.time() - t0 < end + 5:
                time.sleep(0.05)
            time.sleep(0.2)
        if not os.path.exists(ans):
            with open(d.log) as f:
                sys.exit("no last screen: the desk did not start, or a line opened a dialog that waits for an answer.\n" + f.read()[-600:])
        done = [] if filming else [json.loads(e[2]) for e in events(os.path.join(folder, "done.cast"))[1] if e[1] == "c"]
        done = [c for c in done if c["by"] == a.actor]
    finally:
        shutil.rmtree(d.home, ignore_errors=True)
        for left in (d.log, d.sock):
            if os.path.exists(left):
                os.unlink(left)
    with open(ans) as f:
        print(re.sub(r"\x1b\[[0-9;]*m", "", f.read()))
    refused = [line for line, c in zip(lines, done) if not c["ok"]]
    for line in refused:
        print("refused:", line)
    subprocess.run([sys.executable, os.path.join(HERE, "ansi_to_png.py"), ans, "-o", out], check=True)
    sys.exit(1 if refused else 0)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="what", required=True)
    sub.add_parser("list").set_defaults(run=cmd_list)
    p = sub.add_parser("read")
    p.add_argument("--at", type=float)
    p.set_defaults(run=cmd_read)
    p.add_argument("tape")
    p = sub.add_parser("mp4")
    p.add_argument("tape")
    p.add_argument("-o", "--out", required=True)
    p.add_argument("--scale", type=int, default=2)
    p.add_argument("--fps", type=int, default=25)
    p.set_defaults(run=cmd_mp4)
    p = sub.add_parser("replay")
    p.add_argument("tape")
    p.add_argument("--bin")
    p.add_argument("--speed", type=float, default=2)
    p.add_argument("--show", action="store_true")
    p.set_defaults(run=cmd_replay)
    p = sub.add_parser("once")
    p.add_argument("out")
    p.add_argument("lines", nargs="+")
    p.add_argument("--actor", default="visitor")
    p.add_argument("--gap", type=float, default=0.3, help="seconds between two lines")
    p.add_argument("--wait", type=float, default=1, help="seconds after the last one")
    p.add_argument("--cols", type=int, default=120)
    p.add_argument("--rows", type=int, default=36)
    p.set_defaults(run=cmd_once)
    a = ap.parse_args()
    a.run(a)


if __name__ == "__main__":
    main()
