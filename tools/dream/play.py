#!/usr/bin/env python3
"""Use the dream desk in a terminal. There is no desk here: every screen is a net's guess at what your key or mouse did.

    python3 tools/dream/play.py NET_FOLDER            (needs torch and numpy; a terminal of 80 x 27 or more)
    uv run --with torch --with numpy tools/dream/play.py NET_FOLDER [NET_FOLDER ...] [--watch] [--from SCREEN.npz]

  --watch        it dreams by itself: made-up opens, drags and keys, one every --every seconds. Nothing but the dream on screen.
                 Your keys and mouse still go in. After --round of them it begins again, with the next net if you gave several.
  --from         the screen to begin from (still.py writes one beside each picture)

  letters, Enter, Backspace, arrows, Tab, Esc, F6     go to the dream as keys
  mouse                                               click; press, move and let go to drag (title bars move windows)
  1 to 6                                              open a window: editor, life, notebook, when, gallery, gradient
  [ and ]                                             cooler, hotter: at 0 it takes its best guess, above 0 it dreams
  Ctrl-R                                              begin again        Ctrl-Q   leave

It starts from one screen kept with the net (first.npz: an empty real desk), and never sees the real desk again.
"""
import os
import random
import select
import sys
import termios
import time
import tty
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))

EGA = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170), (85, 85, 85),
       (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]
KINDS = ["text_editor", "life", "notebook", "when", "gallery", "gradient"]
KEYS = ["none"] + list("abcdefghijklmnopqrstuvwxyz") + ["space", "enter", "backspace", "f6", "alt+f3", "up", "down", "left", "right", "tab", "esc"]
TICK, KEY, CLICK, DRAG, OPEN = range(5)
SEQ = {"[A": "up", "[B": "down", "[C": "right", "[D": "left", "[17~": "f6", "OA": "up", "OB": "down", "OC": "right", "OD": "left"}


def paint(cells, line, bar=()):
    """The screen, then a plain line under it, or `bar`: finished lines that stay in sight on the last rows of a window that is too short."""
    ch, ink, paper = cells
    out, tall = [], os.get_terminal_size(sys.stdout.fileno()).lines
    show = min(ch.shape[0], tall - len(bar))
    for y in range(show):
        last = None
        out.append(f"\x1b[{y + 1};1H")
        for x in range(ch.shape[1]):
            c = (int(ink[y, x]) & 15, int(paper[y, x]) & 15)
            if c != last:
                out.append("\x1b[38;2;%d;%d;%dm\x1b[48;2;%d;%d;%dm" % (*EGA[c[0]], *EGA[c[1]]))
                last = c
            out.append(chr(ch[y, x]) if ch[y, x] >= 32 else " ")
        out.append("\x1b[0m")
    for i, b in enumerate(bar or [line[:ch.shape[1]]] * (show < tall)):
        out.append(f"\x1b[{show + i + 1};1H\x1b[0m\x1b[2K{b}\x1b[0m")
    if show + len(bar) < tall:
        out.append("\x1b[J" if not bar else f"\x1b[{show + len(bar) + 1};1H\x1b[J")
    sys.stdout.write("".join(out))
    sys.stdout.flush()


def events(fd, wait):
    """What the person did since last time: ("key", name) | ("down" | "up" | "move", x, y) | ("quit",) | ("again",) | ("heat", step)."""
    if not select.select([fd], [], [], wait)[0]:
        return []
    data = os.read(fd, 4096).decode("utf-8", "replace")
    got, i = [], 0
    while i < len(data):
        c = data[i]
        if c == "\x1b" and data[i + 1:i + 3] == "[<":                    # a mouse report: ESC [ < button ; x ; y M or m
            j = i + 3
            while j < len(data) and data[j] not in "Mm":
                j += 1
            try:
                b, x, y = (int(v) for v in data[i + 3:j].split(";"))
                kind = "move" if b & 32 else "down" if data[j] == "M" else "up"
                if b & 3 == 0 or kind == "up":
                    got.append((kind, x - 1, y - 1))
            except ValueError:
                pass
            i = j + 1
            continue
        if c == "\x1b":
            for s, name in SEQ.items():
                if data.startswith(s, i + 1):
                    got.append(("key", name))
                    i += 1 + len(s)
                    break
            else:
                got.append(("key", "esc"))
                i += 1
            continue
        i += 1
        if c == "\x11" or c == "\x03":
            got.append(("quit",))
        elif c == "\x12":
            got.append(("again",))
        elif c == "\x14":
            got.append(("next",))
        elif c in "[]":
            got.append(("heat", -.1 if c == "[" else .1))
        elif c in "123456":
            got.append(("open", int(c)))
        elif c in "\r\n":
            got.append(("key", "enter"))
        elif c in "\x7f\x08":
            got.append(("key", "backspace"))
        elif c == "\t":
            got.append(("key", "tab"))
        elif c == " ":
            got.append(("key", "space"))
        elif c.lower() in KEYS:
            got.append(("key", c.lower()))
        else:
            got.append(("other", c))
    return got


def made_up(rnd):
    """Something a person might do, without looking."""
    q = rnd.random()
    if q < .4:
        w, h = rnd.randint(14, 44), rnd.randint(6, 15)
        x, y = rnd.randint(0, 78 - w), rnd.randint(1, 22 - h)
        return (OPEN, 0, rnd.randint(1, 6), x, y, x + w - 1, y + h - 1)
    if q < .75:
        x, y = rnd.randint(4, 70), rnd.randint(2, 18)
        return (DRAG, 0, 0, x, y, min(79, max(0, x + rnd.randint(-30, 30))), min(22, max(1, y + rnd.randint(-8, 8))))
    if q < .9:
        return (KEY, rnd.randint(1, 29), 0, 0, 0, 0, 0)
    return (CLICK, 0, 0, rnd.randint(0, 79), rnd.randint(1, 21), 0, 0)


def main():
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("nets", nargs="+", metavar="net")
    ap.add_argument("--watch", action="store_true")
    ap.add_argument("--from", dest="start")
    ap.add_argument("--heat", type=float, default=0.)
    ap.add_argument("--every", type=float, default=.5)
    ap.add_argument("--round", type=int, default=60)
    ap.add_argument("--seed", type=int)
    a = ap.parse_args()
    from desks import Dreamt
    dreams = [Dreamt(n, seed=a.seed if a.seed is not None else random.randrange(1 << 30)) for n in a.nets]
    dream = dreams[0]
    first = np.load(a.start or Path(a.nets[0]) / "first.npz")
    first = (first["ch"], first["ink"], first["paper"])
    dream.begin(first)
    rnd, heat, down, said, ms, done, due = random.Random(a.seed), a.heat, None, "", 0., 0, time.time() + 2
    fd = sys.stdin.fileno()
    old = termios.tcgetattr(fd)
    sys.stdout.write("\x1b[?1049h\x1b[?25l\x1b[?1002h\x1b[?1006h\x1b[2J")
    try:
        tty.setraw(fd)
        while True:
            line = f" THE DREAM  heat {heat:.1f}  {ms:3.0f} ms  1-6 open  [ ] heat  ^R again  ^Q leave   {said}"
            paint(dream.cells(), "" if a.watch else line)
            acts = []
            for e in events(fd, .05 if a.watch else .25):
                if e[0] == "quit":
                    return
                if e[0] == "again":
                    dream.begin(first)
                elif e[0] == "heat":
                    heat = min(2., max(0., heat + e[1]))
                elif e[0] == "key":
                    acts.append((KEY, KEYS.index(e[1]), 0, 0, 0, 0, 0))
                    said = f"key {e[1]}"
                elif e[0] == "open":
                    w, h = rnd.randint(20, 40), rnd.randint(8, 14)
                    x, y = rnd.randint(0, 78 - w), rnd.randint(1, 22 - h)
                    acts.append((OPEN, 0, e[1], x, y, x + w - 1, y + h - 1))
                    said = f"open {KINDS[e[1] - 1]}"
                elif e[0] == "down":
                    down = e[1:]
                elif e[0] == "up" and down:
                    x1, y1, x2, y2 = down[0], down[1] - 1, e[1], e[2] - 1          # the desk counts rows from under the menu bar
                    if 0 <= y1 < 23 and 0 <= x1 < 80:
                        x2, y2 = min(79, max(0, x2)), min(23, max(0, y2))
                        acts.append((CLICK, 0, 0, x1, y1, 0, 0) if (x1, y1) == (x2, y2) else (DRAG, 0, 0, x1, y1, x2, y2))
                        said = f"click {x1},{y1}" if (x1, y1) == (x2, y2) else f"drag {x1},{y1} to {x2},{y2}"
                    down = None
            if a.watch and time.time() >= due:
                due, done = time.time() + a.every, done + 1
                if done > a.round:
                    dream = dreams[(dreams.index(dream) + 1) % len(dreams)]
                    dream.begin(first)
                    done, due = 0, time.time() + 2
                else:
                    acts.append(made_up(rnd))
            if a.watch and not acts:
                continue
            t = time.time()
            for act in acts or [(TICK, 0, 0, 0, 0, 0, 0)]:
                dream.act(act, heat)
            ms = (time.time() - t) * 1000 / max(1, len(acts))
    finally:
        termios.tcsetattr(fd, termios.TCSADRAIN, old)
        sys.stdout.write("\x1b[?1006l\x1b[?1002l\x1b[?25h\x1b[?1049l")
        sys.stdout.flush()


if __name__ == "__main__":
    main()
