"""A real desk of any size, filmed one frame at a time.

    desk = WideDesk("film", "build/app/wwdos", cols=320, rows=90)          # 12 x 24 pixels a cell is 3840 x 2160
    desk.show({"room": Pane(10, 5, cells, "Room", "blue")}, front="room")  # real windows, made, moved and closed to match
    ch, ink, paper = desk.frame()                                         # what the desk shows now
    Painter().yuv(ch, ink, paper, cell=12)                                # tools/cells_paint.py

Nothing runs against the clock: a frame may take as long as it needs, so every frame is there. cells is (ch, ink, paper),
or (ch, ink, paper, colours) with colours a table of 256 times red, green, blue that ink and paper are numbers into.
When the desk shows more than the sixteen (a Land window, such cells), desk.deep holds that after frame():
    paint.deep(ch, *desk.deep, cell=12, yuv=True) if desk.deep else paint.yuv(ch, ink, paper, cell=12)

sprites is {name: (text, x, y, ink, paper)}; they are over everything, and spaces in them are clear (a no-break space is not).

A pane's x and y may have a fraction. The desk itself has only whole cells, so for a close shot paint the layers instead:
    Painter().layers(desk.layers(), cell=48)
"""
import base64
import json
import os
import shutil
import sys
from pathlib import Path
from typing import NamedTuple, Optional

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "tests" / "resident")]
import deskipc  # noqa: E402
from cells_paint import read_cells, read_deep, read_layers, write_cells  # noqa: E402
from resident_lib import Desk  # noqa: E402

BATCH = 100


class Pane(NamedTuple):
    x: float
    y: float
    cells: Optional[tuple]          # None: keep the picture it has
    title: str = ""
    colour: str = "blue"
    shadow: bool = False


class WideDesk:
    def __init__(self, name, binary, cols=320, rows=90, texture=" ", ground=(1, 0), env=None):
        self.dir = f"/dev/shm/widefilm-{name}"
        shutil.rmtree(self.dir, ignore_errors=True)
        os.makedirs(self.dir)
        self.desk = Desk(name, str(Path(binary).resolve()), cols=cols, rows=rows, env={"WWDOS_SOUND_OUT": "null", "PATH": "/usr/bin:/bin", **(env or {})})
        self.desk.start()
        for cmd, kv in (("set_theme_mode", {"mode": "dark"}), ("set_theme_variant", {"variant": "ega"}),
                        ("desktop_texture", {"char": texture}), ("desktop_color", {"fg": ground[0], "bg": ground[1]})):
            self.do(cmd, **kv)
        self.ids, self.was, self.order, self.sprites, self.n = {}, {}, [], {}, 0
        self.deep = None                           # ink, paper and colours of the last frame, when it shows more than the sixteen
        self.off = {}                              # window id: how far it stands from its cells

    def do(self, cmd, **kv):
        r = self.desk.ipc(cmd, **kv)
        if r.startswith("err"):
            raise RuntimeError(f"{cmd} {kv}: {r[:300]}")
        return r

    def _path(self, name):
        return f"{self.dir}/{name}.cells"

    def ground(self, cells):
        """what the bare desktop shows behind every window; its row 0 is the row under the menu bar"""
        write_cells(self._path("ground"), *cells)
        self.do("desk_cells", path=self._path("ground"))

    def show(self, panes, sprites=None, more=()):
        """panes from the back to the front. more: other commands of this frame, as (name, {arguments})."""
        lines = [deskipc.line(c, **kv) for c, kv in more]
        for name in [n for n in self.ids if n not in panes]:
            self.do("close_window", id=self.ids.pop(name))
            self.was.pop(name)
            self.order.remove(name)
        fresh = False
        off = {}
        for name, p in panes.items():
            off[name] = p.x - round(p.x), p.y - round(p.y)
            p = p._replace(x=round(p.x), y=round(p.y))
            old = self.was.get(name)
            if p.cells is not None:
                write_cells(self._path(name), *p.cells)
                fresh = True
                h, w = p.cells[0].shape
            else:
                w, h = old[1]
            if old is None:
                self.n += 1
                r = self.desk.j("open_cells", path=self._path(name), x=p.x, y=p.y, w=w + 2, h=h + 2, title=p.title or " ")
                self.ids[name] = r["id"]
                self.order.append(name)
                lines.append(deskipc.line("window_shadow", id=r["id"], on=int(p.shadow)))
            i = self.ids[name]
            if old is None or old[0].colour != p.colour:
                lines.append(deskipc.line("window_colour", id=i, colour=p.colour))
            if old and old[0].title != p.title:
                lines.append(deskipc.line("window_title", id=i, title=p.title))
            if old and old[1] != (w, h):
                lines.append(deskipc.line("resize_window", id=i, width=w + 2, height=h + 2))
            if old and (old[0].x, old[0].y) != (p.x, p.y) or old and old[1] != (w, h):
                lines.append(deskipc.line("move_window", id=i, x=p.x, y=p.y))
            self.was[name] = (p._replace(cells=None), (w, h))
        self.off = {self.ids[n]: d for n, d in off.items() if any(d)}
        want = list(panes)
        k = 0
        while k < len(want) and k < len(self.order) and want[k] == self.order[k]:
            k += 1
        for name in want[k:]:                      # raised in turn, so the last is in front
            lines.append(deskipc.line("focus_window", id=self.ids[name]))
        self.order = want
        sprites = sprites or {}
        for name in [n for n in self.sprites if n not in sprites]:
            lines.append(deskipc.line("sprite_clear", name=name))
            del self.sprites[name]
        for name, s in sprites.items():
            if self.sprites.get(name) != s:
                txt, x, y, ink, paper = s
                lines.append(deskipc.line("sprite", name=name, x=x, y=y, win="", air=2, fg=ink, bg=-1 if paper is None else paper, text=txt))
                self.sprites[name] = s
        if fresh:
            lines.append("cmd:cells_show")
        for i in range(0, len(lines), BATCH):
            batch = "\n".join(lines[i:i + BATCH])
            r = self.desk.ipc("batch", lines="base64:" + base64.b64encode(batch.encode()).decode())
            if "err " in r or '"error' in r:
                raise RuntimeError(r[:400])

    def frame(self):
        self.do("desk_frame", file=f"{self.dir}/desk")
        self.deep = read_deep(f"{self.dir}/desk")
        return read_cells(f"{self.dir}/desk")

    def layers(self):
        """What the desk shows now, for Painter.layers, with each pane where it was put, fraction and all."""
        if not self.off:
            return read_layers(self._path("layers"), self._layers(","))
        return read_layers(self._path("layers"), self._layers(",".join(self.off)), self.off)

    def _layers(self, of):
        return json.loads(self.do("desk_layers", file=self._path("layers"), of=of))

    def close(self):
        self.desk.stop()
        shutil.rmtree(self.dir, ignore_errors=True)
