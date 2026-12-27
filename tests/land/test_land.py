#!/usr/bin/env python3
"""The 3D parts without a desk: python3 tests/land/test_land.py (a few seconds)."""
import pathlib, sys

import numpy as np

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools"))
import land

EGA = {0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
       0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF}
FLAT = "grow flat 0 0 40 40 y=10 rough=0\ncamera 0 20 -25 look=0,12,0\n"
bad = []


def ok(what, true, more=""):
    print(("ok    " if true else "FAULT ") + what + (f"  {more}" if not true else ""))
    if not true:
        bad.append(what)


def same(a, b):
    return all(np.array_equal(getattr(a, k), getattr(b, k)) for k in ("ch", "ink", "paper"))


for path in sorted((REPO / "app/land/worlds").glob("*.land")):
    text = path.read_text()
    w = land.World(text)
    ok(f"{path.name}: nothing to moan about", not w.check(), w.check())
    late = w.frame(w.length * .8)
    ok(f"{path.name}: a picture depends only on its time", same(late, land.World(text).frame(w.length * .8)))
    plain = "\n".join(l for l in text.splitlines() if not l.startswith("mode "))
    for mode, most in (("ega", 16), ("ega64", 16), ("vga", 256), ("cga", 4), ("green", 4), ("amber", 4)):
        m, used, widest = land.World(plain + "\nmode " + mode), set(), 0
        for t in np.linspace(0, m.length, 5):
            f = m.frame(t)
            now = set(np.unique(f.ink)) | set(np.unique(f.paper))
            used |= now
            widest = max(widest, len(now))
        ok(f"{path.name}: no more colours than {mode} had", (widest if mode == "vga" else len(used)) <= most, (widest, len(used)))
        if mode == "ega":
            ok(f"{path.name}: only the 16 colours of ega", used <= EGA, [hex(c) for c in used - EGA])

# every word does something to the picture, or is about time or words
tries = {
    "hour": ("hour 22", 0), "sky": ("sky tint=#FF8080", 0), "sea": ("sea 14", 0), "fog": ("fog 20", 0), "plain": ("plain 9 stuff=sand", 0), "weather": ("weather snow", 5), "arrive": ("arrive 0 0 at=2", 1),
    "grow island": ("grow island 0 0 8 y=16", 0), "grow hill": ("grow hill 0 0 9 high=6", 0), "grow flat": ("grow flat 0 0 9 9 y=15", 0), "grow path": ("grow path -9 0 9 0", 0),
    "grow steps": ("grow hill 0 0 9 high=6\ngrow steps -9 0 0 0 stuff=pink", 0), "grow bridge": ("grow bridge -9 14 0 9 14 0", 0), "grow wood": ("grow wood 0 0 12", 0), "grow edge": ("grow edge -5 5", 0),
    "put": ("put house 0 0 at=1 fall=9", 1.3), "block": ("block pink 0 10 0", 0), "fill": ("fill brick 0 10 0 3 3 3", 0), "take": ("take 0 0 6 at=1", 2), "write": ('write "HI" 0 0', 0), "road": ('road "we said so" -9 0 9 0 at=1', 2), "sign": ('sign "hi" 0 -8', 0),
    "raft": ("raft r boat 0 14 0", 0), "move": ("raft r boat 0 14 0\nmove r 9 14 0 at=1 over=1", 3), "lamp": ("hour 23\nlamp 0 12 0", 0), "birds": ("birds 0 14 0", 0), "eyes": ("eyes 0 10 -12", 0),
    "being": ("being wib 0 0", 0), "walk": ("being wib 0 0\nwalk wib 9 0", 3), "stand": ("being wib 0 0\nstand wib 9 0 at=1", 3), "sit": ("being wib 0 -9\nsit wib", 1), "look": ("being wib 0 -9\nlook wib 0,10,40", 1), "rainbow": ("hour 18\nsky west=159\nrainbow over=.1", 1),
    "ride": ("being wib 0 0\nraft r boat 9 14 0\nride wib r at=1", 2), "leave": ("being wib 0 0\nleave wib at=1", 2), "say": ('being wib 0 0\nsay wib "hello"', .9), "sing": ('being wib 0 0\nsing wib "hello"', .5),
    "shy": None, "meet": None, "note": None, "tune": None, "answer": None, "spot": None, "captions": ('being wib 0 0\nsay wib "hello"\ncaptions top', .5), "camera": ("camera 9 30 -9 cut=1", 0), "stuff": ("stuff grass g #FF00FF #FF00FF _ _\ngrow flat 0 0 9 9 y=15", 0),
    "drawn": ("drawn lines", 0), "thread": ("thread \"hello\" -9 11 0 0 14 0 9 11 0 over=1", 2),
    "mode": ("mode vga at=1", 2), "cycle": ("sea 12\ncycle #0000AA #5555FF #00AAAA speed=4", .3), "voice": ("voice echo colour=#AAAAAA\nsay echo \"far?\"", .5), "unseen": None, "seed": ("seed 5\ngrow island 0 0 9 y=16 high=3", 0), "size": None, "length": None,
}
verbs = [l.split(" ")[:2] for l in land.lib().land_language().decode().split("\n\n")[1:3] for l in l.splitlines() if l and l[0] != " " and not l.split(" ")[0].endswith(":")]
words = {" ".join(v) if v[0] == "grow" else v[0] for v in verbs}
ok("every word in the language is tried here", words == set(tries), words ^ set(tries))
for word, given in tries.items():
    if not given:
        continue
    text, t = given
    base = "\n".join(l for l in text.splitlines()[:-1]) if word in ("move", "walk", "stand", "sit", "look", "rainbow", "ride", "leave", "say", "sing", "captions", "grow steps", "lamp", "cycle", "voice") else ""
    a, b = land.World(FLAT + text), land.World(FLAT + base)
    if word == "seed":
        b = land.World(FLAT + "seed 6\ngrow island 0 0 9 y=16 high=3")
    ok(f"{word}: changes the picture", not a.moans and not same(a.frame(t), b.frame(t)), a.moans)

# what is wrong is said, with the word that was meant
for text, says in (("grwo hill 0 0 4", "did you mean"), ("put hose 0 0", "did you mean house"), ("being wib 0 0 att=3", "did you mean at"), ("walk wib 3 3", "nobody called wib"),
                   ("block grss 0 0 0", "did you mean grass"), ("camera 0 1", "needs"), ("mode egg", "did you mean ega"), ("hour noon", "should be a number")):
    m = land.World(FLAT + text).moans
    ok(f'"{text}" is answered', len(m) == 1 and says in m[0][1] and m[0][0] == 3, m)

# faults a viewer would see
seen = "being wib 0 0\n" + "camera follow=wib away=12 up=3 cut=1\n"
for name, text, says in (("a face behind a wall", seen + 'fill brick 0 10 -4 9 9 1\nsay wib "hello there"', "in front of the face"),
                         ("a face out of the picture", 'being wib 0 0\ncamera 0 12 -12 look=0,12,-40\nsay wib "hello there"', "not in the picture"),
                         ("somebody who should be out of sight", seen + "unseen wib at=2 over=2", "wib is in view from 2."), ("somebody over a hole", seen + "take 0 0 5 at=1", "stands on nothing"), ("a piece nobody sees", seen + "put house 0 -18", "never seen"),
                         ("too many words", seen + 'say wib "a very long line that nobody could read" over=1', "too fast")):
    m = land.World(FLAT.splitlines()[0] + "\n" + text).check()
    ok(f"check finds {name}", any(says in x[1] for x in m), m)
ok("somebody who is out of sight is not told of", not any("in view" in x[1] for x in land.World(FLAT.splitlines()[0] + "\n" + seen + "fill brick 0 10 -4 9 9 1\nunseen wib at=2 over=2").check()))
f = land.World(FLAT + "being wib 0 0\ncamera 0 60 -120 look=0,10,0 cut=1\nsay wib \"can you read this\" at=1 over=2").frame(2)
ok("whoever speaks far off is drawn big enough to read", f.seen[0]["face"] >= 7, f.seen)
print(f"\n{len(bad)} faults")
sys.exit(bool(bad))
