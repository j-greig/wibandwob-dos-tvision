"""Sound for a film: notes, noise, files and spoken lines laid on one track.

    m = Mix(20)                                        # seconds
    m.tune("C4 E4 G4 - C5", at=0, beat=0.24, wave="square", gain=.2)      # - is a rest, C4:2 lasts two beats
    m.noise(3.0, 0.08, gain=.3)
    m.file("door.wav", at=5)
    m.save("out.wav")

    voices(LINES, "my-film/voice")                     # Wib and Wob speak the lines, one file each, in the folder you name
    m.lines(LINES, "my-film/voice")                    # these, or your own recordings (clip), laid where the lines are; a line is anything with at, who and text
"""
import hashlib
import re
import subprocess
import wave
from pathlib import Path

import numpy as np

RATE = 48000
VOICES = {"wib": "Sandy (English (UK))", "wob": "Grandpa (English (UK))"}
SOUNDS = (".wav", ".mp3", ".m4a", ".aac", ".aif", ".aiff", ".flac", ".ogg", ".opus")
SAY = Path(__file__).resolve().parent / "voice" / "small_say.mjs"
SEMI = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def hertz(note):
    """440, "A4", "C#5" or "Bb3"."""
    if not isinstance(note, str):
        return float(note)
    n = SEMI[note[0].upper()] + note.count("#") - note[1:].count("b") + 12 * int(note.strip("ABCDEFGabcdefg#"))
    return 440 * 2 ** ((n - 57) / 12)


def read(path):
    """A sound file as two channels at 48000."""
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-f", "f32le", "-ac", "2", "-ar", str(RATE), "-"], check=True, capture_output=True).stdout
    return np.frombuffer(raw, "<f4").reshape(-1, 2)


def spoken(folder, line):
    """The file a line's voice is kept in. New words get a new file."""
    return Path(folder) / f"{line.who}-{hashlib.sha1(line.text.encode()).hexdigest()[:10]}.wav"


def clip(folder, line, n=0, home="."):
    """The recording of a line, or None: the line's own clip (a path from home), the small voice's file, or in folder the
    file that begins with the line's number, counted from 1 (01.wav, 2 wob.mp3), or is called by its words (is-it-raining.wav)."""
    if getattr(line, "clip", ""):
        path = Path(home) / line.clip
        if not path.exists():
            raise FileNotFoundError(f"no {path}, the clip of \"{line.text}\"")
        return path
    if spoken(folder, line).exists():
        return spoken(folder, line)
    words = "-".join(re.findall(r"[a-z0-9']+", line.text.lower()))
    files = sorted(f for f in Path(folder).glob("*") if f.suffix.lower() in SOUNDS)
    said = [f for f in files if words and f.stem.lower() == words] or [f for f in files if n and re.match(rf"0*{n}(?!\d)", f.stem)]
    if len(said) > 1:
        raise ValueError(f"which is line {n}: {' or '.join(f.name for f in said)}?")
    return said[0] if said else None


def voices(lines, folder, home=".", wpm=190):
    """Speaks the lines that have no recording yet. Who is not Wib or Wob stays silent."""
    Path(folder).mkdir(parents=True, exist_ok=True)
    for n, l in enumerate(lines, 1):
        if l.who in VOICES and not clip(folder, l, n, home):
            r = subprocess.run(["node", str(SAY), "-v", VOICES[l.who], "-r", str(wpm), "-o", str(spoken(folder, l)), l.text], capture_output=True, text=True)
            if r.returncode:
                raise RuntimeError(f"{r.stderr.strip()[-300:]}\nThe small voice is fetched once with: node tools/voice/fetch_voice.mjs")


class Mix:
    def __init__(self, seconds):
        self.a = np.zeros((round(seconds * RATE), 2), np.float32)
        self.spoken = set()

    def put(self, sound, at, gain=1.0, pan=0.0):
        """pan: -1 is left, 1 is right. What is before the start or after the end is cut."""
        sound = np.asarray(sound, np.float32)
        if sound.ndim == 1:
            sound = np.repeat(sound[:, None], 2, 1)
        i = round(at * RATE)
        sound = sound[max(0, -i):]
        i = max(0, i)
        sound = sound[:max(0, len(self.a) - i)]
        self.a[i:i + len(sound)] += sound * gain * np.array([min(1, 1 - pan), min(1, 1 + pan)], np.float32)

    def file(self, path, at, gain=1.0, pan=0.0):
        self.put(read(path), at, gain, pan)

    def note(self, note, at, seconds, wave="square", gain=0.2, pan=0.0, duty=0.5):
        """wave: square, triangle, saw or sine."""
        t = np.arange(round(seconds * RATE)) / RATE
        p = t * hertz(note) % 1
        s = {"square": lambda: np.where(p < duty, 1.0, -1.0), "triangle": lambda: 4 * abs(p - 0.5) - 1, "saw": lambda: 2 * p - 1, "sine": lambda: np.sin(2 * np.pi * p)}[wave]()
        self.put(s * self._edge(len(t)) * np.exp(-2 * t / max(seconds, .01)), at, gain, pan)

    def noise(self, at, seconds, gain=0.2, pan=0.0, hold=1, seed=1):
        """hold: samples each value lasts; more is lower."""
        n = round(seconds * RATE)
        s = np.repeat(np.random.default_rng(seed).uniform(-1, 1, n // hold + 1), hold)[:n]
        self.put(s * np.linspace(1, 0, n) ** 2, at, gain, pan)

    def tune(self, notes, at=0.0, beat=0.25, **how):
        """Returns the second it ends at."""
        for word in notes.split():
            note, _, beats = word.partition(":")
            long = float(beats or 1) * beat
            if note != "-":
                self.note(note, at, long * .95, **how)
            at += long
        return at

    def lines(self, lines, folder, home=".", gain=1.0):
        """Each line's recording at its time. One that is there already is not laid over itself, which would double it: film.py places
        what the film's own sound(m) has not."""
        for n, l in enumerate(lines, 1):
            path = clip(folder, l, n, home)
            if path and (str(path), l.at) not in self.spoken:
                self.spoken.add((str(path), l.at))
                self.file(path, l.at, gain)

    @staticmethod
    def _edge(n):
        e = np.ones(n)
        k = min(n // 2, RATE // 400)
        if k:
            e[:k], e[-k:] = np.linspace(0, 1, k), np.linspace(1, 0, k)
        return e

    def save(self, path, peak=0.89):
        """Louder than peak is turned down as a whole."""
        most = float(abs(self.a).max()) if len(self.a) else 0
        out = self.a * (min(1, peak / most) if most else 1)
        with wave.open(str(path), "wb") as f:
            f.setnchannels(2)
            f.setsampwidth(2)
            f.setframerate(RATE)
            f.writeframes((out * 32767).astype("<i2").tobytes())
        return path
