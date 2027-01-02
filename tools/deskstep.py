"""A desk that is filmed by stepping its own clock (docs/desk-clock.md). Everything on it moves, and no frame is lost.

    with SteppedDesk("film", cols=160, rows=50, seed=7) as d:
        w = d.do("open_garden", x=2, y=2)
        d.do("glide", line="cascade", ms=800)
        for ch, ink, paper in d.frames(75):            # three seconds at 25 a second
            ...

    film(script, seconds, "out.mp4", cols=160, rows=50, cell=12)     # script(desk, frame) is called before each frame
    film(..., smooth=True)                               # windows that glide move by pixels, not by cells: for close shots
    film(..., words=True)                                # prints the words that a window or a sprite covers for a second or more
    d.sound("out.wav", seconds=3)                        # what the desk itself sounded like; film() lays it under the picture
    SteppedDesk("film", apps="my-apps")                  # its own apps are there: my-apps/bee.app is open_app called=bee

film() cuts the time into parts and films each on a desk of its own, all at once; the parts join because the same seed and
the same script give the same desk. A part first runs its desk up to where it starts, without drawing it.
"""
import collections
import importlib.util
import json
import math
import os
import shutil
import subprocess
import sys
import tempfile
from types import SimpleNamespace
from concurrent.futures import ProcessPoolExecutor
from multiprocessing import get_context
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "tests" / "resident")]
from cells_paint import Painter, read_cells, read_deep, read_layers  # noqa: E402
from resident_lib import Desk  # noqa: E402

BINARY = os.environ.get("WWDOS_BIN", str(HERE.parent / "build" / "app" / "wwdos"))


def _faces():
    """figlet's own folder has about twenty faces; pyfiglet, which the film tools need anyway, brings over five hundred."""
    here = importlib.util.find_spec("pyfiglet")
    return {"FIGLET_FONTDIR": str(Path(here.origin).parent / "fonts")} if here else {}


def allowed(face):
    """WWDOS_FACES="slant,small": the only FIGlet faces a film may use, set by whoever has an opinion. Without it, every face there is."""
    only = os.environ.get("WWDOS_FACES")
    name = Path(str(face)).name.removesuffix(".flf").removesuffix(".tlf")
    if only and name not in only.split(","):
        raise ValueError(f"the face {name} is not one this film may use: {only.replace(',', ', ')}")
    return face


class SteppedDesk:
    def __init__(self, name="film", binary=BINARY, cols=160, rows=50, fps=25, seed=1, wall="2026-12-26T12:00", theme=("dark", "ega"),
                 texture=" ", ground=(1, 0), env=None, apps=None, caret=False):
        self.caret = caret                            # the blinking caret of the text that is being typed in belongs to the picture
        self.my = SimpleNamespace()                  # for whatever a film wants to keep from one frame to the next: d.my.n = 3
        self.ms = 1000 / fps
        self.n = 0
        self.deep = None
        self.used = collections.Counter()
        self.dir = tempfile.mkdtemp(prefix=f"deskstep-{name}-", dir="/dev/shm" if os.path.isdir("/dev/shm") else None)
        self.desk = Desk(f"{name}{os.getpid()}", str(Path(binary).resolve()), cols=cols, rows=rows,
                         env={"WWDOS_SOUND_OUT": "step", "WWDOS_TR808_AUDIO": "1", "PATH": self._path(), "WWDOS_RATE": "0", "WWDOS_SEED": str(seed), "WWDOS_WARM": "0", **_faces(), **(env or {})})
        self.desk.start()
        for a in sorted(Path(apps).glob("*.app")) if apps else ():
            (Path(self.desk.home) / "APPS").mkdir(exist_ok=True)
            shutil.copy(a, Path(self.desk.home) / "APPS")
        self.do("desk_clock", wall=wall)
        self.do("set_theme_mode", mode=theme[0])
        self.do("set_theme_variant", variant=theme[1])
        self.do("desktop_texture", char=texture)
        self.do("desktop_color", fg=ground[0], bg=ground[1])
        self.__dict__["_own"] = {*self.__dict__, *dir(type(self))}

    def __setattr__(self, name, value):
        if name in self.__dict__.get("_own", ()):
            raise AttributeError(f"d.{name} is the desk's own ({name} = {str(self.__dict__.get(name, 'one of its commands'))[:40]}). Keep yours in d.my.{name}")
        super().__setattr__(name, value)

    def _path(self):
        """The machine's own programs, and node for the voices when it is somewhere else (beside things a film must not find)."""
        node = shutil.which("node")
        if node:
            os.makedirs(f"{self.dir}/bin")
            os.symlink(os.path.realpath(node), f"{self.dir}/bin/node")
        return "/usr/bin:/bin" + (f":{self.dir}/bin" if node else "")

    def do(self, cmd, **kv):
        """Runs a command. A dict when the answer is one, else its text. Raises when the desk refuses."""
        if kv.get("font") and not str(kv["font"]).startswith("letters"):      # the desk's own two hands are not FIGlet
            allowed(kv["font"])
        r = self.desk.ipc(cmd, **kv)
        if r.startswith("err") or r.startswith('{"error"'):
            short = {k: v if len(str(v)) < 80 else str(v)[:77] + "..." for k, v in kv.items()}      # a song or an app is long, and what is wrong is short
            raise RuntimeError(f"{cmd}: {r[:600]}\n  asked with {short}")
        self.used[kv["name"] if cmd == "exec_command" and "name" in kv else cmd] += 1
        try:
            return json.loads(r)
        except ValueError:
            return r

    def step(self, look=True):
        """One frame on. Its cells (ch, ink, paper), or nothing when look is false."""
        self.__dict__["n"] += 1
        ms = round(self.n * self.ms) - round((self.n - 1) * self.ms)
        if not look:
            self.do("desk_step", ms=ms)
            return None
        self.do("desk_step", ms=ms, file=f"{self.dir}/f", **({"caret": 1} if self.caret else {}))
        self.__dict__["deep"] = read_deep(f"{self.dir}/f")      # ink, paper and colours of 256, when a window shows more than the sixteen
        return read_cells(f"{self.dir}/f")

    def sound(self, path, seconds=0):
        """Writes what the desk has sounded like since it opened, or only the last seconds. Says how loud: 0 is silence."""
        return self.do("sound", action="save", path=os.path.abspath(path), ms=round(seconds * 1000, 3))["peak"]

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


def between(layers):
    """[(left, top, right, foot)]: the cells touched by windows that stand between the cells, shadow and all. Empty when all are at rest."""
    return [(math.floor(a.x), math.floor(a.y), math.ceil(a.x + a.ch.shape[1]) + 2 * a.shadow, math.ceil(a.y + a.ch.shape[0]) + a.shadow)
            for a in layers if a.x % 1 or a.y % 1]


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
    script, first, last, out, cell, crf, smooth, words, whole, kw = job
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
            ff.stdin.write(paint.layers(d.layers(), cell=cell) if smooth else paint.deep(got[0], *d.deep, cell=cell, yuv=True) if d.deep else paint.yuv(*got, cell=cell))
        ff.stdin.close()
        if ff.wait():
            raise RuntimeError(f"ffmpeg failed on {out}")
        if whole:                                  # this desk has lived through all of it
            name, skip = whole
            loud = d.sound(name + ".wav", (last - skip) / fps)
            Path(name + ".json").write_text(json.dumps({"loud": loud, "used": {k: n for k, n in d.used.items() if k not in OWN}}))
    return out


OWN = {"desk_clock", "set_theme_mode", "set_theme_variant", "desktop_texture", "desktop_color", "desk_step", "desk_layers", "desk_frame", "sound", "look_layout", "chrome_set"}


def film(script, seconds, out, cell=12, desks=None, crf=17, sound=None, smooth=False, words=False, start=0, desk_sound=1., used=None, **kw):
    """script must be a function at the top of a module. sound: a file laid under the picture, with what the desk itself
    sounds like (desk_sound: how loud, 0 leaves it out). start: seconds to leave out. used: a file for the commands it used, counted."""
    skip = round(start * kw.get("fps", 25))
    total = round(seconds * kw.get("fps", 25)) - skip
    desks = max(1, min(desks or os.cpu_count() or 1, total))
    tmp = tempfile.mkdtemp(prefix="deskfilm-")
    cuts = [skip + total * i // desks for i in range(desks + 1)]
    jobs = [(script, a, b, f"{tmp}/{i:03d}.mp4", cell, crf, smooth, words, (f"{tmp}/desk", skip) if b == cuts[-1] else None, kw) for i, (a, b) in enumerate(zip(cuts, cuts[1:]))]
    try:
        with ProcessPoolExecutor(desks, mp_context=get_context("fork")) as pool:
            parts = list(pool.map(_part, jobs))
        Path(f"{tmp}/list").write_text("".join(f"file '{p}'\n" for p in parts))
        cmd = ["ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", f"{tmp}/list"]
        desk = json.loads(Path(f"{tmp}/desk.json").read_text())
        if used:
            Path(used).write_text(json.dumps(dict(sorted(desk["used"].items())), indent=0) + "\n")
        tracks = [(t, g) for t, g in ((sound, 1), (desk["loud"] and desk_sound and f"{tmp}/desk.wav", desk_sound)) if t]
        for t, _ in tracks:
            cmd += ["-i", str(t)]
        if tracks:
            each = "".join(f"[{i}:a]aresample=48000,aformat=channel_layouts=stereo,volume={g}[a{i}];" for i, (_, g) in enumerate(tracks, 1))
            both = "".join(f"[a{i}]" for i in range(1, len(tracks) + 1)) + f"amix=inputs={len(tracks)}:normalize=0" + (",alimiter=limit=0.95:level=0" if len(tracks) > 1 or desk_sound > 1 else "")
            cmd += ["-filter_complex", each + both + "[a]", "-map", "0:v", "-map", "[a]", "-c:a", "aac", "-b:a", "256k", "-shortest"]
        subprocess.run([*cmd, "-c:v", "copy", "-movflags", "+faststart", out], check=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    from film_check import calm, your_checks
    fine = calm(out)                       # some 3 s for a minute of film, so whoever makes it hears of flashing at once
    if tracks and your_checks(out) or not fine:
        sys.exit(f"{out} is made, and it is not right yet: see above")
    return out
