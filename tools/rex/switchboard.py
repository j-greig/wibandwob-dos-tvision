"""Show the Rex workspace in Works when installed, or in a terminal anywhere."""
import argparse
from contextlib import contextmanager
import curses
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
DECK = ROOT / "modules-private/works/screens/switchboard"
WORKS = ROOT / "build-works/works"
RELAY = ROOT / "tools/rex/wibwob_relay.lua"
GROUPS = ["Waiting on you", "Failed", "Working", "Done"]


def read(live, name):
    try:
        return (live / name).read_text(errors="replace").splitlines()
    except FileNotFoundError:
        return []


def cards(live):
    groups = {name: [] for name in GROUPS}
    group = None
    for line in read(live, "switch.board"):
        key, _, value = line.partition(" ")
        if key == "column":
            group = groups.get(value)
        elif key == "card" and group is not None:
            group.append(value)
    lines = []
    for i, name in enumerate(GROUPS):
        entries = groups[name]
        lines.append((i + 1, f" {len(entries):2}  {name.upper()}"))
        for entry in sorted(entries):
            message, _, session = entry.rpartition(" #")
            lines.append((0, f"     {message}  [{session}]"))
        lines.append((0, ""))
    return lines


def terminal(screen, live, relay):
    if curses.has_colors():
        for i, colour in enumerate([curses.COLOR_YELLOW, curses.COLOR_RED,
                                    curses.COLOR_CYAN, curses.COLOR_GREEN], 1):
            curses.init_pair(i, colour, curses.COLOR_BLACK)
    curses.curs_set(0)
    screen.timeout(200)
    offset = 0
    while relay.poll() is None:
        rows, cols = screen.getmaxyx()
        screen.erase()

        def draw(y, text, attr=0):
            if 0 <= y < rows and cols > 1:
                try:
                    screen.addnstr(y, 0, text, cols - 1, attr)
                except curses.error:
                    pass  # resize or a double-width glyph at the edge

        lines = cards(live)
        height = max(1, rows - 5)
        offset = min(max(offset, 0), max(0, len(lines) - height))
        draw(0, " REX / SWITCHBOARD ".ljust(cols), curses.A_REVERSE | curses.A_BOLD)
        for y, (colour, line) in enumerate(lines[offset:offset + height], 2):
            draw(y, line, curses.color_pair(colour) | curses.A_BOLD if colour else 0)
        data = dict(line.split(" ", 1) for line in read(live, "switch.data") if " " in line)
        draw(rows - 2, "  " + data.get("waiting", "Connecting to Rex..."), curses.A_BOLD)
        draw(rows - 1, f" q quit   ↑↓ scroll    {data.get('reports', 0)} reports   {data.get('bells', 0)} bells ".ljust(cols),
             curses.A_REVERSE)
        key = screen.getch()
        if key in (ord("q"), 27):
            return
        if key in (ord("j"), curses.KEY_DOWN):
            offset += 1
        if key in (ord("k"), curses.KEY_UP):
            offset -= 1
    raise RuntimeError("Rex relay stopped")


@contextmanager
def process(argv, **kwargs):
    child = subprocess.Popen(argv, **kwargs)
    try:
        yield child
    finally:
        if child.poll() is None:
            child.terminate()
            try:
                child.wait(timeout=3)
            except subprocess.TimeoutExpired:
                child.kill()
                child.wait()


def show(live, sock, works):
    live.mkdir(parents=True, exist_ok=True)
    if works:
        shutil.copyfile(DECK / "switchboard.deck", live / "switchboard.deck")
        (live / "switch.feed").write_text("me @rex\n")
    token = f"start-{time.monotonic_ns()}"
    args = ["rex", "do", str(RELAY), "--all", f"repo={ROOT}", f"sock={sock}", f"board={live}", f"ready={token}"]
    with (live / "relay.log").open("w") as log, process(
            args, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT) as relay:
        try:
            if not works:
                return curses.wrapper(terminal, live, relay)
            # Works snapshots its watch timestamps on the first timer tick.
            # Opening earlier can leave the initial empty board on screen.
            deadline = time.monotonic() + 15
            while read(live, "switch.ready") != [token]:
                if relay.poll() is not None or time.monotonic() >= deadline:
                    raise RuntimeError("No initial Rex snapshot")
                time.sleep(.05)
            with process([WORKS, live / "switchboard.deck"]) as deck:
                while relay.poll() is None:
                    try:
                        return deck.wait(timeout=.25)
                    except subprocess.TimeoutExpired:
                        pass
                raise RuntimeError("Rex relay stopped")
        except RuntimeError as err:
            print(err, read(live, "relay.log")[-3:], file=sys.stderr)
            return 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("socket", nargs="?", default="/tmp/wwdos.sock")
    parser.add_argument("--terminal", action="store_true", help="use the built-in terminal view")
    args = parser.parse_args()
    if not shutil.which("rex"):
        parser.error("install Rex and put it on PATH (docs/rex.md)")
    works = not args.terminal and (DECK / "switchboard.deck").is_file() and os.access(WORKS, os.X_OK)
    for sig in (signal.SIGHUP, signal.SIGTERM):
        signal.signal(sig, signal.default_int_handler)
    try:
        if os.environ.get("SWITCHBOARD_DIR"):
            return show(Path(os.environ["SWITCHBOARD_DIR"]), args.socket, works)
        with tempfile.TemporaryDirectory(prefix="switchboard-") as directory:
            return show(Path(directory), args.socket, works)
    except KeyboardInterrupt:
        return 0


if __name__ == "__main__":
    sys.exit(main())
