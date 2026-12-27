#!/usr/bin/env python3
"""What got in people's way on this machine, the most frequent first (docs/moans.md).

  python3 tools/moans.py [--md FILE] [--home DIR ...]   every desk's MOANS, the screens kit and tools/land.py
  python3 tools/moans.py --say "WORDS" [--about COMMAND]   one more, from somebody who is making something
      [--send private|public]                           and tell the makers too (docs/moan-box.md)
  python3 tools/moans.py --mended "WORDS" [--how "..."]  this one is mended: hidden until it happens again
  python3 tools/moans.py --news                         what was mended and how, the latest first: try your line again

DIR is a desk's WWDOS_HOME; ~/.wwdos and $WWDOS_HOME are always read.
"""
import argparse
import json
import os
import pathlib
import signal
import time
import urllib.error
import urllib.request

KIT = pathlib.Path(os.environ.get("WWDOS_KIT_HOME") or pathlib.Path.home() / ".wwdos-kit")


def say(words, about):
    """One more, from a tool that has no desk."""
    KIT.mkdir(parents=True, exist_ok=True)
    with open(KIT / "moans.jsonl", "a") as f:
        f.write(json.dumps({"t": round(time.time()), "words": words[:2000], "name": about}) + "\n")


def send(words, about, public):
    """The same words to the makers' box; answers with a number and a key to follow it by."""
    box = os.environ.get("MOAN_BOX", "https://moans.wibandwob.com")
    body = {"kind": "broken" if about != "-" else "moan", "words": words, "about": "" if about == "-" else about, "public": public}
    ask = urllib.request.Request(box + "/api/moans", json.dumps(body).encode(),
                                 {"content-type": "application/json", "user-agent": "wibwob-dos-moans"})
    try:
        with urllib.request.urlopen(ask, timeout=20) as r:
            said = json.load(r)
    except urllib.error.HTTPError as e:
        raise SystemExit(f"kept here, but the box said no: {e.read(300).decode(errors='replace')}")
    except OSError as e:
        raise SystemExit(f"kept here, but the box could not be reached: {e}")
    print(f"{said['ref']} is in the box. Its key is {said['key']}. See {box}/#{said['ref']}.{said['key']}")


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
    done = mended()
    rows = [(times, last, *key) for key, (times, last) in all_.items() if last > done.get(key[2], (0,))[0]]
    return sorted(rows, key=lambda r: (-r[0], -r[1]))


def mended():
    """{words: (when, how)}"""
    path = KIT / "mended.json"
    kept = json.loads(path.read_text()) if path.exists() else {}
    return {words: tuple(v) if isinstance(v, list) else (v, "") for words, v in kept.items()}


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--md")
    a.add_argument("--home", nargs="*", default=[])
    a.add_argument("--say")
    a.add_argument("--about", default="-")
    a.add_argument("--send", choices=("private", "public"), help="with --say: private, only the makers read it; public, everybody does")
    a.add_argument("--mended")
    a.add_argument("--how", default="")
    a.add_argument("--news", action="store_true")
    o = a.parse_args()
    if hasattr(signal, "SIGPIPE"):
        signal.signal(signal.SIGPIPE, signal.SIG_DFL)      # | head
    if o.say:
        say(o.say, o.about)
        return send(o.say, o.about, o.send == "public") if o.send else None
    if o.news:
        for words, (when, how) in sorted(mended().items(), key=lambda m: -m[1][0]):
            print(f"- {time.strftime('%H:%M', time.localtime(when))} {words}\n  mended: {how or 'no word on how'}")
        return
    if o.mended:
        if not any(r[4] == o.mended for r in gather(o.home)):
            raise SystemExit("nobody moans of that: give the words exactly as they are listed")
        KIT.mkdir(parents=True, exist_ok=True)
        (KIT / "mended.json").write_text(json.dumps({**mended(), o.mended: (round(time.time()), o.how)}))
        return
    rows = gather(o.home)
    lines = [f"- {times} x {about}, {kind}: {words}" for times, _, kind, about, words in rows]
    print("\n".join(lines) or "nobody moans")
    if o.md:
        pathlib.Path(o.md).write_text("# What got in the way\n\n" + "\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
