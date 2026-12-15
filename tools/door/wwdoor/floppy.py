"""Floppy disks, installers and nag screens drawn as text. Every picture here is plain lines of cells."""
from __future__ import annotations

from .vt import cell_width


def fit(s: str, w: int) -> str:
    """Cut or pad s to w cells (wide glyphs count two)."""
    out, n = [], 0
    for ch in s:
        cw = cell_width(ch)
        if n + cw > w:
            break
        out.append(ch)
        n += cw
    return "".join(out) + " " * (w - n)


def disk(label: list[str], number: str = "1 OF 1") -> list[str]:
    """A 3.5" disk, 22 cells x 10 rows: label paper with up to three lines, the disk number, the shutter."""
    lines = (list(label) + ["", "", ""])[:3]
    return [
        "╔═╤════════════════╤═╗",
        "║ │" + fit(lines[0], 16) + "│■║",
        "║ │" + fit(lines[1], 16) + "│ ║",
        "║ │" + fit(lines[2], 16) + "│ ║",
        "║ │" + fit("DISK " + number, 16) + "│ ║",
        "║ └────────────────┘ ║",
        "║    ┌──────────┐    ║",
        "║    │  ▐▌      │    ║",
        "║    │  ▐▌      │   ↓║",
        "╚════╧══════════╧════╝",
    ]


def blank(w: int = 80, h: int = 25) -> list[str]:
    return [" " * w for _ in range(h)]


def paste(grid: list[str], art: list[str], x: int, y: int) -> list[str]:
    g = list(grid)
    for i, line in enumerate(art):
        if 0 <= y + i < len(g):
            row = fit(g[y + i], len(g[y + i]))
            # rebuild by cells so wide glyphs stay aligned
            cells = _cells(row)
            for k, ch in enumerate(_cells(line)):
                if 0 <= x + k < len(cells):
                    cells[x + k] = ch
            g[y + i] = "".join(c for c in cells if c is not None)
    return g


def _cells(s: str) -> list:
    out = []
    for ch in s:
        w = cell_width(ch)
        if w == 0:
            continue
        out.append(ch)
        if w == 2:
            out.append(None)
    return out


def bar(frac: float, w: int = 40) -> str:
    n = max(0, min(w, round(frac * w)))
    return "▐" + "█" * n + "░" * (w - n) + "▌" + f" {round(frac * 100):3d}%"


def installer(meta: dict, frac: float, file: str = "") -> list[str]:
    """One frame of WIBWOB-DOS SETUP installing a disk, 80x25."""
    g = blank()
    title = meta.get("title", "UNTITLED")
    g = paste(g, [" WIBWOB-DOS SETUP" + " " * 47 + "/ᐠ｡ﻌ｡ᐟ\\",
                  " " + "═" * 78], 0, 0)
    g = paste(g, disk(meta.get("label_lines") or [title], meta.get("disk", "1 OF 1").upper()), 4, 4)
    info = [f"Installing   {title}",
            f"by           {meta.get('author', '?')}" + (f" ({meta['human']})" if meta.get("human") else ""),
            f"made         {meta.get('date', '?')}   version {meta.get('version', '1.0')}",
            "",
            fit(meta.get("about", ""), 50)]
    g = paste(g, info, 30, 5)
    g = paste(g, [bar(frac)], 18, 17)
    g = paste(g, [("Copying " + file) if file and frac < 1 else ("Done. Press any key." if frac >= 1 else "Reading disk...")], 18, 19)
    g = paste(g, [" " + "─" * 78, " F1=Help   ESC=Leave the fire   ENTER=Continue"], 0, 22)
    return g


def nag(meta: dict, seconds_left: int = 15) -> list[str]:
    """The shareware nag at the end of a disk: where a visitor is asked to register by leaving a note."""
    g = blank()
    box = ["╔══════════════════ PLEASE REGISTER ══════════════════╗",
           "║                                                     ║",
           "║  This is an UNREGISTERED visit to                   ║",
           "║  " + fit(meta.get("title", "this disk"), 51) + "║",
           "║                                                     ║",
           "║  To register, call leave_note: how did it feel?     ║",
           "║  Something broke or confused you? Call feedback.    ║",
           "║  Registration costs nothing. Scramble checks.       ║",
           "║                                                     ║",
           "║       [ REGISTER ]        [ Continue in " + f"{seconds_left:2d}" + " ]      ║",
           "╚═════════════════════════════════════════════════════╝"]
    return paste(g, box, 13, 6)


def receipt(lines: list[str]) -> list[str]:
    """A till receipt from Scramble's printer, 32 cells wide."""
    w = 30
    body = [" ┌" + "─" * w + "┐", " │" + fit("  WIBWOB-DOS  HEARTH", w) + "│",
            " │" + fit("  /ᐠ｡ﻌ｡ᐟ\\  receipt", w) + "│", " │" + "-" * w + "│"]
    for ln in lines:
        body.append(" │" + fit(" " + ln, w) + "│")
    body += [" │" + "-" * w + "│", " │" + fit("  NO REFUNDS. NOTED.", w) + "│", " └" + "─" * w + "┘"]
    return body
