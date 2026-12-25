#!/usr/bin/env python3
"""Films a picture made of cells and windows on the real desktop.

A film is one function of time that returns what the desk shows:

    def scene(t):
        cells = Cells()
        cells.text(10, 5, "hello", fg=14)
        windows = {"letter": (4, 2, 40, 12, "Letter", "blue", 15)}      # x, y, w, h, title, colour, ink
        return cells, windows, 0, "  the status line"                   # 0 is the desktop colour

    preview(scene, [0, 2.5, 9], "look.cast")     # no desk needed; stills with tools/cast_to_video.py --stills
    play(scene, 30, "film.cast", binary="build/app/wwdos")

- Cells of one colour pair go to the desk as one see-through sprite, so two marks never fight for a cell.
- Windows are real ones, moved, named and coloured by command. Every window must be in every frame: put it at x=90 to
  hide it. Its size is fixed by scene(0). cells.front = "letter" makes one the active window.
- play() films in real time, so a scene must take less than one frame (40 ms) to work out. It returns the late frames.
- Colours are the 16 EGA numbers. The picture is 80 x 48; row 0 is under the menu bar.

    uv run tools/deskfilm.py film.cast --binary build/app/wwdos      # films a short example
"""
import argparse
import base64
import json
import math
import os
import sys
import tempfile
import time
import urllib.parse
from pathlib import Path

W, H, FPS = 80, 48, 25
NBSP = "\u00a0"
EGA = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
       (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85),
       (255, 255, 255)]
WINDOW_COLOURS = {"blue": 1, "green": 2, "cyan": 3, "red": 4, "magenta": 5, "brown": 6}
BATCH = 120


class Cells:
    """The marks of one frame: (x, y) -> (character, ink, ground). Ground None shows what is behind."""

    def __init__(self):
        self.c = {}
        self.front = None       # the name of the window that is active, if the film changes it

    def put(self, x, y, ch, fg, bg=None):
        """With no ground given, the mark keeps the ground already there."""
        if 0 <= x < W and 0 <= y < H:
            if bg is None:
                bg = self.c.get((x, y), (0, 0, None))[2]
            self.c[x, y] = (ch, fg, bg)

    def text(self, x, y, txt, fg=15, bg=None, blanks=False):
        """txt may hold lines. Spaces are see-through unless blanks is set."""
        x, y = int(round(x)), int(round(y))
        for j, line in enumerate(txt.split("\n")):
            for i, ch in enumerate(line):
                if ch != " " or blanks:
                    self.put(x + i, y + j, ch, fg, bg)

    def solid(self, x, y, txt, fg, bg):
        """Like text, but spaces between the first and last mark of a line are filled."""
        x, y = int(round(x)), int(round(y))
        for j, line in enumerate(txt.split("\n")):
            line = line.rstrip(" ")
            for i in range(len(line) - len(line.lstrip(" ")), len(line)):
                self.put(x + i, y + j, line[i], fg, bg)

    def rect(self, x, y, w, h, bg):
        for j in range(h):
            for i in range(w):
                self.put(int(x) + i, int(y) + j, " ", 0, bg)

    def sprites(self):
        """name -> (text, x, y, ink, ground), one for each colour pair."""
        groups = {}
        for (x, y), (ch, fg, bg) in self.c.items():
            if ch == " ":
                if bg is None:
                    continue
                ch, fg = NBSP, 15 if bg != 15 else 0
            groups.setdefault((fg, bg), {})[x, y] = ch
        out = {}
        for (fg, bg), marks in groups.items():
            x0, y0 = min(x for x, _ in marks), min(y for _, y in marks)
            rows = [[" "] * W for _ in range(max(y for _, y in marks) - y0 + 1)]
            for (x, y), ch in marks.items():
                rows[y - y0][x - x0] = ch
            txt = "\n".join("".join(r).rstrip(" ") for r in rows)
            out["film_%d_%s" % (fg, "none" if bg is None else bg)] = (txt, x0, y0, fg, bg)
        return out


def quote(value):
    return urllib.parse.quote(str(value), safe="")


class _Player:
    """Sends a scene to a running desk, only what changed since the last frame."""

    def __init__(self, desk, scene, blank):
        self.desk, self.scene = desk, scene
        self.ids, self.windows, self.shown = {}, {}, {}
        self.ground = self.status = self.front = None
        for name, (x, y, w, h, *_) in scene(0)[1].items():
            before = self._window_ids()
            desk.ipc("create_window", type="text_view", path=blank, x=x, y=y, w=w, h=h)
            self.ids[name] = (self._window_ids() - before).pop()
            desk.ipc("window_shadow", id=self.ids[name], on=0)

    def _window_ids(self):
        return {w["id"] for w in self.desk.j("get_state")["windows"]}

    def show(self, t):
        cells, windows, ground, status = self.scene(t)
        lines = []
        if ground != self.ground:
            lines.append(f"desktop_color fg={ground} bg={ground}")
        if status != self.status:
            lines.append(f"chrome_set part=status text={quote(status)}")
        self.ground, self.status = ground, status
        for name, (x, y, w, h, title, colour, ink) in windows.items():
            old, wid = self.windows.get(name), self.ids[name]
            if old is None or old[5:] != (colour, ink):
                lines.append(f"window_colour id={wid} colour={colour} ink={ink}")
            if old is None or old[4] != title:
                lines.append(f"window_title id={wid} title={quote(title)}")
            if old is None or old[:2] != (x, y):
                lines.append(f"move_window id={wid} x={x} y={y}")
            self.windows[name] = (x, y, w, h, title, colour, ink)
        if cells.front != self.front:
            lines.append(f"focus_window id={self.ids[cells.front]}")
            self.front = cells.front
        sprites = cells.sprites()
        for name in [n for n in self.shown if n not in sprites]:
            lines.append(f"sprite_clear name={name}")
            del self.shown[name]
        for name, sprite in sprites.items():
            old = self.shown.get(name)
            if old == sprite:
                continue
            txt, x, y, fg, bg = sprite
            line = f"sprite name={name} x={x} y={y}"
            if old is None or old[0] != txt:
                line += f" win= air=2 fg={fg} bg={-1 if bg is None else bg} text={quote(txt)}"
            lines.append(line)
            self.shown[name] = sprite
        for i in range(0, len(lines), BATCH):
            batch = "\n".join("cmd:" + line for line in lines[i:i + BATCH])
            answer = self.desk.ipc("batch", lines="base64:" + base64.b64encode(batch.encode()).decode())
            if "error" in answer or "err " in answer:
                raise RuntimeError(f"at {t:.2f} s the desk answered: {answer[:300]}")


def play(scene, seconds, out, binary, name="deskfilm"):
    """Plays the scene on a private desk, films it to the cast `out` and returns the number of late frames."""
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests" / "resident"))
    from resident_lib import Desk

    path = ":".join(p for p in os.environ["PATH"].split(":") if not os.path.exists(os.path.join(p, "claude")))
    late = 0
    with tempfile.TemporaryDirectory() as tmp:
        blank = os.path.join(tmp, "blank.txt")
        Path(blank).write_text("\n")
        desk = Desk(name, str(Path(binary).resolve()), cols=W, rows=H + 2, env={"PATH": path, "WWDOS_SOUND_OUT": "null"})
        desk.start()
        try:
            desk.ipc("set_theme_mode", mode="dark")
            desk.ipc("set_theme_variant", variant="ega")
            desk.ipc("desktop_texture", char=" ")
            player = _Player(desk, scene, blank)
            player.show(0)
            time.sleep(.5)
            desk.ipc("desk_record", action="start", file=str(Path(out).resolve()), fps=FPS)
            start, i = time.time(), 0
            while i / FPS < seconds:
                player.show(i / FPS)
                i += 1
                wait = start + i / FPS - time.time()
                if wait > 0:
                    time.sleep(wait)
                else:
                    late += 1
                    i = max(i, int((time.time() - start) * FPS))
            desk.ipc("desk_record", action="stop")
        finally:
            desk.stop()
    return late


def preview(scene, times, out):
    """Writes the frames at `times` as a cast, without a desk. Window frames are only sketched."""
    with open(out, "w") as f:
        f.write(json.dumps({"version": 2, "width": W, "height": H + 2}) + "\n")
        for t in times:
            cells, windows, ground, status = scene(t)
            text = ""
            for row in range(H + 2):
                text += "\x1b[%d;1H" % (row + 1)
                last = None
                for x in range(W):
                    ch, fg, bg = _preview_cell(cells, windows, ground, status, x, row)
                    if (fg, bg) != last:
                        last = (fg, bg)
                        text += "\x1b[0;38;2;%d;%d;%d;48;2;%d;%d;%dm" % (EGA[fg] + EGA[bg])
                    text += ch
            f.write(json.dumps([float(t), "o", text]) + "\n")
        f.write(json.dumps([times[-1] + 1, "o", ""]) + "\n")


def _preview_cell(cells, windows, ground, status, x, row):
    if row in (0, H + 1):
        return (status.ljust(W)[x] if row else " "), 0, 7
    y = row - 1
    mark = cells.c.get((x, y))
    if mark and mark[2] is not None:
        return mark
    ch, fg, bg = " ", 15, ground
    for wx, wy, w, h, _, colour, ink in windows.values():
        if wx <= x < wx + w and wy <= y < wy + h:
            bg = WINDOW_COLOURS.get(colour, 0)
            edge = y in (wy, wy + h - 1) or x in (wx, wx + w - 1)
            ch, fg = ("░", ink) if edge else (" ", 15)
    return (mark[0], mark[1], bg) if mark else (ch, fg, bg)


def example(t):
    cells = Cells()
    cells.text(10 + 40 * (.5 + .5 * math.sin(t)), 20, " ___\n(o o)\n /|\\", fg=14)
    return cells, {"sea": (4, 26, 72, 12, "The sea", "blue", 15)}, 0, "  deskfilm example"


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description="Films a short example on the real desktop.")
    ap.add_argument("out")
    ap.add_argument("--binary", default="build/app/wwdos")
    ap.add_argument("--seconds", type=float, default=4)
    a = ap.parse_args()
    print("late frames:", play(example, a.seconds, a.out, a.binary))
