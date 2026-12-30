#!/usr/bin/env python3
"""What the desk can do and what our pieces have used of it (docs/stretch.md).

  python3 tools/stretch.py dark [FOLDER ...]     commands no piece has used, by the page of the manual that explains them
  python3 tools/stretch.py used FOLDER ...       what each piece used, and which of it nobody had used before
  python3 tools/stretch.py twice FOLDER ...      helpers that several pieces wrote for themselves: the desk or its tools lack them
  python3 tools/stretch.py again FOLDER ...      plays finished pieces (film.py and film.mp4) on the desk as it is now and says which look different
                                                 from it, or from what `again --keep` last left (do that on a good day, before mending)

A piece is a folder with its scripts. What a stepped desk was asked is counted while it runs (used.json, tools/deskstep.py).
For a piece without one, the names of commands in its scripts are counted, which is only a good guess.
What was used before those folders is in tools/stretch_used.json; `used --keep` adds to it.
"""
import argparse
import ast
import collections
import json
import re
import signal
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
KEPT = Path(__file__).with_name("stretch_used.json")
QUOTED = re.compile(r"""["'](?:cmd:)?([a-z][a-z0-9_]+)[ "']|cmd:([a-z0-9_]+)""")
DRIVES = re.compile(r"deskfilm|widefilm|deskipc|deskstep|film_bubble|cmd:|rexdesk|\bd\.do\(|a_try")


def commands():
    """{name: what it says of itself}, from the sources, so no desk has to run."""
    row = re.compile(r'^\s*\{"([a-z][a-z0-9_]+)",\s*(.*)$')
    over_lines = re.compile(r'\{"([a-z][a-z0-9_]+)",\s*((?:"(?:[^"\\]|\\.)*"\s*)+),\s*(?:true|false)')
    said = {}
    for path in sorted((REPO / "app").glob("*.cpp")) + sorted((REPO / "app" / "sound").glob("*.cpp")):
        text = path.read_text(errors="replace")
        if not re.search(r"\bcommands = |Capability|Call& c", text):
            continue                      # a table of something else, such as the presets of a window
        for m in over_lines.finditer(text):
            said.setdefault(m[1], "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', m[2])))
        lines = text.splitlines()
        for i, line in enumerate(lines):
            m = row.match(line)
            texts = re.findall(r'"((?:[^"\\]|\\.)*)"', m[2]) if m else []
            if m and texts and i + 1 < len(lines) and lines[i + 1].lstrip().startswith('"'):      # what it says is on the line below
                texts += re.findall(r'"((?:[^"\\]|\\.)*)"', lines[i + 1])
            if texts and re.search(r"\b(true|false)\b|\w<", m[2]):
                said.setdefault(m[1], max(texts, key=len))
    return said


def scripts(folder):
    return [p for p in Path(folder).rglob("*.py") if p.stat().st_size < 400_000]


def used(folder, names):
    found = collections.Counter()
    for f in Path(folder).rglob("used.json"):
        found.update({k: v for k, v in json.loads(f.read_text()).items() if k in names})
    if not found:
        for f in scripts(folder):
            text = f.read_text(errors="replace")
            if DRIVES.search(text):
                found.update(n for m in QUOTED.finditer(text) if (n := m[1] or m[2]) in names)
    return found


def pages(names):
    """{name: the page that explains it}"""
    texts = {p.stem: p.read_text(errors="replace") for p in sorted((REPO / "docs").glob("*.md")) if p.stem not in ("stretch", "agent-api")}
    where = {}
    for n in names:
        count = {k: len(re.findall(rf"\b{n}\b", t)) for k, t in texts.items()}
        best = max(count, key=count.get)
        where[n] = best if count[best] else "no page explains these"
    return where


def again(folder, moments=8, keep=False):
    """How much of the picture is not what it was, at the worst of some moments: (share of cells, second, why). What it was: the stills
    `again --keep` left in as-it-was/, else its own film.mp4."""
    import subprocess
    import sys
    import tempfile
    import numpy as np
    from PIL import Image
    folder = Path(folder)
    was = folder / "as-it-was"
    with tempfile.TemporaryDirectory() as tmp:
        probe = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=nb_frames", "-of", "csv=p=0", str(folder / "film.mp4")], capture_output=True, text=True, check=True)
        frames = int(probe.stdout.strip().strip(","))
        at = [int(frames * (i + .5) / moments) for i in range(moments)]
        copy = Path(tmp) / folder.resolve().name
        subprocess.run(["cp", "-r", str(folder), str(copy)], check=True)
        r = subprocess.run([sys.executable, str(REPO / "tools" / "film.py"), "still", str(copy), *[str(f / 25) for f in at]], capture_output=True, text=True)
        if r.returncode:
            return 1, 0, (r.stderr.strip().splitlines() or ["it stopped"])[-1]
        if keep:
            subprocess.run(["rm", "-rf", str(was)], check=True)
            subprocess.run(["cp", "-r", str(copy / "stills"), str(was)], check=True)
            return 0, 0, ""
        worst = 0, 0, ""
        for f in at:
            name = f"{f / 25:07.2f}.png"
            now = np.asarray(Image.open(copy / "stills" / name).convert("RGB"), dtype=np.int16)
            old = Image.open(was / name).convert("RGB").tobytes() if (was / name).exists() else subprocess.run(["ffmpeg", "-v", "error", "-ss", str(max(0, f / 25 - .001)), "-i", str(folder / "film.mp4"), "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True, check=True).stdout
            h, w, _ = now.shape
            if len(old) != h * w * 3:
                return 1, 0, "another size"
            d = np.abs(now - np.frombuffer(old, np.uint8).reshape(h, w, 3)).mean(2)[:h // 20 * 20, :w // 20 * 20]
            share = float((d.reshape(h // 20, 20, w // 20, 20).mean((1, 3)) > 30).mean())
            worst = max(worst, (share, f / 25, ""))
        return worst


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("what", choices=["dark", "used", "twice", "again"])
    a.add_argument("folders", nargs="*")
    a.add_argument("--keep", action="store_true")
    a.add_argument("--least", type=int, default=3)
    o = a.parse_args()
    if o.what == "twice":
        seen = collections.defaultdict(dict)
        for folder in o.folders:
            for f in scripts(folder):
                try:
                    tree = ast.parse(f.read_text(errors="replace"))
                except SyntaxError:
                    continue
                for n in ast.walk(tree):
                    if isinstance(n, ast.FunctionDef) and not n.name.startswith("__"):
                        seen[n.name][folder] = max(seen[n.name].get(folder, 0), n.end_lineno - n.lineno + 1)
        for name, by in sorted(seen.items(), key=lambda s: (-len(s[1]), -sum(s[1].values()))):
            if len(by) >= o.least:
                print(f"{len(by):3} pieces, {sum(by.values()):4} lines  {name}")
        return
    if o.what == "again":
        changed = 0
        for folder in o.folders:
            share, t, why = again(folder, keep=o.keep)
            changed += share > .002
            print(f"{'DIFFERENT' if share > .002 else 'the same ':9} {folder}" + (f"  {why or f'{share:.1%} of the picture at {t:.2f} s'}" if share > .002 else ""))
        raise SystemExit(changed > 0)
    names = commands()
    kept = collections.Counter(json.loads(KEPT.read_text()) if KEPT.exists() else {})
    if o.what == "used":
        for folder in o.folders:
            now = used(folder, names)
            new = [n for n in now if not kept[n]]
            print(f"{folder}: {len(now)} commands: {' '.join(sorted(now))}\n  first time: {' '.join(sorted(new)) or 'none'}")
            kept.update({n: 1 for n in now})
        if o.keep:
            KEPT.write_text(json.dumps(dict(sorted(kept.items())), indent=0) + "\n")
        return
    for folder in o.folders:
        kept.update({n: 1 for n in used(folder, names)})
    dark = [n for n in names if not kept[n]]
    where, by = pages(dark), collections.defaultdict(list)
    for n in dark:
        by[where[n]].append(n)
    print(f"{len(names)} commands, {len(dark)} never used in a piece. docs/PAGE.md, then what is there:")
    for page, ns in sorted(by.items(), key=lambda b: -len(b[1])):
        print(f"\n{page}")
        for n in sorted(ns):
            print(f"  {n:20} {names[n][:110]}")


if __name__ == "__main__":
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    main()
