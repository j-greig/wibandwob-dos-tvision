"""Words in a film that can be read on a phone: a speech bubble with letters three cells wide, or six.

    say(desk, "wib", "Is it raining?", x=40, y=30)       # the tail's tip is at 40, 30; the bubble stands over it
    hush(desk, "wib")

The letters are Pillow's own small bitmap font drawn in quarter blocks (big=1) or half blocks (big=2), so the desk shows
them as it shows any text. At 80 columns a line of big=1 holds 23 letters and one of big=2 holds 11. The bubble is a sprite: over every
window, solid, and it is taken away by hush().
"""
from PIL import Image, ImageDraw, ImageFont

QUARTERS = " ▘▝▀▖▌▞▛▗▚▐▜▄▙▟█"          # by bits: top left 1, top right 2, bottom left 4, bottom right 8
WIDE, HIGH, TOP = 6, 10, 2                # a letter's pixels, and the empty rows over it


def letters(text, big=1):
    """The rows of cells of one line of text."""
    odd = sorted({c for c in text if not 32 <= ord(c) < 127})
    if odd:
        raise ValueError(f"no big letter for {' '.join(odd)}")
    if big not in (1, 2):
        raise ValueError("big is 1 or 2")
    im = Image.new("1", (WIDE * max(1, len(text)), HIGH))
    ImageDraw.Draw(im).text((0, -TOP), text, 1, font=ImageFont.load_default_imagefont())
    at = im.load()
    step = 2 // big
    bit = [(dx, dy, 1 << dx + 2 * dy) for dy in (0, 1) for dx in (0, 1)]
    return ["".join(QUARTERS[sum(b for dx, dy, b in bit if at[x + dx // big, y + dy])] for x in range(0, im.width, step)) for y in range(0, HIGH, 2)]


def fold(text, room):
    lines = [""]
    for word in text.split():
        if len(word) > room:
            raise ValueError(f'"{word}" is wider than the bubble may be ({room} letters)')
        if lines[-1] and len(lines[-1]) + 1 + len(word) > room:
            lines.append("")
        lines[-1] += (" " if lines[-1] else "") + word
    return lines


def bubble(text, big=1, room=None, cols=80, tail=0.25):
    """Its rows, and the column of its tail. room: letters a line. A space inside is a no-break space, so it covers what is under it."""
    wide = 3 * big
    most = (cols - 4) // wide
    lines = fold(text, min(room or most, most))
    w = max(map(len, lines)) * wide + 2
    rows = ["╭" + "─" * w + "╮"]
    for line in lines:
        rows += ["│ " + r.ljust(w - 2) + " │" for r in letters(line, big)]
    t = max(2, min(w - 1, round(w * tail)))
    rows += ["╰" + "─" * (t - 1) + "╮ ╭" + "─" * (w - t - 2) + "╯"]
    rows = [r.replace(" ", "\u00a0") for r in rows] + [" " * t + "│╱"]
    return rows, t


def say(desk, name, text, x, y, ink=0, paper=15, big=1, room=None, tail=0.25, cols=80):
    """The bubble with the tip of its tail at x, y, moved sideways to stay on the desk."""
    rows, t = bubble(text, big, room, cols, tail)
    w = len(rows[0])
    left, top = max(0, min(cols - w, x - t)), y - len(rows) + 1
    if top < 0:
        raise ValueError(f"the bubble of {name} is {len(rows)} rows high and starts {-top} above the desk")
    desk.do("sprite", name=f"say-{name}", x=left, y=top, win="", air=2, front=1, fg=ink, bg=paper, text="\n".join(rows))


def hush(desk, name):
    desk.do("sprite_clear", name=f"say-{name}")
