#!/usr/bin/env python3
"""Render a film made of character cells at 4K, and only the ten-second pieces that changed since last time.

    python3 tools/render4k.py FILM.py OUT.mp4 --end 660.6 [--audio mix.wav] [--cell 20] [--jobs 4]

FILM.py has frame(seconds), which gives an object with .ch, .ink and .paper (rows x columns), and P.yuv, WibWob-DOS's painter.
Draws 12 pictures a second and writes 24, so motion is held on twos and every file plays anywhere. cell 20 of 192 x 54 is 3840 x 2160;
cell 10 is 1080p. A piece is kept by a hash of its cells, the painter, the letters and the encoder settings: change one line of a
film and only the pieces it touches are made again. The sound is one file from start to end, never cut at a join.
"""
import argparse, hashlib, importlib.util, os, subprocess, sys, time
from multiprocessing import get_context
from pathlib import Path

FPS, OUT_FPS, SECONDS = 12, 24, 10
CODE = ["-c:v", "libx264", "-threads", "1", "-preset", "superfast", "-x264-params", "me=dia:subme=0:ref=1:fast-pskip=1:open-gop=0",
        "-bf", "0", "-g", "240", "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
        "-color_range", "tv", "-video_track_timescale", "24000"]


def load(path):
    sys.path.insert(0, str(Path(path).resolve().parent))
    spec = importlib.util.spec_from_file_location("the_film", path)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def start(path, cell, crf, keep):
    global FILM, CELL, CRF, KEEP, BASE
    FILM, CELL, CRF, KEEP = load(path), cell, crf, Path(keep)
    probe = FILM.frame(0)                       # the painter and its letters, as they come out, are part of the key
    BASE = repr((cell, crf, CODE, FPS, OUT_FPS)).encode() + Path(sys.modules[type(FILM.P).__module__].__file__).read_bytes() + FILM.P.yuv(probe.ch, probe.ink, probe.paper, cell=4)


def piece(span):
    a, b = span
    sheets, h = [], hashlib.sha256(BASE)
    for f in range(a, b):
        s = FILM.frame(f / FPS)
        s = (s.ch.copy(), s.ink.copy(), s.paper.copy())
        for q in s:
            h.update(q.tobytes())
        sheets.append(s)
    out = KEEP / (h.hexdigest()[:24] + ".mp4")
    if out.exists():
        return str(out), False
    rows, cols = sheets[0][0].shape
    tmp = str(out) + f".{os.getpid()}.mp4"
    p = subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "yuv420p", "-s", f"{cols*CELL}x{rows*CELL*2}", "-r", str(FPS),
                          "-i", "-", "-r", str(OUT_FPS), "-crf", str(CRF), *CODE, tmp], stdin=subprocess.PIPE)
    last = raw = None
    for s in sheets:
        if last is None or any((x != y).any() for x, y in zip(s, last)):
            raw = FILM.P.yuv(*s, cell=CELL)
        p.stdin.write(raw)
        last = s
    p.stdin.close()
    if p.wait():
        raise SystemExit(f"ffmpeg stopped at {a/FPS:.1f} s")
    os.replace(tmp, out)
    return str(out), True


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("film"), ap.add_argument("out")
    ap.add_argument("--end", type=float, required=True), ap.add_argument("--audio")
    ap.add_argument("--cell", type=int, default=20), ap.add_argument("--crf", type=int, default=18)
    ap.add_argument("--jobs", type=int, default=os.cpu_count()), ap.add_argument("--keep", default="/tmp/render4k")
    a = ap.parse_args()
    os.environ.update(OMP_NUM_THREADS="1", NUMBA_NUM_THREADS="1")
    Path(a.keep).mkdir(parents=True, exist_ok=True)
    t, n = time.time(), round(a.end * FPS)
    start(str(Path(a.film).resolve()), a.cell, a.crf, a.keep)      # here first, so a broken film stops at once with one message
    spans = [(k, min(n, k + SECONDS * FPS)) for k in range(0, n, SECONDS * FPS)]
    with get_context("spawn").Pool(a.jobs, start, (str(Path(a.film).resolve()), a.cell, a.crf, a.keep)) as pool:
        got = pool.map(piece, spans, chunksize=1)
    lst = Path(a.keep) / f"list-{os.getpid()}.txt"
    lst.write_text("".join(f"file '{p}'\n" for p, _ in got))
    snd = ["-i", a.audio, "-map", "0:v", "-map", "1:a", "-c:a", "aac", "-b:a", "320k", "-t", str(n / FPS)] if a.audio else []
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", str(lst), *snd, "-c:v", "copy", "-movflags", "+faststart", a.out], check=True)
    lst.unlink()
    print(f"{a.out}: {n/FPS:.1f} s of film in {time.time()-t:.0f} s, {sum(new for _, new in got)} of {len(got)} pieces made, {os.path.getsize(a.out)/1e6:.0f} MB")


if __name__ == "__main__":
    main()
