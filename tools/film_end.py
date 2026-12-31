"""The card a film ends on: the tower, the logo, wibandwob.com and a prompt, one under another in the middle.

    from film_end import card
    for p in card(w, h, t, "very"): sheet.put(p.rows, p.x, p.y, p.ink)

Every film ends on this same card, and every film does something of its own to it: the pieces come apart, are pulled up on a
rope, are sat on. So `card` gives pieces with their places and draws nothing. Move them how the film likes, then leave them where
they were given for two seconds or more. t is seconds since the card came. `word` is typed at the prompt.
"""
from typing import NamedTuple

# The tower is only ever this drawing at this size, with its flag of three Ws
# (James, 31 Dec 2026: "just use the full-size wib-wob tower with a triple W flag. I don't like it when it's scaled down").
# Far off it is still full size, or it is not there. Never add a smaller one.
TOWER = ["      |", "      |", "  _  _|_  __", " |;|_|;|_|;||", "  \\ .    .//", "   \\ .  ://", "    |  :||", "    |. :||", "    |: :||",
         "    |, :||", "    |   ||", "    |. :||", "    |:  ||", "    |___|/"]
LOGO = [" _      ___ __  ____   _      __     __", "| | /| / (_) / / __/__| | /| / /__  / /", "| |/ |/ / / _ \\> _/_ _/ |/ |/ / _ \\/ _ \\",
        "|__/|__/_/____/_____/ |__/|__/ᐠ｡ﻌ｡ᐟ\\___/"]
CAT = LOGO[3].index("ᐠ")
ADDRESS, PROMPT = "wibandwob.com", "C:\\WIBWOBWORLD> "
CYAN, PINK, YELLOW, GREY = 11, 13, 14, 7
HIGH = 26                                   # rows from the flag to the prompt


class Piece(NamedTuple):
    name: str
    rows: list
    x: int
    y: int
    ink: int


def card(w, h, t=9., word="", top=None):
    """The pieces in the order to draw them. top: the flag's row, when the film needs room over or under the card."""
    y, mid = (h - HIGH) // 2 if top is None else top, w // 2
    typed = word[:max(0, int((t - .3) * 14))]
    line = PROMPT + word
    shut = t % 2.4 < .15
    return [Piece("tower", TOWER, mid - 7, y, CYAN),
            Piece("flag", ["WWW" if int(t * 4) % 2 else "WW~"], mid, y, PINK),
            Piece("logo", LOGO, mid - 20, y + 16, PINK),
            Piece("cat", ["ᐠ-ﻌ-ᐟ" if shut else "ᐠ｡ﻌ｡ᐟ"], mid - 20 + CAT, y + 19, YELLOW),
            Piece("address", [ADDRESS], mid - len(ADDRESS) // 2, y + 22, YELLOW),
            Piece("prompt", [PROMPT + typed + ("_" if int(t * 2.5) % 2 else "")], mid - len(line) // 2, y + 25, GREY)]


def show(d, t, w, h, word="", pieces=None):
    """In a film's script: the card on the bare desk, w x h cells, no window round it. pieces: your own, once you have moved them."""
    import numpy as np

    from cells_paint import write_cells
    ch, ink = np.full((h, w), 32, np.int32), np.full((h, w), 15, np.int32)
    for p in pieces or card(w, h, t, word):
        for j, row in enumerate(p.rows):
            for i, c in enumerate(row):
                if c != " " and 0 <= p.y + j < h and 0 <= p.x + i < w:
                    ch[p.y + j, p.x + i], ink[p.y + j, p.x + i] = ord(c), p.ink
    path = f"{d.dir}/end.cells"
    write_cells(path, ch, ink, np.zeros_like(ch))
    if not hasattr(d.my, "end_card"):
        d.my.end_card = True
        d.do("close_all")
    d.do("desk_cells", path=path)
