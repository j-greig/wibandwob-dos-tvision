#!/usr/bin/env python3
"""The 3D parts without a desk: python3 tests/land/test_land.py (a few seconds)."""
import pathlib, subprocess, sys, tempfile

import numpy as np

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools"))
import film_check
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
    "card": ('card cup #D8A860 3 " __ " "(~@)" "|__|"\nput cup 0 0', 0),
    "put": ("put house 0 0 at=1 fall=9", 1.3), "block": ("block pink 0 10 0", 0), "fill": ("fill brick 0 10 0 3 3 3", 0), "take": ("take 0 0 6 at=1", 2), "write": ('write "HI" 0 0', 0), "road": ('road "we said so" -9 0 9 0 at=1', 2), "sign": ('sign "hi" 0 -8', 0),
    "raft": ("raft r boat 0 14 0", 0), "move": ("raft r boat 0 14 0\nmove r 9 14 0 at=1 over=1", 3), "lamp": ("hour 23\nlamp 0 12 0", 0), "birds": ("birds 0 14 0", 0), "eyes": ("eyes 0 10 -12", 0),
    "being": ("being wib 0 0", 0), "walk": ("being wib 0 0\nwalk wib 9 0", 3), "stand": ("being wib 0 0\nstand wib 9 0 at=1", 3), "sit": ("being wib 0 -9\nsit wib", 1), "look": ("being wib 0 -9\nlook wib 0,10,40", 1), "rainbow": ("hour 18\nsky west=159\nrainbow over=.1", 1),
    "ride": ("being wib 0 0\nraft r boat 9 14 0\nride wib r at=1", 2), "leave": ("being wib 0 0\nleave wib at=1", 2), "say": ('being wib 0 0\nsay wib "hello"', .9), "sing": ('being wib 0 0\nsing wib "hello"', .5),
    "shy": None, "meet": None, "note": None, "tune": None, "answer": None, "spot": None, "view": None, "captions": ('being wib 0 0\nsay wib "hello"\ncaptions top', .5), "camera": ("camera 9 30 -9 cut=1", 0), "stuff": ("stuff grass g #FF00FF #FF00FF _ _\ngrow flat 0 0 9 9 y=15", 0),
    "span": ('span "hold" -9 0 9 0 y=14 at=1', 2),
    "planet": ("planet 12", 0), "fold": ("fold east 4 60 at=1 over=1", 3),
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

# what a word can be given besides
for name, text, base, t in (("big letters that fly", 'thread "hello" 9 14 0 -9 14 0 over=4 fly=1 tall=3', 'thread "hello" 9 14 0 -9 14 0 over=4 fly=1', 2), ("a hole", "fill brick 0 10 0 5 5 5\nfill air 0 10 0 3 9 9", "fill brick 0 10 0 5 5 5", 0),
                            ("a flat material", "stuff brick b #AA0000 #AA0000 _ _ flat grain=0\nfill brick 0 10 0 5 5 5\nhour 22", "stuff brick b #AA0000 #AA0000 _ _ grain=0\nfill brick 0 10 0 5 5 5\nhour 22", 0),
                            ("sides of another colour", "stuff brick b #AA0000 #AA0000 _ _ east=#FFFF55\nfill brick 0 10 0 5 5 5\ncamera 20 14 -20 cut=1", "stuff brick b #AA0000 #AA0000 _ _\nfill brick 0 10 0 5 5 5\ncamera 20 14 -20 cut=1", 0)):
    a, b = land.World(FLAT + text), land.World(FLAT + base)
    ok(f"{name}: changes the picture", not a.moans and not b.moans and not same(a.frame(t), b.frame(t)), a.moans + b.moans)
def told_apart(world, t=2):
    f = land.World("hour 12\ncamera 0 20 -25 look=0,24,0 cut=1\n" + world).frame(t)
    lum = lambda c: sum(((c >> k & 255) / 255) * p for k, p in ((16, .30), (8, .59), (0, .11)))
    return [abs(lum(int(f.ink[y, x])) - lum(int(f.paper[y, x]))) for y, x in np.argwhere(f.ch == ord("m"))]


for colour in ("#FFFFFF", "#CCE6FF", "#000000"):
    seen = told_apart(f'thread "mmmmmm" -9 26 0 9 26 0 over=1 colour={colour}')
    ok(f"small letters of a thread in {colour} can be read on the sky", len(seen) > 3 and min(seen) > .3, seen)
w = land.World(FLAT + 'thread "hi" 9 14 0 -9 14 0 over=2 fly=1 tall=3')
ok("words that have flown are gone", same(w.frame(3), land.World(FLAT).frame(3)))
far = "fill brick 0 10 0 30 30 5\ncamera 0 20 -500 look=0,20,0 lens=5 cut=1\n"
ok("with fog beyond it, a far wall is seen", not same(land.World(FLAT + far + "fog 4000").frame(0), land.World(FLAT + far.split("\n", 1)[1] + "fog 4000").frame(0)))

behind = FLAT + 'being wib 0 20\nfill brick 0 10 10 30 12 2\nsay wib "in here" at=1 over=2'
for more, told in (("", True), (" unseen=1", False)):
    m = land.World(behind + more).check()
    ok(f"a face behind a wall is {'told' if told else 'left alone when it is meant'}", any("front of the face" in x[1] or "not in the picture" in x[1] for x in m) == told, m)
for text, told in (("fill brick 0 10 0 3 3 3\nfill stone 0 10 0 9 9 9", True), ("fill stone 0 10 0 9 9 9\nfill brick 0 10 0 3 3 3", False), ("fill brick 0 10 0 3 3 3\nfill air 0 10 0 9 9 9", True),
                   ("fill brick 0 10 0 3 3 3\nfill air 0 10 0 9 9 9 at=2", False), ("fill brick 0 10 0 3 3 3\nfill stone 2 10 0 3 3 3", False)):
    m = [x for x in land.World(FLAT + text).check() if "nothing is left" in x[1]]
    ok(f"a box laid over another: {text!r}", bool(m) == told and (not told or m[0][0] == 3), m)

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
# words that keep off a face, and signs that are only signs
low = FLAT + "\nbeing wib 0 0\ncamera 0 19 -12 look=0,19,0 cut=1\nsay wib \"are they on my face or under it\" at=1 over=4\n"
at = {how: [r for r in range(50) if "are they" in "".join(map(chr, land.World(low + f"captions {how}").frame(4.8).ch[r]))] for how in ("bottom", "clear")}
ok("captions clear leaves the foot when a face is there", at["bottom"] and at["bottom"][0] > 40 and at["clear"] == [2], at)
ok("the check says whose face the words are on", any("wib's face" in x[1] for x in land.World(low).check()) and not any("'s face" in x[1] for x in land.World(low + "captions clear").check()))
# every character in one cell of the one grid
# somebody who comes from far off grows all the way, and whoever rides them stays with them
def feet(world, t):
    f = land.World("grow flat 0 0 40 40 y=10 rough=0\ncamera 0 13 -30 look=0,13,0\n" + world).frame(t)
    return int(np.nonzero((f.ch == ord("┬")).any(1) | (f.ch == ord("┴")).any(1))[0].max(initial=-1))


def blue(world):
    f = land.World(world + "\nmode ega\ncamera 0 20 -25 look=0,12,0\n").frame(1)
    return np.mean(np.isin(f.paper, (0x0000AA, 0x5555FF, 0x00AAAA, 0x55FFFF))[35:])


ok("the sea lies over ground without an end", blue("plain 3 stuff=sand\nsea 6") > .5 > blue("plain 7 stuff=sand\nsea 6"), (blue("plain 3 stuff=sand\nsea 6"), blue("plain 7 stuff=sand\nsea 6")))
f = land.World(FLAT + "fill brick 0 10 0 3 3 3\nfill air 0 10 0 3 3 3 at=1")
ok("fill air takes away a box", same(f.frame(2), land.World(FLAT).frame(2)) and not same(f.frame(.5), land.World(FLAT).frame(.5)))


def moan(world):
    try:
        return land.World(FLAT + world).check()
    except (ValueError, SystemExit) as e:
        return e


far = "plain 10\nbeing wib 0 600\nwalk wib 0 -20 at=0 over=10"
ok("near= : half way there they can be seen, and without it they are still a dot", feet(far + " near=0,10,-30", 7) > 0 > feet(far, 7), (feet(far + " near=0,10,-30", 7), feet(far, 7)))
two = "being wob 0 0\nwalk wob 9 0 at=0 over=2\nbeing wib 5 5\nride wib wob 3 0"
alone = "being wob 0 0\nwalk wob 9 0 at=0 over=2\nbeing wib 5 5\nstand wib 12 0 at=2"
ok("whoever rides somebody goes along with them", same(land.World(FLAT + two).frame(3), land.World(FLAT + alone).frame(3)) or np.mean(land.World(FLAT + two).frame(3).ch != land.World(FLAT + alone).frame(3).ch) < .005)
ok("nobody rides somebody who rides them", "rides them" in str(moan("being wib 0 0\nbeing wob 3 0\nride wib wob\nride wob wib")), moan("being wib 0 0\nbeing wob 3 0\nride wib wob\nride wob wib"))

own = land.World(FLAT + "mode vga\nbeing wib 0 -9\ndrawn lines own=1").frame(1)
ok("drawn lines own=1: they keep their colours", len(set(own.ink[own.ch == ord("┬")].tolist()) - {0xFFFFFF}) > 0 and same(own, land.World(FLAT + "mode vga\nbeing wib 0 -9\ndrawn lines").frame(1)) is False)

# a drawing of the world's own, and somebody who carries it
cup = 'card cup #D8A860 1.4 " ___ " "(~@~)"\nbeing wib 0 0\n'
over = land.World(FLAT + cup + "being c 0 0 as=cup\nride c wib y=3.4\nwalk wib 6 0 at=1 over=2\ncamera 0 14 -14 look=0,12,0 cut=1")


def middle(t, c):
    y, x = np.nonzero(over.frame(t).ch == ord(c))
    return (float(y.mean()), float(x.mean())) if len(y) else (-1, -99)


a, b, head, later = middle(.5, "@"), middle(4, "@"), middle(.5, "┬"), middle(4, "┬")
ok("a world brings its own drawing, and somebody carries it over their head", 0 < a[0] < head[0] and 0 < b[0] < later[0] and abs(a[1] - head[1]) < 2 and abs(b[1] - later[1]) < 2 and abs(a[1] - b[1]) > 5, (a, b, head, later))
ok("a drawing cannot take a name there is", "already" in str(moan('card tree #FFFFFF 2 "x"')), moan('card tree #FFFFFF 2 "x"'))
ok("a drawing needs rows", "rows" in str(moan("card cup #FFFFFF 2")), moan("card cup #FFFFFF 2"))


def refuses(what, do):
    try:
        do()
    except (ValueError, SystemExit):
        return ok(what, True)
    ok(what, False)


def clip(name, pictures, crf=16):
    out = f"{tmp}/{name}.mp4"
    h, w = pictures[0].shape[:2]
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{w}x{h}", "-r", "4", "-i", "-", "-crf", str(crf), "-pix_fmt", "yuv420p", out], input=b"".join(p.tobytes() for p in pictures), check=True)
    return out


with tempfile.TemporaryDirectory() as tmp:
    text = (REPO / "app/land/worlds/said.land").read_text()
    w = land.World(text)
    refuses("a picture of 40 columns is refused", lambda: land.picture(w.frame(1, 40, 25)))
    f = w.frame(12)
    refuses("a letter between two cells is refused", lambda: land.put(f, 3.5, 2, "no"))
    land.put(f, 4, 2, "in the grid", 0xFFFFFF, 0)
    land.put_big(f, 4, 5, "and large", 0xFFFFFF, 0)
    good = land.picture(f)
    ok("words in the grid pass the check", film_check.off_grid(clip("good", [good] * 4)) == [], film_check.off_grid(f"{tmp}/good.mp4"))
    words = good[2 * 32:3 * 32, 4 * 16:15 * 16].copy()
    for name, laid, y, x in (("between the cells", words, 1000, 205), ("of another size", words.repeat(2, 0).repeat(2, 1)[:, :352], 1008, 200)):
        over = good.copy()
        over[y:y + laid.shape[0], x:x + laid.shape[1]] = laid
        ok(f"letters {name} are found in a finished film", film_check.off_grid(clip("bad", [over] * 4)) != [])
    walk = land.World("grow hill 0 0 90 90 y=10 rough=2\nbeing wib 0 0\ncamera follow=wib away=14 up=4\ncamera follow=wib away=20 up=9 around=70 at=5\n")
    grass = [land.picture(walk.frame(t)) for t in np.arange(0, 1, 1 / 12)]
    ok("grass under a camera that moves, pressed small, is on the grid", film_check.off_grid(clip("grass", grass, 34), every=.01) == [])
    faint = [(p.astype(int) * 2 // 5 + 60).astype(np.uint8) for p in [np.roll(good, 9, 0)]]
    ok("faint letters between the cells are found all the same", film_check.off_grid(clip("faint", faint * 4, 18)) != [])
    # the film tool keeps its name from a film that fails
    true = land.picture
    land.picture = lambda f, cell=16: np.roll(true(f, cell), 5, 1)
    refuses("a film off the grid is not made", lambda: land.film(text, f"{tmp}/f.mp4", fps=4, end=1.))
    land.picture = true
    ok("it is kept as refused", not pathlib.Path(tmp, "f.mp4").exists() and pathlib.Path(tmp, "f.refused.mp4").exists())
    land.film([(.5, text), (9, FLAT)], f"{tmp}/g.mp4", fps=4, end=1., draw=lambda f, t: land.put_big(f, 2, 2, "hello", 0xFFFFFF, 0))
    ok("a film of two worlds with words of its own is made", pathlib.Path(tmp, "g.mp4").exists())
dusk = "mode cga\nhour {}\nsky west=0\ngrow island 0 0 20 y=10 high=1\nbeing wib -2 0\nbeing wob 3 0\ncamera 0 11 -14 look=0,15,0 cut=1\nlength 10"
face = {h: [int(f.paper[int(s["y"]) + 1, int(s["x"]) + 1]) for s in f.seen] for h in (12, 19.9) for f in [land.World(dusk.format(h)).frame(1)]}
ok("on a sky of their own colour somebody is drawn on the dark", face[12][0] == 0xFF55FF and face[19.9][0] == 0, face)

# another colour on the faces that look east and west
heap = "stuff ink K #FFFFFF #FF0000 _ _ grain=0{}\nfill ink -3 12 -3 6 6 6\ncamera {} 15 {} look=0,15,0 cut=1"
front = [same(land.World(FLAT + heap.format("", x, z)).frame(0), land.World(FLAT + heap.format(" east=#00FF00", x, z)).frame(0)) for x, z in ((0, -30), (30, 0))]
typed = land.World(FLAT + "drawn lines\n" + heap.format(" flat east=#00FF00 eastmarks=ab", 30, 0).replace("_ _", "u wib")).frame(0)
row = "".join(map(chr, typed.ch[25]))
ok("in lines a flat block is typed with its own words", "abab" in row and "wib" not in row, row)
ok("east= changes a block from the side and not from the front", front == [True, False], front)
for text, says in (("stuff ink K #FFFFFF #FF0000 _ _ east=green", "#RRGGBB"), ('view wib "me" within=0', "1 to 90"), ("view wib", "needs the words")):
    m = land.World("being wib 0 0\n" + text).moans
    ok(f'"{text}" is answered', len(m) == 1 and says in m[0][1], m)

ok("fill from=corner is laid from its lowest corner", all(same(land.World(FLAT + f"fill brick -3 10 2 {n} 3 {n} from=corner").frame(0), land.World(FLAT + f"fill brick {-3 + n // 2} 10 {2 + n // 2} {n} 3 {n}").frame(0)) for n in (4, 5)))
m = land.World("fill brick 0 10 0 3 3 3 from=side").moans
ok('"from=side" is answered', len(m) == 1 and "from=corner" in m[0][1], m)

# a light of your own
w = land.World("grow flat 0 0 80 80 y=10 rough=0\nstuff red r #FF0000 #FF0000 _ _ grain=0\nfill red 6 9 4 3 2 3\ncamera 0 30 -20 look=0,10,4 drift=0")
f, (at, ways) = w.frame(1), w.rays(1)
hit = at + ways * ((10 - at[1]) / ways[..., 1])[..., None]
found = [(np.hypot(hit[y, x, 0] - 6, hit[y, x, 2] - 4)) for y, x in zip(*np.where((f.paper >> 16 > 120) & (f.paper & 0xFFFF == 0)))]
ok("rays: a red patch in the ground is where its cells say it is", found and max(found) < 3.5, (len(found), max(found, default=None)))

# the tower: one size, with three Ws, near or far
for far in (30, 90):
    f = land.World(FLAT + f"put tower 0 0\nsky clouds=0\ncamera 0 20 {-far} look=0,14,0").frame(1)
    rows = ["".join(map(chr, r)) for r in f.ch]
    ok(f"the tower is whole from {far} blocks off", any("WWW" in r.upper() for r in rows) and any("|___|/" in r for r in rows) and any(";|_|;|_|;||" in r for r in rows), rows)
# the ground bent
half = 3.14159 * 12
near = "\nplanet 12\nbeing wib {} 0\ncamera follow=wib away=14 up=4 drift=0\n"
a, b = land.World(FLAT + near.format(half)).frame(0), land.World(FLAT + near.format(-half)).frame(0)
ok("the two edges of a planet's ground are one place", (a.ch != b.ch).mean() < .06, (a.ch != b.ch).mean())
ok("a fold that is not turned changes nothing", same(land.World(FLAT + "fold east 4 0").frame(0), land.World(FLAT).frame(0)))
shut = "put house 6 0\nfold east 0 {}\nbeing wib -4 0\ncamera 0 30 -30 look=0,10,0"
ok("a shut page hides who stands on it", [x["hidden"] for x in land.World(FLAT + shut.format(180)).frame(0).seen if x["name"] == "wib"] != [0.0] or not land.World(FLAT + shut.format(180)).frame(0).seen[0]["face"])
lies, up = (land.World(FLAT + "put house 0 0 at=1 pop=1").frame(t) for t in (1.05, 2.5))
ok("a drawing that pops lies flat first", not same(lies, up) and same(up, land.World(FLAT + "put house 0 0").frame(2.5)))
for text, says in (("planet 2", "4 to 1000"), ("fold up 0 90", "east, west"), ("planet 20\nfold east 0 90", "planet already"), ("plain 9\nplanet 20", "without an end"), ("fold east 0 90\nplain 9", "folded or a planet")):
    m = land.World(FLAT + text).moans
    ok(f'"{text.splitlines()[-1]}" is answered', len(m) == 1 and says in m[0][1], m)
print(f"\n{len(bad)} faults")
sys.exit(bool(bad))
