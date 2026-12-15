"""A small terminal screen for asciicast v2 files.

Understands only what text films and desk captures use: cursor position (CSI r;c H / f), colours (CSI ... m,
16-colour and 24-bit), clear screen (CSI 2J), clear line (CSI K), cursor show/hide and plain text. Every other
escape sequence is dropped, which is also how a guest's cast is cleaned before anyone else sees it.

A cell whose glyph has the same colour as its background is invisible on screen, so text() shows a space there.
"""
from __future__ import annotations

import gzip
import json
import re
import unicodedata
from dataclasses import dataclass, field
from pathlib import Path

CSI_RE = re.compile(r"\x1b\[([0-9;?]*)([A-Za-z@])")
ANY_ESC_RE = re.compile(r"\x1b(\[[0-9;?]*[A-Za-z@]|\][^\x07\x1b]*(\x07|\x1b\\)|[PX^_][^\x1b]*\x1b\\|.)", re.S)
ALLOWED_FINALS = set("HfmJKl h".replace(" ", ""))

BIOS16 = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0),
          (170, 170, 170), (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85),
          (255, 85, 255), (255, 255, 85), (255, 255, 255)]
ANSI_TO_BIOS = [0, 4, 2, 6, 1, 5, 3, 7]


def cell_width(ch: str) -> int:
    if unicodedata.combining(ch):
        return 0
    return 2 if unicodedata.east_asian_width(ch) in ("W", "F") else 1


@dataclass
class Screen:
    width: int
    height: int
    rows: list = field(default_factory=list)
    fg: tuple = (170, 170, 170)
    bg: tuple = (0, 0, 0)
    x: int = 0
    y: int = 0

    def __post_init__(self):
        self.clear()

    def clear(self):
        self.rows = [[(" ", (170, 170, 170), (0, 0, 0)) for _ in range(self.width)] for _ in range(self.height)]

    def put(self, ch: str):
        if ch == "\n":
            self.y = min(self.height - 1, self.y + 1)
            return
        if ch == "\r":
            self.x = 0
            return
        if ch < " " or ch == "\x7f":
            return
        w = cell_width(ch)
        if w == 0:
            return
        if 0 <= self.y < self.height and 0 <= self.x < self.width:
            self.rows[self.y][self.x] = (ch, self.fg, self.bg)
            if w == 2 and self.x + 1 < self.width:
                self.rows[self.y][self.x + 1] = ("", self.fg, self.bg)
        self.x += w

    def sgr(self, params: str):
        ps = [int(p) if p.isdigit() else 0 for p in params.split(";")] if params else [0]
        i = 0
        while i < len(ps):
            p = ps[i]
            if p == 0:
                self.fg, self.bg = (170, 170, 170), (0, 0, 0)
            elif p in (38, 48) and i + 1 < len(ps):
                if ps[i + 1] == 2 and i + 4 < len(ps):
                    rgb = tuple(max(0, min(255, v)) for v in ps[i + 2:i + 5])
                    i += 4
                elif ps[i + 1] == 5 and i + 2 < len(ps):
                    n = ps[i + 2]
                    rgb = BIOS16[n] if n < 16 else (170, 170, 170)
                    i += 2
                else:
                    rgb = (170, 170, 170)
                if p == 38:
                    self.fg = rgb
                else:
                    self.bg = rgb
            elif 30 <= p <= 37:
                self.fg = BIOS16[ANSI_TO_BIOS[p - 30]]
            elif 90 <= p <= 97:
                self.fg = BIOS16[ANSI_TO_BIOS[p - 90] + 8]
            elif 40 <= p <= 47:
                self.bg = BIOS16[ANSI_TO_BIOS[p - 40]]
            elif 100 <= p <= 107:
                self.bg = BIOS16[ANSI_TO_BIOS[p - 100] + 8]
            elif p == 39:
                self.fg = (170, 170, 170)
            elif p == 49:
                self.bg = (0, 0, 0)
            i += 1

    def feed(self, data: str):
        pos = 0
        for m in ANY_ESC_RE.finditer(data):
            for ch in data[pos:m.start()]:
                self.put(ch)
            pos = m.end()
            seq = m.group(0)
            c = CSI_RE.fullmatch(seq)
            if not c:
                continue
            params, final = c.groups()
            if final in "Hf":
                parts = (params.split(";") + ["", ""])[:2]
                r = int(parts[0]) if parts[0].isdigit() else 1
                col = int(parts[1]) if parts[1].isdigit() else 1
                self.y, self.x = max(0, min(self.height - 1, r - 1)), max(0, min(self.width - 1, col - 1))
            elif final == "m":
                self.sgr(params)
            elif final == "J" and params in ("2", "3"):
                self.clear()
            elif final == "K":
                for xx in range(self.x, self.width):
                    self.rows[self.y][xx] = (" ", self.fg, self.bg)
        for ch in data[pos:]:
            self.put(ch)

    def text(self) -> list[str]:
        out = []
        for row in self.rows:
            s = []
            for ch, fg, bg in row:
                if ch == "":
                    continue
                s.append(" " if fg == bg and ch not in " " else ch)
            out.append("".join(s).rstrip())
        return out


def clean(data: str) -> str:
    """Keep only cursor moves, colours, clears and text: the escapes a guest's cast may carry."""
    def keep(m):
        c = CSI_RE.fullmatch(m.group(0))
        if c and c.group(2) in ALLOWED_FINALS:
            return m.group(0)
        return ""
    out = ANY_ESC_RE.sub(keep, data)
    return "".join(ch for ch in out if ch >= " " or ch in "\n\r\x1b")


def read_cast(path: Path):
    """Header and events of an asciicast v2 file (plain or .gz)."""
    raw = gzip.open(path, "rt", encoding="utf-8") if str(path).lower().endswith(".gz") else open(path, encoding="utf-8")
    with raw as f:
        header = json.loads(f.readline())
        events = []
        for line in f:
            line = line.strip()
            if not line:
                continue
            ev = json.loads(line)
            if isinstance(ev, list) and len(ev) >= 3 and ev[1] == "o":
                events.append((float(ev[0]), str(ev[2])))
    return header, events


@dataclass
class Film:
    """A cast held as text frames, one per distinct moment, for playback at any time t."""
    width: int
    height: int
    duration: float
    times: list
    frames: list  # list[list[str]]

    @classmethod
    def load(cls, path: Path, step: float = 0.5) -> "Film":
        header, events = read_cast(path)
        w, h = int(header.get("width", 80)), int(header.get("height", 25))
        scr = Screen(w, h)
        times, frames = [], []
        next_t = 0.0
        for t, data in events:
            if t >= next_t and frames:
                pass
            scr.feed(data)
            if not times or t - times[-1] >= step:
                times.append(t)
                frames.append(scr.text())
            else:
                frames[-1] = scr.text()
        duration = events[-1][0] if events else 0.0
        return cls(w, h, duration, times or [0.0], frames or [[""] * h])

    def at(self, t: float) -> list[str]:
        i = 0
        for k, tt in enumerate(self.times):
            if tt <= t:
                i = k
            else:
                break
        return self.frames[i]
