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


def samples(path):
    with wave.open(str(path)) as w:
        assert w.getframerate() == 22050 and w.getnchannels() == 1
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
        assert len(all_) == 4 * 22050 and len(last) == 22050 and (all_[-22050:] == last).all()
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


def script(d, f):
    if f == 0:
        d.do("open_synth")
    if f == 10:
        d.do("synth", action="note", note="A-4", ms=300)


def main():
    with tempfile.TemporaryDirectory() as folder:
        with ThreadPoolExecutor(3) as pool:
            runs = list(pool.map(played, range(3), [folder] * 3))
        assert all((r[0] == runs[0][0]).all() and r[1] == runs[0][1] for r in runs), "the same seed, the same song"
        assert over(1, folder) < over(0, folder), "over=1 takes the place of the notes before"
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
