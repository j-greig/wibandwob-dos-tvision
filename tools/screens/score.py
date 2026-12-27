#!/usr/bin/env python3
"""Does a written screen do what its brief asked? Opens each one on a real desk and runs the brief's checks.

  python3 tools/screens/score.py DIR [--briefs FILE] [--row "round 1"] [--sheet OUT.png]

DIR holds NAME.app for each brief NAME. Each is written once; what counts is that it opens and passes every check.
Prints a line for each brief and "right N of M"; --row adds that to scores.tsv in DIR. The checks are explained at the
top of briefs.txt.
"""
import argparse
import json
import os
import re
import shlex
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "..", "tests", "resident")]
from resident_lib import NO_LLM, Desk  # noqa: E402

from screen import FAMILY, Screen  # noqa: E402

KEYS = {"enter": "Enter", "tab": "Tab", "esc": "Escape", "space": "Space", "up": "Up", "down": "Down", "left": "Left", "right": "Right", **{f"f{n}": f"F{n}" for n in range(1, 11)}}


def read(path):
    """{name: (kind, asked, [check, ...])}"""
    out, name, part = {}, None, None
    for line in open(path):
        line = line.rstrip("\n")
        if line.startswith("== "):
            name, kind = (s.strip() for s in line[3:].split("|"))
            out[name] = [kind, "", []]
            part = "ask"
        elif name and line.strip() == "--":
            part = "checks"
        elif name and line.strip() and part == "ask":
            out[name][1] += (" " if out[name][1] else "") + line.strip()
        elif name and line.strip():
            out[name][2].append(line.strip())
    return {k: tuple(v) for k, v in out.items()}


def places(s, words):
    return [(x, y) for y, line in enumerate(s.lines) for x in (m.start() for m in re.finditer(re.escape(words), line))]


def look(desk, wid, words):
    """The words are on the screen, or wrapped over its lines, or in what the window says it holds (large letters)."""
    s = Screen(desk, wid)
    if words.lower() in s.text.lower():
        return True
    said = json.loads(desk.ipc("window_text", id=wid)).get("lines", [])
    return any(words.lower() in line.lower() for line in said) and not any(k in words for k in ("\n",))


def one(desk, wid, text, check):
    """"" when the check holds, or what was wrong."""
    what, *a = shlex.split(check)
    def until(cond, secs=1.2):
        t = time.time()
        while time.time() - t < secs:
            if cond():
                return True
            time.sleep(0.1)
        return cond()
    if what == "see":
        return "" if until(lambda: look(desk, wid, a[0])) else f"does not show \"{a[0]}\""
    if what == "soon":
        return "" if until(lambda: look(desk, wid, a[1]), float(a[0])) else f"never shows \"{a[1]}\""
    if what == "not":
        return "" if until(lambda: a[0] not in Screen(desk, wid).text) else f"shows \"{a[0]}\""
    if what == "press":
        r = desk.ipc("app_press", id=wid, what=a[0])
        return "" if r.startswith("{") else r
    if what == "fill":
        for line in text.splitlines():
            m = re.match(r"\s*field\s+(\w+)\s+(.*)", line)
            if m and m.group(2).split(" : ")[0].strip().rstrip(":") == a[0]:
                r = desk.ipc("app_set", id=wid, what=m.group(1), to=a[1])
                return "" if r.startswith("{") else r
        return f"no field labelled \"{a[0]}\""
    if what == "key":
        for _ in range(int(a[1]) if len(a) > 1 else 1):
            desk.person_keys(KEYS.get(a[0], a[0]))
            time.sleep(0.12)
        return ""
    if what == "type":
        desk.person_type(a[0])
        return ""
    if what == "wait":
        time.sleep(float(a[0]))
        return ""
    if what in ("paper", "ink"):
        n, need = Screen(desk, wid).share(2 if what == "paper" else 1, sum((tuple(FAMILY[c]) for c in a[0].split("+")), ())), float(a[1])
        return "" if n >= need else f"{a[0]} {what} is {n:.0f}%, not {a[1]}%"
    if what == "walk":
        r = desk.ipc("app_walk", id=wid, way=a[0], steps=a[1] if len(a) > 1 else 1)
        time.sleep(0.12)
        return "" if r.startswith("{") else r
    if what == "colour":
        s = Screen(desk, wid)
        n = max(s.share(1, FAMILY[a[0]]), s.share(2, FAMILY[a[0]]))
        return "" if n >= float(a[1]) else f"{a[0]} is {n:.0f}%, not {a[1]}%"
    if what == "papers":
        n = Screen(desk, wid).papers()
        return "" if n >= int(a[0]) else f"{n} grounds, not {a[0]}"
    if what in ("beside", "above"):
        def ok():
            s = Screen(desk, wid)
            p, q = places(s, a[0]), places(s, a[1])
            return any((abs(y - v) <= 8 and x < u) if what == "beside" else y < v for x, y in p for u, v in q)
        return "" if until(ok) else f"\"{a[0]}\" is not {what} \"{a[1]}\""
    raise ValueError(f"no such check: {check}")


def run(desk, name, text, checks):
    """(what was wrong or "", the window as cells when it opened)"""
    r = desk.ipc("app_write", called=name, text=text)
    if not r.startswith("{"):
        return "does not open: " + r, None
    called = json.loads(r)["called"]
    desk.ipc("open_app", called=called)
    wid = json.loads(desk.ipc("app_state")).get("id")
    time.sleep(0.15)
    shot = Screen(desk, wid)
    wrong = []
    for c in checks:
        try:
            why = one(desk, wid, text, c)
        except Exception as e:
            why = f"{type(e).__name__}: {e}"
        if why:
            wrong.append(f"{c}: {why}")
            break                                     # what follows leans on it
    desk.ipc("close_window", id=wid)
    return "; ".join(wrong), shot


def sheet(shots, path):
    """All the screens in one picture, in the order they came."""
    sys.path.insert(0, os.path.join(HERE, ".."))
    import screens_paint
    screens_paint.sheet(shots, path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("dir")
    ap.add_argument("--briefs", default=os.path.join(HERE, "briefs.txt"))
    ap.add_argument("--only", default="", help="names, with commas")
    ap.add_argument("--row", default="")
    ap.add_argument("--sheet", default="")
    a = ap.parse_args()
    briefs = read(a.briefs)
    names = [n for n in briefs if (not a.only or n in a.only.split(",")) and (a.only or os.path.exists(f"{a.dir}/{n}.app"))]
    desk = Desk(f"score{os.getpid()}", cols=132, rows=52, env=NO_LLM).start()
    right, shots = 0, []
    try:
        for n in names:
            path = f"{a.dir}/{n}.app"
            why, shot = run(desk, n, open(path).read(), briefs[n][2]) if os.path.exists(path) else ("not written", None)
            right += not why
            if shot:
                shots.append((n, shot.rows))
            print(f"{'right' if not why else 'WRONG':6} {n:22} {why}", flush=True)
    finally:
        desk.stop()
    print(f"right {right} of {len(names)}")
    if a.row:
        with open(f"{a.dir}/scores.tsv", "a") as f:
            f.write(f"{a.row}\t{right}\t{len(names)}\n")
    if a.sheet and shots:
        sheet(shots, a.sheet)
    return 0


if __name__ == "__main__":
    sys.exit(main())
