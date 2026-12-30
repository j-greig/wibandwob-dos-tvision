#!/usr/bin/env python3
"""A desk that is filmed: its own sound as a file, and apps that listen, twice the same (docs/machine-sound.md, docs/desk-clock.md)."""
import json
import sys
import tempfile
import wave
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from deskstep import SteppedDesk, film  # noqa: E402

SINGER = """app Singer
can desk sound
let n = 0
every 0.5 : n = random(48, 72); run synth action=note midi={n} ms=200
text {n}
"""
LISTENER = """app Listener
can desk
let heard = ""
let looks = 0
let quote = 0
every 0.1 : looks = looks + 1; run hear last=1 of=synth
every 0.1 : heard = field(said, "note"); quote = 1 if has(said, "\\"note\\":")
text {heard}
"""
GREEDY = """app Greedy
can desk
let after = 0
let lost = 0
every 0.1 : run window_title id=self title=x; run window_title id=self title=y; run window_title id=self title=z; after = after + 1
text {after}
"""

DICE = """app Dice
let rolled = 0
every 0.1 : rolled = rolled * 7 % 100003 + random(1, 9)
text {rolled}
"""


def samples(path):
    with wave.open(str(path)) as w:
        assert w.getframerate() == 44100 and w.getnchannels() == 1
        return np.frombuffer(w.readframes(w.getnframes()), "<i2")


def value(d, w, name):
    return d.do("app_state", id=w)["values"][name]


def played(k, folder):
    apps = Path(folder) / f"apps{k}"
    apps.mkdir()
    for name, text in (("singer", SINGER), ("listener", LISTENER), ("greedy", GREEDY)):
        (apps / f"{name}.app").write_text(text)
    with SteppedDesk(f"ears{k}", cols=80, rows=50, seed=7, apps=apps) as d:
        d.do("open_synth", x=0, y=30)
        s = d.do("open_app", called="singer", x=3, y=2)["id"]
        at = {w["id"]: w for w in d.do("get_state")["windows"]}[s]
        assert (at["x"], at["y"]) == (3, 2), at
        assert d.do("open_app", called="singer")["id"] == s, "one window of an app"
        listener = d.do("open_app", called="listener", x=40, y=2)["id"]
        greedy = d.do("open_app", called="greedy", x=3, y=14)["id"]
        for _ in range(100):
            d.step(look=False)
        assert int(value(d, listener, "looks")) >= 38, "it looks ten times a second for ever"
        assert value(d, listener, "heard"), "and knows the note"
        assert value(d, listener, "quote") == "1", "a quote in the text of an app is a quote"
        assert d.do("app_state", id=listener)["trouble"] == ""
        assert "too many commands" in d.do("app_state", id=greedy)["trouble"], "a refusal is told"
        assert int(value(d, greedy, "after")) >= 38, "and the rest of the line is done"
        d.do("app_set", id=greedy, what="lost", to="+2")
        d.do("app_set", id=greedy, what="lost", to="+-1")
        assert value(d, greedy, "lost") == "1"
        assert d.do("open_app", called="singer", another=1)["id"] != s
        out = Path(folder) / f"{k}.wav"
        assert d.sound(out) > 1000, "the desk was heard"
        end = Path(folder) / f"{k}-end.wav"
        d.sound(end, seconds=1)
        all_, last = samples(out), samples(end)
        assert len(all_) == 4 * 44100 and len(last) == 44100 and (all_[-44100:] == last).all()
        return all_, value(d, listener, "heard")


def over(on, folder):
    """How loud three notes are that begin before the one before is over."""
    with SteppedDesk(f"over{on}", cols=80, rows=50) as d:
        d.do("open_synth", x=0, y=0)
        for _ in range(3):
            d.do("synth", action="notes", notes="C-3", dur=900, over=on)
            for _ in range(3):
                d.step(look=False)
        d.sound(f"{folder}/over{on}.wav")
        a = np.abs(samples(f"{folder}/over{on}.wav").astype(int))
        return a.max()


QUICK = """app Quick
can desk sound
let t = 0
let row = ""
every 0.05 : t = t + 0.05
every 0.5 : run synth action=note note=C-4 ms=100; row = row & random(1, 9)
text {t}
"""


def whisper(folder):
    """A word is sung as loud as vel= says."""
    with SteppedDesk("whisper", cols=80, rows=50) as d:
        if "ready" not in str(d.do("voice", action="state")) and "err" in d.desk.ipc("synth", action="sing", words="ma", unseen=1):
            return                                            # no voice on this machine
        peaks = []
        for vel in (127, 30, 127):                            # the first may meet what the desk says as it opens
            d.do("synth", action="sing", words="ma", vel=vel, unseen=1)
            for _ in range(20):
                d.step(look=False)
            peaks.append(d.sound(f"{folder}/whisper.wav", .7))
        assert peaks[2] > 3 * peaks[1] > 0, peaks


def alone(folder):
    """An app is heard with no synth window, twenty times a second is twenty, and a seed set later counts."""
    apps = Path(folder) / "alone"
    apps.mkdir()
    (apps / "quick.app").write_text(QUICK)
    with SteppedDesk("alone", cols=80, rows=50, seed=7, apps=apps) as d:
        def chosen(seed):
            d.do("app_set", id=w, what="row", to="")
            d.do("desk_clock", seed=seed)
            for _ in range(100):
                d.step(look=False)
            return value(d, w, "row")
        w = d.do("open_app", called="quick")["id"]
        rows = [chosen(s) for s in (1, 2, 1)]
        assert rows[0] == rows[2] != rows[1] and len(rows[0]) == 8, rows
        assert 11.8 < float(value(d, w, "t")) < 12.2, value(d, w, "t")
        assert len(d.do("get_state")["windows"]) == 1, "no synth window over the picture"
        assert d.sound(f"{folder}/alone.wav") > 1000
        out = d.do("open_synth", x=0, y=70)["id"]
        at = {v["id"]: v for v in d.do("get_state")["windows"]}[out]
        assert (at["x"], at["y"]) == (0, 70), at


def loud(a):
    return float(np.sqrt(np.mean((a / 32768.0) ** 2)))


def bright(a):
    """How much of it is above 1000 Hz, against the whole."""
    f = np.abs(np.fft.rfft(a.astype(float))) ** 2
    return float(f[int(1000 * len(a) / 44100):].sum() / max(1, f.sum()))


def weather(folder):
    """Rain is heard as hard as it falls, the ears call it rain, snow is silent."""
    with SteppedDesk("rainheard", cols=80, rows=50, seed=7) as d:
        def second(name):
            for _ in range(50):
                d.step(look=False)
            d.sound(f"{folder}/{name}.wav", seconds=1)
            return samples(f"{folder}/{name}.wav")
        assert loud(second("before")) == 0
        d.do("weather", action="snow", seed=3)
        assert loud(second("snow")) == 0, "snow is silent"
        d.do("weather", action="drizzle", seed=3)
        soft = loud(second("drizzle"))
        d.do("weather", action="rain", rate=120, seed=3)
        hard = loud(second("rain"))
        assert .002 < soft < hard * .7 and hard < .1, (soft, hard)
        said = d.do("hear", of="rain")
        assert said["sounding"][0]["source"] == "rain" and "rain" in said["summary"], said
        d.do("weather", action="rain", sound=0, seed=3)
        assert loud(second("quiet")) == 0, "sound=0 rains without a sound"
        d.do("weather", action="rain", rate=120, seed=3)
        second("again")
        d.do("weather", action="off")
        assert loud(second("off")) == 0
        assert d.do("hear", of="rain", seconds=1)["sounding"] == []


def walled(k, folder):
    """The same notes with the mix as through a wall in the middle: k=0 is never told of a wall, 1 is told muffle=0."""
    with SteppedDesk(f"wall{k}", cols=80, rows=50) as d:
        d.do("open_synth")
        for i in range(3):
            if k == 1 or k == 2 and i != 1:
                d.do("sound", muffle=0, ms=200)
            if k == 2 and i == 1:
                d.do("sound", muffle=1, ms=200)
            d.do("synth", action="note", note="A-3", patch="brass", ms=1000)
            for _ in range(50):
                d.step(look=False)
        d.sound(f"{folder}/wall{k}.wav")
        return samples(f"{folder}/wall{k}.wav")


def rolled(k):
    """An app is read when it is written, when it opens and when its file is touched: none of that throws the dice."""
    with SteppedDesk(f"dice{k}", cols=80, rows=50, seed=7) as d:
        for _ in range(k):
            d.do("app_write", called="dice", text=DICE)
        w = d.do("open_app", called="dice")["id"]
        for _ in range(50):
            d.step(look=False)
        return value(d, w, "rolled")


def script(d, f):
    if f == 0:
        d.do("open_synth")
    if f == 10:
        d.do("synth", action="note", note="A-4", ms=300)


def main():
    with tempfile.TemporaryDirectory() as folder:
        with ThreadPoolExecutor(3) as pool:
            dice = list(pool.map(rolled, (1, 2, 3)))
            runs = list(pool.map(played, range(3), [folder] * 3))
        assert all((r[0] == runs[0][0]).all() and r[1] == runs[0][1] for r in runs), "the same seed, the same song"
        weather(folder)
        whisper(folder)
        alone(folder)
        with ThreadPoolExecutor(3) as pool:
            plain, told, wall = pool.map(walled, range(3), [folder] * 3)
        assert (plain == told).all(), "muffle=0 leaves the samples as they are"
        s = 2 * 44100
        assert (plain[:s] == wall[:s]).all() and (plain[-s // 4:] == wall[-s // 4:]).all(), "before the wall, and when it has gone"
        mid = slice(s + 8000, s + 20000)
        assert loud(wall[mid]) < .7 * loud(plain[mid]) and bright(wall[mid]) < .3 * bright(plain[mid]), "less of it, and duller"
        assert abs(np.diff(wall.astype(int))).max() <= abs(np.diff(plain.astype(int))).max(), "and no click"
        assert over(1, folder) < over(0, folder), "over=1 takes the place of the notes before"
        assert dice[0] != "0" and dice[0] == dice[1] == dice[2], f"the same seed, the same dice: {dice}"
        out = f"{folder}/film.mp4"
        film(script, 1.6, out, cell=8, desks=3, cols=80, rows=50, used=f"{folder}/used.json")
        import subprocess
        raw = np.frombuffer(subprocess.run(["ffmpeg", "-v", "error", "-i", out, "-f", "s16le", "-ac", "1", "-ar", "22050", "-"], check=True, capture_output=True).stdout, "<i2")
        first = np.argmax(np.abs(raw) > 800) / 22050
        assert abs(first - 10 / 25) < .03, f"the note is under its frame, not at {first}"
        assert json.loads(Path(f"{folder}/used.json").read_text())["synth"] == 1
    print("stepped sound: ok")


if __name__ == "__main__":
    main()
