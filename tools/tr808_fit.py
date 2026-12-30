#!/usr/bin/env python3
"""Fit the TR-808's voices (app/tr808_voice.cpp) to recordings of a real machine, and score them.

  uv run --with numpy --with scipy tools/tr808_fit.py score REF
  uv run --with numpy --with scipy tools/tr808_fit.py fit REF bd sd ...      prints new kFit rows

REF is a folder laid out as Michael Fischer's 1994 set of a real TR-808: BD/BD5025.WAV is the bass drum with its first
knob at 5.0 and its second at 2.5 ("10" is fully up). The npm package @fluid-music/tr-808 carries it. It is not ours:
keep it out of this repository.

The score is the mean distance in dB between two sounds over 26 bands of pitch and slices of time, once their level is
matched; cells more than 55 dB under the loudest are left out. Lower is nearer.
"""
import ctypes, glob, os, subprocess, sys, tempfile
import warnings; warnings.filterwarnings("ignore")
import numpy as np
import scipy.io.wavfile as W
import scipy.optimize as O
import scipy.signal as S

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAMES = "BD SD LT MT HT RS CB CP MA CL CY OH CH LC MC HC".split()
KNOB = {"00": 0.0, "25": 0.25, "50": 0.5, "75": 0.75, "10": 1.0}
RATE = 44100


def lib():
    so = os.path.join(tempfile.mkdtemp(), "v.so")
    subprocess.run(["c++", "-O2", "-std=c++17", "-shared", "-fPIC", "-DTR808_FIT_LIB", HERE + "/app/tr808_voice.cpp", "-o", so], check=True)
    L = ctypes.CDLL(so)
    L.tr808_fit.restype = ctypes.POINTER(ctypes.c_double)
    L.tr808_render.argtypes = [ctypes.c_int, ctypes.c_double, ctypes.c_double, ctypes.c_double, ctypes.c_uint, ctypes.POINTER(ctypes.c_float), ctypes.c_int]
    return L


def render(L, v, a, b, seed=3, accent=0.0):
    buf = (ctypes.c_float * (RATE * 5))()
    n = L.tr808_render(NAMES.index(v), a, b, accent, seed, buf, len(buf))
    return np.array(buf[:n])


def load(p):
    r, x = W.read(p)
    x = x.astype(float) / 32768
    x = x[:, 0] if x.ndim > 1 else x
    if r != RATE:
        x = S.resample_poly(x, RATE, r)
    return x[max(0, np.argmax(np.abs(x) > 0.02 * np.abs(x).max()) - 5):]


EDGES = np.geomspace(35, 18000, 27)
TIMES = np.concatenate([[0, .004, .008, .014, .022, .032, .045, .06, .08, .1, .13, .17, .22, .3, .4, .55, .75, 1, 1.4, 2, 3]])


def cells(x):
    """Power in each band and slice of time."""
    x = np.concatenate([np.zeros(256), x, np.zeros(max(0, int(RATE * 3.1) - len(x)))])
    _, _, a = S.stft(x, RATE, nperseg=512, noverlap=448, boundary=None)         # short windows for time
    f1, t1 = np.fft.rfftfreq(512, 1 / RATE), (np.arange(a.shape[1]) * 64) / RATE
    _, _, b = S.stft(np.concatenate([np.zeros(1792), x]), RATE, nperseg=4096, noverlap=3840, boundary=None)   # long ones for low notes
    f2, t2 = np.fft.rfftfreq(4096, 1 / RATE), (np.arange(b.shape[1]) * 256) / RATE
    out = np.zeros((26, len(TIMES) - 1))
    for i in range(26):
        P, f, t = (np.abs(b) ** 2 * 8, f2, t2) if EDGES[i] < 400 else (np.abs(a) ** 2, f1, t1)
        m = (f >= EDGES[i]) & (f < EDGES[i + 1])
        if not m.any():
            m = np.arange(len(f)) == np.argmin(np.abs(f - (EDGES[i] + EDGES[i + 1]) / 2))
        row = P[m].sum(0)
        for j in range(len(TIMES) - 1):
            w = (t >= TIMES[j]) & (t < TIMES[j + 1])
            out[i, j] = row[w].mean() if w.any() else row[np.argmin(np.abs(t - TIMES[j]))]
    return 10 * np.log10(out + 1e-12)


def distance(want, got):
    keep = (want > want.max() - 55) | (got > got.max() - 55)
    w, g = np.maximum(want - want.max(), -65)[keep], np.maximum(got - got.max(), -65)[keep]
    d = g - w
    return np.mean(np.abs(d - np.clip(np.median(d), -6, 6)))


def refs(ref, v):
    out = []
    for p in sorted(glob.glob(f"{ref}/{v}/{v}*.WAV")):
        k = os.path.basename(p)[len(v):-4]
        a, b = (KNOB[k[:2]] if k else 0.5), (KNOB[k[2:]] if len(k) == 4 else 0.5)
        out.append((a, b, cells(load(p)), os.path.basename(p)[:-4]))
    return out


def mean(L, v, R):
    return float(np.mean([distance(c, cells(render(L, v, a, b))) for a, b, c, _ in R]))


def main():
    what, ref, rest = sys.argv[1], sys.argv[2], [a for a in sys.argv[3:] if not a.startswith("-")]
    L = lib()
    if what == "score":
        tot = []
        for v in [r.upper() for r in rest] or NAMES:
            R = refs(ref, v)
            tot.append(mean(L, v, R))
            print(f"{v}  {tot[-1]:5.1f} dB")
        print(f"all {np.mean(tot):.1f} dB")
        return
    for v in [r.upper() for r in rest]:
        R = refs(ref, v)
        if len(R) > 9:
            R = [r for r in R if (r[0] * 4 + r[1] * 4) % 2 == 0]
        k = L.tr808_fit(NAMES.index(v))
        x0 = np.array([k[i] for i in range(24)])
        used = [i for i in range(24) if x0[i] != 0]
        best = x0.copy()

        def cost(z):
            for n, i in enumerate(used):
                k[i] = x0[i] + z[n] * abs(x0[i]) * 0.3
            c = mean(L, v, R)
            return c if np.isfinite(c) else 99.0

        first = cost(np.zeros(len(used)))
        rng = np.random.default_rng(1)
        z, c, step = np.zeros(len(used)), first, np.full(len(used), 0.5)
        for _ in range(int(os.environ.get("ROUNDS", "14"))):         # one number at a time, and now and then a few together
            for n in rng.permutation(len(used)):
                for s in (step[n], -step[n]):
                    y = z.copy(); y[n] += s
                    d = cost(y)
                    if d < c:
                        z, c, step[n] = y, d, step[n] * 1.4
                        break
                else:
                    step[n] *= 0.5
        cost(z)
        print(f"/* {v} {first:.2f} -> {c:.2f} */ {{" + ", ".join(f"{k[i]:.5g}" for i in range(max(used) + 1)) + "},", flush=True)


if __name__ == "__main__":
    main()
