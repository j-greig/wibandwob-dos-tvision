"""Plays what films.py heard on the desk, with voices of the kind the three musics were made with. Stereo, 44.1 kHz."""
import wave
from pathlib import Path

import numpy as np
from numba import njit

R = 44100
SAMPLES = Path(__file__).resolve().parents[2] / "modules/tr808/samples"


def hz(midi):
    return 440 * 2 ** ((midi - 69) / 12)


def drum(name, tune=1.0):
    with wave.open(str(SAMPLES / f"{name}.wav")) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), np.int16) / 32768
        n = int(len(x) * R / w.getframerate() / tune)
    return np.interp(np.arange(n) * len(x) / n, np.arange(len(x)), x)


def kick(tone=48, seconds=.42, punch=130, bend=.028):
    """The recording is a click for a small speaker: under it goes a sine that falls to its tone."""
    t = np.arange(int(R * seconds)) / R
    f = tone + punch * np.exp(-t / bend)
    return np.tanh(np.sin(2 * np.pi * np.cumsum(f) / R) * np.exp(-t / (seconds * .33)) * 1.6)


@njit(cache=True)
def _ladder(x, cut, res, drive):
    """Four poles with feedback, stepped twice a sample."""
    out = np.empty_like(x)
    a = b = c = d = 0.0
    for i in range(len(x)):
        g = 1 - np.exp(-2 * np.pi * min(cut[i], 15000) / (2 * R))
        for _ in range(2):
            u = np.tanh(drive * x[i] - res[i] * d)
            a += g * (u - a)
            b += g * (a - b)
            c += g * (b - c)
            d += g * (c - d)
        out[i] = d
    return out


def ladder(x, cut, res, drive):                           # res: one number, or one a sample
    return _ladder(x, cut, res * np.ones(len(x)), drive)


@njit(cache=True)
def saw(freq, phase=0.0):
    out = np.empty_like(freq)
    p = phase
    for i in range(len(freq)):
        dt = freq[i] / R
        v = 2 * p - 1
        if p < dt:
            q = p / dt
            v -= q + q - q * q - 1
        elif p > 1 - dt:
            q = (p - 1) / dt
            v -= q * q + q + q + 1
        out[i] = v
        p += dt
        if p >= 1:
            p -= 1
    return out


@njit(cache=True)
def echo(x, delay, back, damp):
    out = np.zeros_like(x)
    low = 0.0
    for i in range(delay, len(x)):
        low += damp * ((x[i - delay] + back * out[i - delay]) - low)
        out[i] = low
    return out


def room(x, seconds, seed, dark=5000, pre=.02):
    """A reverb: noise that dies away, a different one for each ear."""
    rng = np.random.default_rng(seed)
    n = int(R * seconds * 1.4)
    t = np.arange(n) / R
    out = []
    size = 1 << int(np.ceil(np.log2(len(x) + n)))
    spec = np.fft.rfft(x, size)
    f = np.fft.rfftfreq(n, 1 / R)
    for _ in range(2):
        ir = np.fft.irfft(np.fft.rfft(rng.standard_normal(n)) / (1 + (f / dark) ** 2) * (f / (f + 180)), n) * np.exp(-6.9 * t / seconds)
        ir /= np.sqrt((ir ** 2).sum())
        ir = np.concatenate([np.zeros(int(pre * R)), ir])[:n]
        out.append(np.fft.irfft(spec * np.fft.rfft(ir, size), size)[:len(x)])
    return np.array(out)


class Mix:
    def __init__(self, heard):
        self.h = heard
        self.n = int(heard["seconds"] * R)
        self.dry, self.rev, self.dly = np.zeros((2, self.n)), np.zeros(self.n), np.zeros(self.n)

    def lay(self, x, at, level=1.0, pan=0.0, rev=0.0, dly=0.0):
        i = int(at * R)
        x = x[: max(0, self.n - i)] * level
        for ear, side in ((0, -pan), (1, pan)):
            self.dry[ear, i:i + len(x)] += x * np.cos((1 - side) * np.pi / 4) * 1.2
        self.rev[i:i + len(x)] += x * rev
        self.dly[i:i + len(x)] += x * dly

    def frame(self, at):
        s = self.h["strings"]
        return s[min(len(s) - 1, max(0, int(at * self.h["fps"])))]

    def notes(self, window, always=False):                # only while a string is in the machine
        for n in self.h["notes"]:
            if n["window"] == window and (always or any(s[1] == window for s in self.frame(n["at"]))):
                yield n

    def curve(self, value):                               # one number a frame, made smooth, one a sample
        v = np.array([value(s) for s in self.h["strings"]], float)
        v = np.convolve(np.pad(v, 6, mode="edge"), np.ones(13) / 13, "valid")
        return np.interp(np.arange(self.n) / R, (np.arange(len(v)) + .5) / self.h["fps"], v)

    def drums(self, kit, **kv):
        for n in self.notes("808", **kv):
            if n["voice"] in kit:
                x, level, pan, rev, dly = kit[n["voice"]]
                self.lay(x, n["at"], level * min(1.3, n["level"]), pan, rev, dly)

    def out(self, path, reverb, beats, back, damp, wet=1.0, push=1.1, fade=1.2):
        d = int(60 / self.h["bpm"] * beats * R)
        e = echo(self.dly, d, back, damp)
        late = np.zeros_like(e)
        late[d // 2:] = e[:-(d // 2)]
        out = self.dry + np.array([e, late * .85]) + room(self.rev + e * .25, *reverb) * wet
        out -= out.mean(axis=1, keepdims=True)
        out = np.tanh(out / np.percentile(np.abs(out), 99.7) * push) * .9
        k = int(fade * R)
        out[:, -k:] *= np.cos(np.linspace(0, np.pi / 2, k)) ** 2
        with wave.open(path, "wb") as w:
            w.setnchannels(2)
            w.setsampwidth(2)
            w.setframerate(R)
            w.writeframes((out.T * 32000).astype(np.int16).tobytes())


def acid(m, path):
    """One saw through a filter that rings. How tight its string is opens the filter."""
    notes = list(m.notes("303"))
    slack = m.curve(lambda s: next((y[2] for y in s if y[0] == "303"), 24))
    open_ = np.clip(1 - slack / 24, 0, 1)
    f, env, amp, acc = np.zeros(m.n), np.zeros(m.n), np.zeros(m.n), np.zeros(m.n)
    step, slid, was = 15 / m.h["bpm"], False, 0
    for k, n in enumerate(notes):
        i = int(n["at"] * R)
        end = int((notes[k + 1]["at"] if k + 1 < len(notes) else m.h["seconds"]) * R)
        t = np.arange(end - i) / R
        to = hz(n["midi"])
        slide = n["ms"] > step * 1000 * 1.2
        f[i:end] = to + ((was or to) - to) * np.exp(-t / .022) if slid else to
        gate = end - i if slide else int(step * .62 * R)
        hard = n["level"] > .68
        if not slid:
            env[i:end] = np.exp(-t / (.09 if hard else .2))
        elif i:
            env[i:end] = env[i - 1] * np.exp(-t / .2)
        amp[i:end] = np.where(np.arange(end - i) < gate, 1, np.exp(-(np.arange(end - i) - gate) / (R * .012)))
        acc[i:end] = hard * np.exp(-t / .12)
        slid, was = slide, to
    f[f == 0] = 55
    amp = np.convolve(amp, np.hanning(180) / np.hanning(180).sum(), "same")
    cut = 130 * 2 ** (open_ * 3.4 + env * (1.1 + open_ * 1.9) + acc * 1.1)
    x = ladder(saw(f), cut, 3.0 + open_ * .85 + acc * .1, 1.5) * amp * (1 + acc * .5)
    m.lay(np.tanh(x * 3.2), 0, .5, 0, .05, .12)
    clap = drum("cp")
    m.drums({"bd": (kick(50, .4), 1.0, 0, 0, 0), "cp": (clap, .75, .05, .25, .1), "sd": (drum("sd"), .35, -.1, .1, .1), "ch": (drum("ch"), .3, .25, .02, 0),
             "oh": (drum("oh"), .33, -.2, .05, 0), "cb": (drum("cb"), .22, .4, .1, .25)})
    m.out(path, (1.1, 1, 6000), .75, .35, .35)


def bleep(m, path):
    """A test tone, a very low note, and a lot of room between them."""
    two = m.curve(lambda s: 1.0 if any(y[0] == "bleep2" for y in s) else 0.0)
    for n in m.notes("bleep"):
        t = np.arange(int(R * .5)) / R
        w = hz(n["midi"])
        x = np.sin(2 * np.pi * w * t + .5 * np.sin(2 * np.pi * w * 2 * t) * np.exp(-t / .03)) * np.exp(-t / .11) * np.minimum(1, t / .002)
        k = two[min(m.n - 1, int(n["at"] * R))]
        m.lay(x, n["at"], .3 * (1.2 if n["level"] > .6 else 1), -.25, .12 + .1 * k, .18 + .42 * k)
        if k > .5:
            m.lay(np.sin(2 * np.pi * w / 2 * t) * np.exp(-t / .07) * np.minimum(1, t / .002), n["at"], .14, .4, .1, .2)
    for n in m.notes("sub"):
        s = max(.2, n["ms"] / 1000)
        t = np.arange(int(R * (s + .12))) / R
        w = hz(n["midi"])
        f = w + w * .5 * np.exp(-t / .018)
        x = np.sin(2 * np.pi * np.cumsum(f) / R)
        x = np.tanh(x * 1.7) * .8 * np.minimum(1, t / .004) * np.where(t < s, 1, np.exp(-(t - s) / .03)) * np.exp(-t / 1.6)
        m.lay(x, n["at"], .52)
    m.drums({"bd": (kick(54, .26, 160, .02), .72, 0, 0, 0), "sd": (drum("sd", .92), .55, 0, .22, 0), "ch": (drum("ch"), .4, .3, 0, .1), "rs": (drum("rs"), .4, -.35, .1, .2),
             "cb": (drum("cb", 1.3), .16, .5, .2, .4)})
    m.out(path, (1.7, 2, 4200), .75, .5, .4)


def chill(m, path):
    """Chords that take a whole bar to arrive, water under them, and drops in a long room."""
    rng = np.random.default_rng(4)
    bar = 240 / m.h["bpm"]
    for n in m.notes("pad", always=True):
        low, w = n["midi"], hz(n["midi"])
        if n["midi"] > 72:
            t = np.arange(int(R * 2)) / R
            x = np.sin(2 * np.pi * w * t + .9 * np.sin(2 * np.pi * w * 3.01 * t) * np.exp(-t / .12)) * np.exp(-t / .5) * np.minimum(1, t / .004)
            m.lay(x, n["at"], .085, rng.uniform(-.6, .6), .35, .5)
            continue
        size = int(R * bar * 1.7)
        t = np.arange(size) / R
        env = np.minimum(1, t / (bar * .45)) * np.where(t < bar, 1, np.exp(-(t - bar) / (bar * .22)))
        if low < 48:
            m.lay(np.tanh(np.sin(2 * np.pi * w * t) * 1.2) * np.minimum(1, t / .08) * np.where(t < bar * .9, 1, np.exp(-(t - bar * .9) / .15)), n["at"], .19)
        for k, (pan, off) in enumerate(((-.7, -.0042), (0, .0007), (.7, .0045))):
            wob = w * (1 + off + .0016 * np.sin(2 * np.pi * (.21 + k * .07) * (t + n["at"])))
            cut = 420 + 900 * np.sin(np.pi * np.clip((n["at"] + t) / m.h["seconds"], 0, 1)) ** 2 + 260 * np.sin(2 * np.pi * .09 * (n["at"] + t) + k)
            m.lay(ladder(saw(wob, .13 * k + .31), cut, .7, .8) * env, n["at"], .17 if low >= 48 else .1, pan, .3)
    noise = rng.standard_normal((2, m.n))                 # waves, one every other bar, and never quite nothing
    t = np.arange(m.n) / R
    for ear in (0, 1):
        swell = .16 + .84 * np.clip(np.sin(2 * np.pi * t / (bar * 2) - 1.1 + ear * .5), 0, 1) ** 2.2
        m.dry[ear] += ladder(noise[ear] * .5, 260 + 2300 * swell, .15, .7) * swell * .24
    m.drums({"bd": (kick(44, .6, 60, .03), .5, 0, .05, 0), "rs": (drum("rs", .8), .13, .35, .5, .5), "ma": (drum("ma"), .1, -.5, .3, .2), "ch": (drum("oh", .8), .07, .5, .4, .4)})
    m.out(path, (4.8, 3, 3200, .05), .75, .62, .22, wet=1.25, push=.62, fade=3.5)


def render(heard, path):
    {"acid": acid, "bleep": bleep, "chill": chill}[heard["name"]](Mix(heard), path)
