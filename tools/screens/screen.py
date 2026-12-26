"""One window of a desk as cells: its letters, their colours, and what can be told from them."""
import os
import struct
import tempfile

COLOURS = "black blue green cyan red magenta brown grey darkgrey brightblue brightgreen brightcyan brightred brightmagenta yellow white".split()
FAMILY = {"green": (2, 10), "blue": (1, 9), "cyan": (3, 11), "red": (4, 12), "magenta": (5, 13), "yellow": (14,), "brown": (6,),
          "black": (0,), "grey": (7, 8), "white": (15,)}
RGB = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
       (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]


def contrast(a, b):
    """1 is the same brightness, 21 is black on white (WCAG)."""
    def lum(c):
        r, g, b = ((v / 255 / 12.92) if v <= 10 else ((v / 255 + .055) / 1.055) ** 2.4 for v in RGB[c & 15])
        return .2126 * r + .7152 * g + .0722 * b
    x, y = sorted((lum(a), lum(b)))
    return (y + .05) / (x + .05)


class Screen:
    """One window as cells: rows of (letter, ink, paper)."""
    def __init__(self, desk, wid):
        path = tempfile.mktemp(suffix=".cells")
        desk.ipc("desk_frame", file=path)
        data = open(path, "rb").read()
        os.unlink(path)
        w, h = struct.unpack("<II", data[:8])
        # get_state counts desktop rows; the frame holds the menu bar too.
        box = desk.windows()[wid]
        x, y = box["x"], box["y"] + 1
        self.rows = []
        for r in range(max(0, y), min(h, y + box["h"])):
            row = []
            for c in range(max(0, x), min(w, x + box["w"])):
                ch, ink, paper = struct.unpack_from("<IBB", data, 8 + 8 * (r * w + c))
                row.append((chr(ch) if ch else "", ink, paper))
            self.rows.append(row)
        self.lines = ["".join(c or " " for c, _, _ in row) for row in self.rows]
        self.text = "\n".join(self.lines)

    def hard_to_read(self):
        """Words whose letters are close to their ground: [(words, ink, ground)], the worst first."""
        out = []
        for row in self.rows[1:-1]:
            run, pair = "", None
            for ch, ink, paper in row[1:-1] + [("", -1, -1)]:
                if (ink, paper) != pair:
                    words = " ".join(run.split())
                    if pair and sum(c.isalnum() for c in words) >= 3 and contrast(*pair) < 1.9:
                        out.append((contrast(*pair), words, COLOURS[pair[0]], COLOURS[pair[1]]))
                    run, pair = "", (ink, paper)
                run += ch or " "
        return [o[1:] for o in sorted(out)]

    def share(self, which, colours):
        inner = [cell for row in self.rows[1:-1] for cell in row[1:-1]]
        if which == 1:
            return 100 * sum(1 for ch, ink, _ in inner if ink in colours and ch.strip()) / max(1, len(inner))
        solid = sum(1 for ch, ink, paper in inner if (ink if ch == "█" else paper) in colours)
        return 100 * solid / max(1, len(inner))

    def grounds(self):
        """[(colour, per cent of the window)] of 1% and more, the largest first."""
        return sorted(((COLOURS[c], self.share(2, (c,))) for c in range(16) if self.share(2, (c,)) >= 1), key=lambda g: -g[1])

    def papers(self):
        return len(self.grounds())
