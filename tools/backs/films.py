#!/usr/bin/env python3
"""Three films of the back of the desk (docs/yarn.md), 80 x 50 cells, each to a kind of late eighties UK music.

    python3 tools/backs/films.py acid|bleep|chill OUT.mp4 [--sheet OUT.png]

The desk plays its own drum machine and trackers. A first run of the desk listens with `hear` and writes down every note, which
strings were in and how slack they were; sound.py plays that with richer voices, so what is heard is what is on the screen: a
machine is silent until a string is in it, and how tight the string is opens its filter. Needs numpy, numba, pillow, ffmpeg.
"""
import argparse
import json
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
import sound  # noqa: E402
from cells_paint import Painter  # noqa: E402
from deskstep import SteppedDesk, film  # noqa: E402
from PIL import Image  # noqa: E402

FPS = 25
SIZE = dict(cols=80, rows=50, seed=5)


def song(title, tempo, channels, order, *patterns):
    """patterns: one string a channel, cells apart by blanks: a note, with ' for an accent and _ for a slide into the next; - is a rest."""
    out = [f"title {title}", f"tempo {tempo}", "rpb 4", "channels " + " ".join(channels), "order " + " ".join(map(str, order))]
    for n, chans in enumerate(patterns):
        out.append(f"pattern {n}")
        grid = [c.split() for c in chans]
        for r in range(len(grid[0])):
            cells = []
            for g in grid:
                note = g[r]
                name = note.strip("'_=")
                gate = 0x1C if "_" in note else 0x60 * note.count("=") or 0x0A
                cells.append("--- .. ..." if name == "-" else f"{name if len(name) == 3 else name[0] + '-' + name[1]} .. " + ("V7F" if "'" in note else f"G{min(gate, 255):02X}"))
            out.append(f"{r:02d} " + " | ".join(cells))
    return "# wwdos tracker\n" + "\n".join(out) + "\n"


class Film:
    bpm, bars = 120, 16
    look = dict(ground=(8, 0), texture=" ")

    def __init__(self):
        self.id, self.y, self.todo = {}, {}, {}
        self.d = None
        self.plan()

    def at(self, bar, do, early=0):                       # early: frames before the bar
        self.todo.setdefault(max(0, round(bar * 240 / self.bpm * FPS) - early), []).append(do)

    def seconds(self):
        return self.bars * 240 / self.bpm

    def win(self, kind, title, x, y, w, h, colour=None, ink=None, **kv):
        i = self.d.do("open_" + kind, **kv)["id"]
        self.d.do("resize_window", id=i, width=w, height=h)
        self.d.do("move_window", id=i, x=x, y=y)
        if colour:
            self.d.do("window_colour", id=i, colour=colour, **({} if ink is None else {"ink": ink}))
        self.d.do("window_title", id=i, title=title)
        self.id[title] = i

    def tie(self, name, a, b, **kv):
        self.y[name] = self.d.do("yarn", **{"from": self.id[a], "to": self.id[b], **kv})["id"]

    def yarn(self, name, **kv):
        self.d.do("yarn", id=self.y[name], **kv)

    def cut(self, name):
        self.d.do("yarn_cut", id=self.y.pop(name))

    def drums(self, action, **kv):
        self.d.do("tr808", action=action, id=self.id["808"], **kv)

    def beat(self, **rows):                               # bd="x...x...": the whole pattern
        for name, steps in rows.items():
            for i, s in enumerate(steps):
                if s != ".":
                    self.drums("set_step", instrument=name, step=i, active=1)

    def mute(self, *names):                               # the other way round for those that are
        for n in names:
            self.drums("mute", instrument=n)

    def write(self, bar, title, line, speed=14):          # typed, with Enter at the end of it
        start = round(bar * 240 / self.bpm * FPS)
        for i, c in enumerate(line):
            self.todo.setdefault(start + round(i * FPS / speed), []).append(lambda c=c: self.d.do("send_text", id=self.id[title], content=self._enter(c), mode="append"))
        self.todo.setdefault(start + round(len(line) * FPS / speed), []).append(lambda: setattr(self, "enter", True))

    enter = False

    def _enter(self, c):                                  # the desk drops a newline that comes alone: it goes with the next letter
        nl, self.enter = "\n" if self.enter else "", False
        return nl + c

    def step(self, d, f):
        self.d = d
        for do in self.todo.get(f, []):
            do()
        self.each(f)

    def each(self, f):
        pass


class Acid(Film):
    """Manchester, 1988. One rack, a 303 and an 808. It is turned round when the drums are all in."""
    bpm, bars = 124, 20

    def plan(self):
        self.at(0, self.open)
        self.at(4, lambda: self.mute("bd"), 2)
        self.at(6, lambda: self.mute("ch", "oh"), 2)
        self.at(8, lambda: self.d.do("desk_back", on=1, walk="both"), 12)
        self.at(8, lambda: self.mute("cp", "sd"), 2)
        for bar, slack in ((2, 20), (4, 17), (6, 13), (8, 9), (9, 7), (10, 5), (11, 3), (12, 1), (13, 0), (14, 9), (14.5, 16), (15, 24)):
            self.at(bar, lambda s=slack: self.yarn("303", slack=s))
        self.at(14, lambda: self.mute("bd", "cp", "sd"), 2)
        self.at(14, lambda: self.yarn("big", slack=26))
        self.at(14, lambda: self.yarn("loud", slack=24))
        for i in range(9):                                # and tight again
            self.at(15.5 + i / 18, lambda i=i: (self.yarn("303", slack=22 - i * 22 // 8), self.yarn("big", slack=26 - i * 3), self.yarn("loud", slack=24 - i * 21 // 8)))
        self.at(16, lambda: self.mute("bd", "cp", "sd", "cb"), 2)
        self.at(18, lambda: self.d.do("desk_back", on=0), 12)
        for bar, line in ((1, "plug it in"), (2.4, "hums"), (4, "louder"), (5.6, "wait"), (7.5, "turn it"), (9, "so many"), (10.4, "strings"), (12, "tighter"),
                          (14, "hold it"), (15, "hold it"), (16, "NOW"), (17.2, "again"), (18.4, "and again")):
            self.write(bar, "Notes", line)

    def open(self):
        a = "A1' - A1 A2_ G2 - A1 C2_ A1' - A1 E2_ D#2_ D2 A1 G1"
        b = "A1' A2 - A1 C2_ A1 G2' - A1 A1 E2_ G2_ A2' - D#2_ E2"
        c = "A2' - A1 A2_ C3 - A1 G2_ A2' E2 - A1_ C3' A2_ G2 E2"
        self.win("tracker", "303", 2, 1, 35, 14, "grey", text=song("303", 124, ["fm:lead"], [0, 0, 0, 1, 0, 1, 0, 1, 0, 1, 2, 1, 2, 2, 0, 0, 2, 1, 2, 2], [a], [b], [c]), play=1)
        self.win("tr808", "808", 42, 1, 36, 15, "grey", tempo=124)
        self.drums("clear", all=1)
        self.beat(bd="x...x...x...x...", cp="....x.......x...", ch="x.xxx.xxx.xxx.xx", oh="..x...x...x...x.", sd=".......x.......x", cb="...x..x....x..x.")
        self.mute("bd", "cp", "ch", "oh", "sd", "cb")
        self.drums("play")
        self.win("synth", "keys", 3, 19, 40, 12, "blue")
        self.win("text_editor", "Notes", 48, 20, 30, 10, "black", 14)
        self.win("figlet_text", "Out loud", 7, 36, 66, 10, "black", 14, text="acid")
        self.tie("303", "303", "keys", slack=24, colour=14)
        self.tie("drums", "808", "keys", slack=3, colour=10)
        self.tie("big", "808", "Out loud", slack=3, knots="shout,only:cp", colour=12)
        self.tie("loud", "Notes", "Out loud", slack=3, colour=14, knots="shout")


class Bleep(Film):
    """Sheffield, 1989. Only the backs: three machines that already run, and nothing is heard until a string is in."""
    bpm, bars = 119, 20

    def plan(self):
        self.at(0, self.open)
        self.at(1, lambda: self.tie("bleep", "bleep", "cube", slack=1, colour=11), 3)
        self.at(4, lambda: self.tie("sub", "sub", "cube", slack=3, colour=9), 3)
        self.at(6, lambda: self.tie("bleep2", "bleep", "scope", slack=6, colour=3), 3)
        self.at(8, lambda: self.tie("808", "808", "cube", slack=1, colour=15), 3)
        self.at(8, lambda: self.tie("8082", "808", "scope", slack=2, colour=7), 3)
        self.at(12, lambda: self.d.do("glide", id=self.id["cube"], x=30, y=19, ms=3800, ease="both"))
        self.at(14, lambda: self.cut("808"), 2)
        self.at(14, lambda: self.cut("8082"), 2)
        self.at(16, lambda: self.tie("808", "808", "cube", slack=1, colour=15), 3)
        self.at(16, lambda: self.tie("8082", "808", "sub", slack=2, colour=7), 3)
        self.at(16, lambda: self.d.do("glide", id=self.id["cube"], x=48, y=34, ms=3800, ease="both"))
        self.at(18, lambda: self.cut("808"), 2)
        self.at(18, lambda: self.cut("8082"), 2)
        self.at(18.5, lambda: self.cut("sub"))
        self.at(19, lambda: self.cut("bleep2"))
        self.at(19.5, lambda: self.cut("bleep"))

    def open(self):
        a = "F5' - - F5 - - C6 - - G#5 - - F5 - D#5 -"
        b = "F5' - - F5 - - C6 - - D#6 - C6 - G#5 A#5 -"
        c = "F5' - F6 - F5 - C6 - G#5 - F6 - D#6 C6 A#5 G#5"
        u = "F1== - - - - - G#1= - - - F1= - - - D#1= -"
        v = "F1== - - - - - C2= - - - A#1= - G#1= - D#1= -"
        n = [0, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 2, 1, 2, 2, 0, 1, 0, 1]
        self.win("tracker", "bleep", 2, 2, 30, 12, "cyan", text=song("bleep", 119, ["fm:bell"], n, [a], [b], [c]), play=1)
        self.win("tracker", "sub", 3, 34, 30, 12, "blue", text=song("sub", 119, ["fm:bass"], [i % 2 for i in range(20)], [u], [v]), play=1)
        self.win("tr808", "808", 47, 3, 30, 12, "grey", tempo=119)
        self.drums("clear", all=1)
        self.beat(bd="x..x..x...x..x..", sd="....x.......x...", ch="..x...x...x..xx.", rs="...x..x..x....x.", cb=".........x......")
        self.drums("play")
        self.win("cube", "cube", 48, 34, 28, 13)
        self.win("mycelium", "scope", 27, 19, 26, 10)
        self.d.do("desk_back", on=1, now=1, walk="off")


class Chill(Film):
    """London, 1989, the room upstairs. The desk is three screens wide and Wib goes along the strings with the camera behind."""
    bpm, bars = 92, 18

    def plan(self):
        self.camera = [0.0, 0.0]
        self.at(0, self.open)
        self.write(.25, "dear", "everybody", 9)
        self.at(1.5, lambda: self.d.do("desk_back", on=1, walk="wib"))
        self.write(3, "dear", "we have gone round the back to see where the evening goes", 12)
        self.at(4, lambda: self.tie("drums", "808", "garden", slack=6, colour=10, knots="long"), 3)
        self.write(8, "dear", "it is mostly string", 9)
        self.write(12, "dear", ".", 9)
        self.at(15.5, lambda: self.d.do("desk_back", on=0))
        self.at(16.5, lambda: self.d.do("door", id=self.id["home"], action="open"))

    def open(self):
        tri = lambda n: [f"{x}== " + "- " * 15 for x in n.split()]
        drops = ["- - - - E5 - - - - - B5 - - - - -", "- - - - - - G5 - - - - - D6 - - -", "- - A5 - - - - - - - - E5 - - - -", "- - - - - - - - F#5 - - B5 - - - -"]
        chords = [tri("E2 B3 G4") + [drops[0]], tri("C2 E3 B4") + [drops[1]], tri("A2 C4 G4") + [drops[2]], tri("D2 A3 F#4") + [drops[3]]]
        self.win("text_editor", "dear", 20, 6, 36, 9, "blue")
        self.win("tracker", "pad", 8, 26, 52, 14, "cyan", text=song("pad", 92, ["fm:organ", "fm:organ", "fm:organ", "fm:bell"], [0, 1, 2, 3] * 5, *chords), play=1)
        self.win("garden", "garden", 92, 20, 40, 16)
        self.win("animated_gradient", "sky", 160, 6, 40, 15)
        self.win("castle_door", "home", 194, 46, 42, 18)
        self.win("tr808", "808", 104, 52, 38, 14, "blue", tempo=92)
        self.drums("clear", all=1)
        self.beat(bd="x.........x.....", rs="......x......x..", ma="..x...x...x...x.", ch="........x.......")
        self.drums("play")
        notes = {"knots": "not:-,not:#"}                  # a note does not get past these: it drops off, and only words go on
        for a, b, c, kv in (("dear", "pad", 11, {}), ("pad", "garden", 13, notes), ("garden", "sky", 14, {}), ("sky", "home", 9, {})):
            self.tie(a + b, a, b, slack=6, colour=c, **kv)

    def each(self, f):
        s = self.d.do("desk_back_state")
        if s["walking"] and s["walking"][0]["x"]:
            w = s["walking"][0]
            home = f > self.seconds() * FPS * .8
            for i, (to, size) in enumerate(((215 if home else w["x"], 80), (55 if home else w["y"], 48))):
                self.camera[i] += (max(0, to - size / 2) - self.camera[i]) * .045
            self.d.do("pan_to", x=round(self.camera[0]), y=round(self.camera[1]))


FILMS = {"acid": Acid, "bleep": Bleep, "chill": Chill}
_now = {}


def script(d, f):                                         # each part of the film begins with a film of its own
    if f == 0 or "film" not in _now:
        _now["film"] = FILMS[_now["name"]]()
    _now["film"].step(d, f)


def listen(name):
    """What the desk plays, without a picture: [{at, window, midi|voice, level, ms}], and for every frame each string's ends and slack."""
    one = FILMS[name]()
    notes, strings = [], []
    with SteppedDesk("ears", **SIZE, **one.look) as d:
        total = round(one.seconds() * FPS)
        for f in range(total):
            one.step(d, f)
            d.step(False)
            names = {i: t for t, i in one.id.items()}
            back = {i: n for n, i in one.y.items()}
            strings.append([(back.get(y["id"], ""), names[y["from"]], y["slack"], y["on_it"]) for y in d.do("yarn_state")["yarns"]])
            if f % 25 == 24 or f == total - 1:
                for h in d.do("hear", seconds=(f % 25 + 1) / FPS)["heard"]:
                    notes.append({"at": h["at_ms"] / 1000, "window": names.get(h["window"], ""), "voice": h["voice"], "midi": h.get("midi", -1), "level": h["level"],
                                  "accent": h.get("accent", False), "ms": h.get("dur_ms", 0)})
    unique = {(n["at"], n["window"], n["voice"], n["midi"]): n for n in notes}
    return {"name": name, "seconds": one.seconds(), "bpm": one.bpm, "fps": FPS, "notes": sorted(unique.values(), key=lambda n: n["at"]), "strings": strings}


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("film", choices=FILMS)
    a.add_argument("out")
    a.add_argument("--sheet", action="store_true", help="twelve frames of it as one picture, and no film")
    a.add_argument("--cell", type=int, default=12)
    o = a.parse_args()
    _now["name"] = o.film
    one = FILMS[o.film]()
    if o.sheet:
        paint, total = Painter(), round(one.seconds() * FPS)
        w, h = 80 * 7, 50 * 14
        sheet = Image.new("RGB", (w * 6 + 20, h * 2 + 4), "white")
        with SteppedDesk("sheet", **SIZE, **one.look) as d:
            for f in range(total):
                script(d, f)
                k, at = f * 12 // total, (f * 12) % total < 12
                got = d.step(at)
                if got:
                    sheet.paste(Image.fromarray(paint.rgb(*got, cell=7)), (k % 6 * (w + 4), k // 6 * (h + 4)))
        sheet.save(o.out)
        return
    with tempfile.TemporaryDirectory() as tmp:
        heard = listen(o.film)
        Path(f"{tmp}/heard.json").write_text(json.dumps(heard))
        sound.render(heard, f"{tmp}/sound.wav")
        film(script, one.seconds(), o.out, cell=o.cell, sound=f"{tmp}/sound.wav", **SIZE, **one.look)


if __name__ == "__main__":
    main()
