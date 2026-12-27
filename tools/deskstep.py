"""A desk that is filmed by stepping its own clock (docs/desk-clock.md). Everything on it moves, and no frame is lost.

    with SteppedDesk("film", cols=160, rows=50, seed=7) as d:
        w = d.do("open_garden", x=2, y=2)
        d.do("glide", line="cascade", ms=800)
        for ch, ink, paper in d.frames(75):            # three seconds at 25 a second
            ...

    film(script, seconds, "out.mp4", cols=160, rows=50, cell=12)     # script(desk, frame) is called before each frame
    film(..., smooth=True)                               # windows that glide move by pixels, not by cells: for close shots
    film(..., words=True)                                # prints the words that a window or a sprite covers for a second or more

film() cuts the time into parts and films each on a desk of its own, all at once; the parts join because the same seed and
the same script give the same desk. A part first runs its desk up to where it starts, without drawing it.
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor
from multiprocessing import get_context
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "tests" / "resident")]
from cells_paint import Painter, read_cells, read_deep, read_layers  # noqa: E402
from resident_lib import Desk  # noqa: E402

BINARY = os.environ.get("WWDOS_BIN", str(HERE.parent / "build" / "app" / "wwdos"))


class SteppedDesk:
    def __init__(self, name="film", binary=BINARY, cols=160, rows=50, fps=25, seed=1, wall="2026-12-26T12:00", theme=("dark", "ega"),
                 texture=" ", ground=(1, 0), env=None):
        self.ms = 1000 / fps
        self.n = 0
        self.deep = None
        self.dir = tempfile.mkdtemp(prefix=f"deskstep-{name}-", dir="/dev/shm" if os.path.isdir("/dev/shm") else None)
        self.desk = Desk(f"{name}{os.getpid()}", str(Path(binary).resolve()), cols=cols, rows=rows,
                         env={"WWDOS_SOUND_OUT": "null", "PATH": "/usr/bin:/bin", "WWDOS_RATE": "0", "WWDOS_SEED": str(seed), "WWDOS_WARM": "0", **(env or {})})
        self.desk.start()
        self.do("desk_clock", wall=wall)
        self.do("set_theme_mode", mode=theme[0])
        self.do("set_theme_variant", variant=theme[1])
        self.do("desktop_texture", char=texture)
        self.do("desktop_color", fg=ground[0], bg=ground[1])

    def do(self, cmd, **kv):
        """Runs a command. A dict when the answer is one, else its text. Raises when the desk refuses."""
        r = self.desk.ipc(cmd, **kv)
        if r.startswith("err") or r.startswith('{"error"'):
            raise RuntimeError(f"{cmd} {kv}: {r[:300]}")
        try:
            return json.loads(r)
        except ValueError:
            return r

    def step(self, look=True):
        """One frame on. Its cells (ch, ink, paper), or nothing when look is false."""
        self.n += 1
        ms = round(self.n * self.ms) - round((self.n - 1) * self.ms)
        if not look:
            self.do("desk_step", ms=ms)
            return None
        self.do("desk_step", ms=ms, file=f"{self.dir}/f")
        self.deep = read_deep(f"{self.dir}/f")      # ink, paper and colours of 256, when a window shows more than the sixteen
        return read_cells(f"{self.dir}/f")

    def layers(self):
        """What the desk shows now, for Painter.layers: windows on their way stand between the cells."""
        said = self.do("desk_layers", file=f"{self.dir}/l")
        return read_layers(f"{self.dir}/l", said)

    def covered(self):
        """[(window id, [words])]: what is written in a window and has another window or a sprite over it."""
        found = [f for kind in ("overlap", "sprite_on_window") for f in self.do("look_layout", kind=kind, limit=200)["findings"]]
        return [(f["windows"][-1], f["hidden_words"]) for f in found if f.get("hidden_words")]

    def frames(self, n):
        for _ in range(n):
            yield self.step()

    def close(self):
        self.desk.stop()
        shutil.rmtree(self.dir, ignore_errors=True)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()


class Covered:
    """Words that stay covered: look() at each frame or every few gives [(window id, [words])] once, when they have been so for long seconds."""

    def __init__(self, long=1.0):
        self.long, self.since = long, {}

    def look(self, desk, second):
        now = {(i, w) for i, words in desk.covered() for w in words}
        self.since = {k: self.since.get(k, (second, False)) for k in sorted(now)}
        out = {}
        for k, (t, told) in self.since.items():
            if not told and second - t >= self.long - 1e-6:
                self.since[k] = t, True
                out.setdefault(k[0], []).append(k[1])
        return list(out.items())


def _part(job):
    script, first, last, out, cell, crf, smooth, words, kw = job
    paint, eye, fps = Painter(), Covered(), kw.get("fps", 25)
    with SteppedDesk(f"p{first}", **kw) as d:
        ff = None
        for f in range(last):
            script(d, f)
            got = d.step(look=f >= first)
            if words and f >= first - fps:         # a second early, so what is covered across a cut is seen; another part says what ended before it
                for i, some in eye.look(d, f / fps):
                    if f >= first:
                        print(f"{f / fps:7.2f} s  {i} covered for a second: {' '.join(some)}", flush=True)
            if got is None:
                continue
            if ff is None:
                h, w = got[0].shape
                ff = subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "yuv420p", "-s", f"{w * cell}x{h * cell * 2}",
                                       "-r", str(kw.get("fps", 25)), "-colorspace", "bt709", "-color_range", "tv", "-i", "-", "-c:v", "libx264",
                                       "-preset", "veryfast", "-crf", str(crf), "-threads", "1", "-pix_fmt", "yuv420p", "-colorspace", "bt709",
                                       "-color_primaries", "bt709", "-color_trc", "bt709", out], stdin=subprocess.PIPE)
            ff.stdin.write(paint.deep(got[0], *d.deep, cell=cell, yuv=True) if d.deep else paint.layers(d.layers(), cell=cell) if smooth else paint.yuv(*got, cell=cell))
        ff.stdin.close()
        if ff.wait():
            raise RuntimeError(f"ffmpeg failed on {out}")
    return out


def film(script, seconds, out, cell=12, desks=None, crf=17, sound=None, smooth=False, words=False, start=0, **kw):
    """script must be a function at the top of a module. sound: a file laid under the picture. start: seconds to leave out."""
    skip = round(start * kw.get("fps", 25))
    total = round(seconds * kw.get("fps", 25)) - skip
    desks = max(1, min(desks or os.cpu_count() or 1, total))
    tmp = tempfile.mkdtemp(prefix="deskfilm-")
    cuts = [skip + total * i // desks for i in range(desks + 1)]
    jobs = [(script, a, b, f"{tmp}/{i:03d}.mp4", cell, crf, smooth, words, kw) for i, (a, b) in enumerate(zip(cuts, cuts[1:]))]
    try:
        with ProcessPoolExecutor(desks, mp_context=get_context("fork")) as pool:
            parts = list(pool.map(_part, jobs))
        Path(f"{tmp}/list").write_text("".join(f"file '{p}'\n" for p in parts))
        cmd = ["ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", f"{tmp}/list"]
        if sound:
            cmd += ["-i", sound, "-map", "0:v", "-map", "1:a", "-c:a", "aac", "-b:a", "256k", "-shortest"]
        subprocess.run([*cmd, "-c:v", "copy", "-movflags", "+faststart", out], check=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if sound:
        from film_check import your_checks
        if your_checks(out):
            sys.exit(f"{out} is made, and it is not right yet: see above")
    return out
