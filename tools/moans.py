#!/usr/bin/env python3
"""What got in people's way on this machine, the most frequent first (docs/moans.md).

  python3 tools/moans.py [--md FILE] [--home DIR ...]   every desk's MOANS, the screens kit and tools/land.py
  python3 tools/moans.py --mended "WORDS"               this one is mended: hidden until it happens again

DIR is a desk's WWDOS_HOME; ~/.wwdos and $WWDOS_HOME are always read.
"""
import argparse
import json
import os
import pathlib
import time

KIT = pathlib.Path(os.environ.get("WWDOS_KIT_HOME") or pathlib.Path.home() / ".wwdos-kit")


def say(words, about):
    """One more, from a tool that has no desk."""
    KIT.mkdir(parents=True, exist_ok=True)
    with open(KIT / "moans.jsonl", "a") as f:
        f.write(json.dumps({"t": round(time.time()), "words": words[:2000], "name": about}) + "\n")


def gather(homes=()):
    """[(times, last, kind, about, words)], the most frequent first."""
    all_ = {}

    def add(times, last, kind, about, words):
        was = all_.get((kind, about, words), (0, 0))
        all_[kind, about, words] = (was[0] + times, max(was[1], last))

    for home in {pathlib.Path(h).expanduser().resolve() for h in (*homes, os.environ.get("WWDOS_HOME") or "~/.wwdos", "~/.wwdos")}:
        for line in (home / "MOANS").read_text().splitlines() if (home / "MOANS").exists() else ():
            cols = line.split("\t", 4)
            if len(cols) == 5:
                add(int(cols[0]), int(cols[1]), *cols[2:])
    for line in (KIT / "moans.jsonl").read_text().splitlines() if (KIT / "moans.jsonl").exists() else ():
        m = json.loads(line)
        add(1, m["t"], "said", m.get("name") or "-", " ".join(m["words"].split()))
    mended = json.loads((KIT / "mended.json").read_text()) if (KIT / "mended.json").exists() else {}
    rows = [(times, last, *key) for key, (times, last) in all_.items() if last > mended.get(key[2], 0)]
    return sorted(rows, key=lambda r: (-r[0], -r[1]))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--md")
    a.add_argument("--home", nargs="*", default=[])
    a.add_argument("--mended")
    o = a.parse_args()
    if o.mended:
        if not any(r[4] == o.mended for r in gather(o.home)):
            raise SystemExit("nobody moans of that: give the words exactly as they are listed")
        KIT.mkdir(parents=True, exist_ok=True)
        path = KIT / "mended.json"
        path.write_text(json.dumps({**(json.loads(path.read_text()) if path.exists() else {}), o.mended: round(time.time())}))
        return
    rows = gather(o.home)
    lines = [f"- {times} x {about}, {kind}: {words}" for times, _, kind, about, words in rows]
    print("\n".join(lines) or "nobody moans")
    if o.md:
        pathlib.Path(o.md).write_text("# What got in the way\n\n" + "\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
