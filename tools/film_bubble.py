"""Words in a film that can be read on a phone: a speech bubble with letters three cells wide and five high, or twice that.

    say(desk, "wib", "Is it raining?", x=40, y=30)       # the tail's tip is at 40, 30; the bubble stands over it
    say(desk, "wob", "Only here.", x=30, y=12, side="right")      # beside it: also left and below
    say(desk, "wob", "Only here.", x=30, y=None)                  # where it covers the least of what is seen now
    hush(desk, "wib")

The letters are Pillow's own small bitmap font drawn in quarter blocks (big=1) or whole cells (big=2), so the desk shows
them as it shows any text. At 80 columns a line of big=1 holds 23 letters and one of big=2 holds 11. The bubble is a sprite: over every
window, solid, and it is taken away by hush().

Those letters are one plain face. face= sets the words in any FIGlet face instead, by its name or as a .flf or .tlf file:
    say(desk, "wib", "Is it raining?", x=40, y=30, face="calvin_s")
    desk.do("sprite", name="title", x=4, y=4, text="\\n".join(words("he is tall", "larry3d")))
"""
import functools
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from cells_paint import read_cells
from deskstep import allowed

QUARTERS = " ▘▝▀▖▌▞▛▗▚▐▜▄▙▟█"          # by bits: top left 1, top right 2, bottom left 4, bottom right 8
SIDES = "above", "below", "left", "right"
WIDE, HIGH, TOP = 6, 10, 2                # a letter's pixels, and the empty rows over it


def letters(text, big=1):
    """The rows of cells of one line of text."""
    odd = sorted({c for c in text if not 32 <= ord(c) < 127})
    if odd:
        raise ValueError(f"no big letter for {' '.join(odd)}")
    if text.upper().startswith(("C>", "C:\\", "A>", "A:\\")):
        raise ValueError("what is typed at a prompt is ordinary text, one character a cell: put it with land.put")
    if big not in (1, 2):
        raise ValueError("big is 1 or 2")
    im = Image.new("1", (WIDE * max(1, len(text)), HIGH))
    ImageDraw.Draw(im).text((0, -TOP), text, 1, font=ImageFont.load_default_imagefont())
    at = im.load()
    step = 2 // big
    bit = [(dx, dy, 1 << dx + 2 * dy) for dy in (0, 1) for dx in (0, 1)]
    return ["".join(QUARTERS[sum(b for dx, dy, b in bit if at[x + dx // big, y + dy // big])] for x in range(0, im.width, step)) for y in range(0, HIGH, step)]


@functools.cache
def figlet(face):
    """A FIGlet face, from pyfiglet by its name or from a file."""
    from pyfiglet import Figlet, FontNotFound
    allowed(face)
    name = str(Path(face).resolve().with_suffix("")) if str(face).endswith((".flf", ".tlf")) else face
    try:
        return Figlet(font=name, width=10000)
    except FontNotFound:
        raise ValueError(f"no FIGlet face {face}: python3 -m pyfiglet -l lists them, or give a .flf or .tlf file") from None


@functools.cache
def words(text, face):
    """One line of text in a FIGlet face: rows of equal length, as many for every text in that face."""
    f = figlet(face)
    odd = sorted({c for c in text if c != " " and not "".join(f.Font.chars.get(ord(c), "")).strip(" " + f.Font.hardBlank)})
    if odd:
        raise ValueError(f"{face} has no letter for {' '.join(odd)}")
    rows = f.renderText(text).split("\n")[:f.Font.height]
    rows += [""] * (f.Font.height - len(rows))
    wide = max(map(len, rows))
    return tuple(r.ljust(wide) for r in rows)


def fold(text, room, size=len):
    lines = [""]
    for word in text.split():
        if size(word) > room:
            raise ValueError(f'"{word}" is wider than the bubble may be ({room} {"letters" if size is len else "cells"})')
        if lines[-1] and size(lines[-1] + " " + word) > room:
            lines.append("")
        lines[-1] += (" " if lines[-1] else "") + word
    return lines


def bubble(text, big=1, room=None, cols=80, tail=0.25, side="above", down=0, face=None):
    """Its rows, and the column and row in them that its tail points from. room: letters a line. A space inside is a no-break space,
    so it covers what is under it. side: where it stands from the one who speaks: above, below, left or right.
    down: how many rows lower than its top the tail of one beside them is, as far as it goes. face: a FIGlet face for the words, in place of big."""
    if side not in SIDES:
        raise ValueError(f"side is {', '.join(SIDES)}, not {side}")
    wide, beside = 3 * big, side in ("left", "right")
    most = cols - 4 - 2 * beside
    if face:
        lines = fold(text, most, lambda s: most + 1 if room and len(s) > room else len(words(s, face)[0]))
        drawn = [words(line, face) for line in lines]
        used = [y for y in range(len(drawn[0])) if any(d[y].strip() for d in drawn)]      # the rows no line uses are left out
        drawn = [d[used[0]:used[-1] + 1] for d in drawn]
        w = max(len(d[0]) for d in drawn) + 2
    else:
        lines = fold(text, max(1, min(room or most // wide, most // wide)))
        drawn = [letters(line, big) for line in lines]
        w = max(map(len, lines)) * wide + 2
    rows = ["╭" + "─" * w + "╮"]
    for line in drawn:
        rows += ["│ " + r.ljust(w - 2) + " │" for r in line]
    rows += ["╰" + "─" * w + "╯"]
    solid = lambda some: [r.replace(" ", "\u00a0") for r in some]
    if beside:
        rows = solid(rows)
        first = 1 + max(0, min(down, len(rows) - 5))
        for k, (right, left) in enumerate((("──╯", "╰──"), ("╲\u00a0\u00a0", "\u00a0\u00a0╱"), (" ╲╮", "╭╱ ")), first):
            rows[k] = right + rows[k][1:] if side == "right" else rows[k][:-1] + left
        rows = [r if first <= k <= first + 2 else "  " + r if side == "right" else r + "  " for k, r in enumerate(rows)]
        return rows, 0 if side == "right" else len(rows[0]) - 1, first
    t = max(2, min(w - 1, round(w * tail)))
    if side == "above":
        rows[-1] = "╰" + "─" * (t - 1) + "╮ ╭" + "─" * (w - t - 2) + "╯"
        return solid(rows) + [" " * t + "│╱"], t, len(rows)
    rows[0] = "╭" + "─" * (t - 1) + "╯ ╰" + "─" * (w - t - 2) + "╮"
    return [" " * t + "│╲"] + solid(rows), t, 0


def free(desk, wide, high, left, rows=None):
    """The top row where so large a thing covers the fewest letters and drawings of what the desk shows now; the lowest of equals."""
    with tempfile.TemporaryDirectory() as tmp:
        desk.do("desk_frame", file=f"{tmp}/f")
        ch = read_cells(Path(tmp) / "f")[0]
    bar = desk.do("get_state").get("desk_row", 0)
    seen = ch[bar:bar + rows if rows else None]
    if high > len(seen):
        raise ValueError(f"the bubble is {high} rows high and the desk has {len(seen)}")
    floor = np.isin(seen, (0, 32, 0xA0, 0x2591)) | (seen == np.bincount(seen.ravel()).argmax())      # blanks, and a pattern all over
    letter = (seen >= 48) & (seen < 0x2000)
    cost = (~floor * (1 + 4 * letter))[:, max(0, left):left + wide].sum(axis=1)
    sums = [int(cost[t:t + high].sum()) for t in range(len(seen) - high + 1)]
    return max(t for t, s in enumerate(sums) if s == min(sums))


def say(desk, name, text, x, y, ink=0, paper=15, big=1, room=None, tail=0.25, cols=80, side="above", rows=None, face=None):
    """The bubble with the tip of its tail at x, y of the screen as the camera stands now; it stays on that place of the desk
    when the camera moves. One above or below is moved sideways to stay on the screen; one beside has only the room there is
    on that side, and stands higher when there is no room below. rows: how high the desk is, when it is not all of it.
    A bubble that would hang out of the desk is refused.
    y None: the bubble goes where it covers the least of what is seen at this moment."""
    space = cols if side not in ("left", "right") else cols - x if side == "right" else x + 1
    if rows is None:
        size = desk.do("get_canvas_size")
        rows = size["height"] - size["desk_row"]
    text_rows, dx, dy = bubble(text, big, room, space, tail, side, face=face)
    if y is not None and side in ("left", "right"):
        text_rows, dx, dy = bubble(text, big, room, space, tail, side, down=y - dy + len(text_rows) - rows, face=face)
    w = max(map(len, text_rows))
    if side in ("above", "below"):
        at = max(2, min(w - 3, x - max(0, min(cols - w, x - dx))))         # the tail's column, once the bubble is where it fits
        text_rows, dx, dy = bubble(text, big, room, space, (at + .001) / (w - 2), side, face=face)
    left = x - dx
    if side in ("above", "below"):
        left = max(0, min(cols - w, left))         # the outermost two columns are the bubble's corners
    top = free(desk, w, len(text_rows), left, rows) if y is None else y - dy
    if top < 0 or rows and top + len(text_rows) > rows:
        raise ValueError(f"the bubble of {name} is {len(text_rows)} rows high and does not fit {side} row {y}")
    pan = desk.do("pan_state")                     # a sprite's place is on the desk, not on the screen
    desk.do("sprite", name=f"say-{name}", x=left + pan["x"], y=top + pan["y"], win="", air=2, front=1, fg=ink, bg=paper, text="\n".join(text_rows))


def hush(desk, name):
    desk.do("sprite_clear", name=f"say-{name}")
