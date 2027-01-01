#!/usr/bin/env python3
"""Write the letters of the big buttons into the program: uv run --with pyfiglet tools/big_letters.py (writes app/big_letters.inc).

Seven FIGlet faces, cut to the letters on a keyboard. "key" is calvin_s with round corners. The figures of calvin_s and crawford2 are ours.
"""
import os
import pathlib
import re
import zipfile

import pyfiglet

FACES = {"small": "double_blocky", "push": "calvin_s", "key": "calvin_s", "window": "smslant", "line": "script", "slab": "slant", "block": "crawford2", "sign": "small"}
ROUND = str.maketrans("┌┐└┘╔╗╚╝═║╦╠╣╩╬", "╭╮╰╯╭╮╰╯─│┬├┤┴┼")
home = os.path.join(os.path.dirname(pyfiglet.__file__), "fonts")
# calvin_s and crawford2 have no figures: these are ours, drawn with their strokes
OURS = {"calvin_s": {"0": "┌─┐\n│ │\n└─┘", "1": "┌┐ \n │ \n─┴─", "2": "┌─┐\n┌─┘\n└─┘", "3": "┌─┐\n ─┤\n└─┘", "4": "┬ ┬\n└─┤\n  ┴", "5": "┌─┐\n└─┐\n└─┘",
  "6": "┌─┐\n├─┐\n└─┘", "7": "┌─┐\n  │\n  ┴", "8": "┌─┐\n├─┤\n└─┘", "9": "┌─┐\n└─┤\n└─┘", ".": " \n \no", ":": " \no\no", ",": " \n \n┘", "'": "┘\n \n ", "&": "┌─ \n├┼─\n└┘ ", "(": "┌\n│\n└", ")": "┐\n│\n┘", "+": "   \n─┼─\n   "},
  "crawford2": {"0": '  ___  \n /   \\ \n|     |\n|  O  |\n|     |\n|     |\n \\___/ \n       ',
    "1": ' ___ \n|   |\n|_  |\n |  |\n |  |\n |  |\n |__|\n     ',
    "2": ' ____  \n|    \\ \n|__/  |\n|   _/ \n|  /__ \n|     |\n|_____|\n       ',
    "3": ' ____  \n|    \\ \n|__/  |\n |_   \\\n __/  |\n|     |\n|____/ \n       ',
    "4": ' __ __ \n|  |  |\n|  |  |\n|  ~  |\n|___  |\n   |  |\n   |__|\n       ',
    "5": ' _____ \n|     |\n|  ___|\n|    \\ \n|___  |\n|     |\n|____/ \n       ',
    "6": '  ____ \n /    |\n|   __|\n|    \\ \n|  O  |\n|     |\n \\___/ \n       ',
    "7": ' _____ \n|     |\n|__/  |\n   /  |\n  |  / \n  |  | \n  |__| \n       ',
    "8": '  ___  \n /   \\ \n|  O  |\n >   < \n|  O  |\n|     |\n \\___/ \n       ',
    "9": '  ___  \n /   \\ \n|  O  |\n|     |\n \\__  |\n |    |\n |___/ \n       '}}


def face(style, name):
    raw = open(next(p for e in (".flf", ".tlf") if os.path.exists(p := os.path.join(home, name + e))), "rb").read()
    if raw[:2] == b"PK":
        z = zipfile.ZipFile(os.path.join(home, name + ".flf"))
        raw = z.read(z.namelist()[0])
    lines = raw.decode("utf-8", "replace").replace("\r", "").split("\n")
    head = lines[0].split()
    high, _, _, old, notes = map(int, head[1:6])
    how = (int(head[7]) if len(head) > 7 else 64 if old == 0 else 0 if old < 0 else (old & 31) | 128) & 255
    blank, at, rows = head[0][-1], 1 + notes, []
    for code in range(32, 127):
        g = [re.sub(re.escape(r.rstrip()[-1:] or "@") + "{1,2}$", "", r.rstrip()) for r in lines[at:at + high]]
        at += high
        wide = max(map(len, g), default=0)
        text = "\n".join(r.ljust(wide) for r in g) if code == 32 or any(r.replace(blank, "").strip() for r in g) else OURS.get(name, {}).get(chr(code))
        if text is not None and style == "key":
            text = text.translate(ROUND)
        rows.append("    nullptr," if text is None else '    "%s",' % text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n"))
    return '{"%s", %d, U\'%s\', %d, {     // %s\n%s\n}},\n' % (style, high, blank, how, name, "\n".join(rows))


out = pathlib.Path(__file__).resolve().parent.parent / "app/big_letters.inc"
out.write_text("// Written by tools/big_letters.py from FIGlet's faces, space to ~. Do not edit.\n" + "".join(face(*f) for f in FACES.items()))
