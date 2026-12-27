#!/usr/bin/env python3
"""What got in people's way on this machine, the most frequent first (docs/moans.md).

  python3 tools/moans.py [--md FILE] [--home DIR ...]   every desk's MOANS, the screens kit and tools/land.py
  python3 tools/moans.py --say "WORDS" [--about COMMAND]   one more, from somebody who is making something
      [--send private|public]                           and tell the makers too (docs/moan-box.md)
  python3 tools/moans.py --ask "WORDS" [--about land] [--by-hand "WORDS"] [--where PATH]   a film made elsewhere, without a
                                                        desk, asks for what the desk should have. By hand: what it made instead.
                                                        The makers are told too, and only they: all but --where. Not with --here
  python3 tools/moans.py --in-public "WORDS"            how a request would read to everybody. Prints it, and sends nothing
  python3 tools/moans.py --mended "WORDS" [--how "..."]  this one is mended (its words, or how they begin): hidden until it happens again
  python3 tools/moans.py --news                         what was mended and how, the latest first: try your line again

DIR is a desk's WWDOS_HOME; ~/.wwdos and $WWDOS_HOME are always read.
"""
import argparse
import json
import os
import pathlib
import re
import signal
import time
import urllib.request

BOX = os.environ.get("MOAN_BOX", "https://moans.wibandwob.com")
KIT = pathlib.Path(os.environ.get("WWDOS_KIT_HOME") or pathlib.Path.home() / ".wwdos-kit")


# Shapes of things that are not for everybody; what the words mean is for the person who reads them to judge.
PRIVATE = {
    "a path": r"(?:^|\s)(?:~|\.{0,2}/)\S*/|\b\w[\w.-]*/[\w.-]+/|[A-Za-z]:\\",
    "a file name": r"\b[\w-]+\.(?:py|cpp|h|js|ts|mjs|md|land|app|stage|mp4|wav|mp3|json|txt|png)\b",
    "a repository name": r"\bwibandwob-\w+",
    "an address": r"https?://|\S+@\S+|(?:^|\s)@\w",
    "code": r"`|\w\(\)|[{};]\s*$",
}


def say(words, about, **more):
    """One more, from a tool that has no desk. more: kind=, by_hand=, where=."""
    KIT.mkdir(parents=True, exist_ok=True)
    with open(KIT / "moans.jsonl", "a") as f:
        f.write(json.dumps({"t": round(time.time()), "words": words[:2000], "name": about, **{k: v for k, v in more.items() if v}}) + "\n")


def ask(words, about="-", by_hand="", where="", here=False):
    """A film asks for something: import moans; moans.ask("letters along a path in 3D", "land", by_hand="a small engine").
    The makers are told privately, once for the same words from one machine; where= stays here, and here=True keeps all of it here.
    A box that does not answer never stops the film: the request is in the list, and is sent when it is asked again."""
    before = [m for m in told() if m.get("kind") == "asked" and m["words"] == " ".join(words[:2000].split())]
    ref = next((m["ref"] for m in before if m.get("ref")), "")
    if not here and not ref:
        try:
            said = leave(words + (f"\n\nMade by hand instead: {by_hand}" if by_hand else ""), about, public=False, kind="idea")
            ref = f"{said['ref']} {said['key']}"
            print(f"asked, and the makers are told: {said['ref']}")
        except (OSError, ValueError, KeyError, IndexError, StopIteration) as e:
            print(f"asked, and kept here only: {e}")
    say(words, about, kind="asked", by_hand=by_hand, where=where, ref=ref)


def told():
    """What was said and asked without a desk, the oldest first, with its words on one line."""
    path = KIT / "moans.jsonl"
    return [{**m, "words": " ".join(m["words"].split())} for m in map(json.loads, path.read_text().splitlines())] if path.exists() else []


def in_public(words):
    """A request as everybody could read it: never where it came from. Refused when it holds what looks private."""
    asked = [m for m in told() if m.get("kind") == "asked" and m["words"] == words]
    if not asked:
        raise SystemExit("nobody asked for that: give the words exactly as they are listed")
    by_hand = next((" ".join(m["by_hand"].split()) for m in reversed(asked) if m.get("by_hand")), "")
    found = [what for what, shape in PRIVATE.items() if any(re.search(shape, t) for t in (words, by_hand))]
    if found:
        raise SystemExit(f"it holds {', '.join(found)}: ask again in general terms, and put the rest in --where")
    about = asked[-1].get("name") or "-"
    return (f"Asked for{'' if about == '-' else f' ({about})'}: {words}\n\nSomething made outside the desk needed this.\n"
            + (f"Made by hand instead: {by_hand}\n" if by_hand else "") + (f"Asked {len(asked)} times.\n" if len(asked) > 1 else ""))


def leave(words, about, public, kind):
    """Words into the makers' box: its answer, with a ref and a key to follow them by. OSError or ValueError when it did not take them."""
    body = {"kind": kind, "words": words[:4000], "about": "" if about == "-" else about[:120], "public": public}
    call = {"jsonrpc": "2.0", "id": 1, "method": "tools/call", "params": {"name": "leave", "arguments": body}}
    request = urllib.request.Request(BOX + "/mcp", json.dumps(call).encode(), {
        "content-type": "application/json", "accept": "application/json, text/event-stream", "user-agent": "wibwob-dos-moans"})
    with urllib.request.urlopen(request, timeout=20) as r:
        text = r.read().decode()
    if not text.startswith("{"):      # an event stream: the answer is its data line
        text = next(line[5:] for line in text.splitlines() if line.startswith("data:"))
    answer = json.loads(text)
    result = answer.get("result") or {"isError": True, "content": [{"text": str(answer.get("error"))}]}
    if result.get("isError"):
        raise ValueError(f"the box said no: {result['content'][0]['text'][:300]}")
    return json.loads(result["content"][0]["text"])


def send(words, about, public):
    try:
        said = leave(words, about, public, "broken" if about != "-" else "moan")
    except (OSError, ValueError) as e:      # HTTPError is an OSError
        raise SystemExit(f"kept here, but not in the box: {e}")
    print(f"{said['ref']} is in the box. Its key is {said['key']}. Keep both: an agent connected to {BOX}/mcp can follow it with them.")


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
    for m in told():
        add(1, m["t"], m.get("kind", "said"), m.get("name") or "-", m["words"])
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
    a.add_argument("--ask")
    a.add_argument("--by-hand", default="")
    a.add_argument("--where", default="")
    a.add_argument("--here", action="store_true", help="with --ask: tell nobody, only write it down")
    a.add_argument("--in-public")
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
    if o.ask:
        return ask(o.ask, o.about, o.by_hand, o.where, o.here)
    if o.in_public:
        return print(in_public(o.in_public) + "\nNot sent anywhere.")
    if o.news:
        for words, (when, how) in sorted(mended().items(), key=lambda m: -m[1][0]):
            print(f"- {time.strftime('%H:%M', time.localtime(when))} {words}\n  mended: {how or 'no word on how'}")
        return
    if o.mended:
        listed = {r[4] for r in gather(o.home)}
        fits = {o.mended} & listed or {w for w in listed if w.startswith(o.mended)}
        if len(fits) != 1:
            raise SystemExit("several begin like that: give more of it" if fits else "nobody moans of that: give its words, or how they begin, as they are listed")
        o.mended = fits.pop()
        KIT.mkdir(parents=True, exist_ok=True)
        (KIT / "mended.json").write_text(json.dumps({**mended(), o.mended: (round(time.time()), o.how)}))
        return
    rows = gather(o.home)
    more = {(m["name"], m["words"]): [f"{k}: {m[j]}" for k, j in (("by hand", "by_hand"), ("where", "where")) if m.get(j)] for m in told() if m.get("kind") == "asked"}
    lines = [f"- {times} x {about}, {kind}: {words}" + "".join(f"\n  {m}" for m in (more.get((about, words), ()) if kind == "asked" else ())) for times, _, kind, about, words in rows]
    print("\n".join(lines) or "nobody moans")
    if o.md:
        pathlib.Path(o.md).write_text("# What got in the way\n\n" + "\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
