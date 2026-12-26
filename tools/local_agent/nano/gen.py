"""Synthetic (goal, program) pairs for the nano model.

Each sample draws a small scene (windows, words, an arrangement, or a change to windows already open),
then writes it twice: as a program in the dsl.py language, and as an English request from many templates
and synonyms. Titles, quoted text and numbers are drawn from word lists the eval goals do not depend on, so
the model has to copy them from the request instead of remembering them.

    python3 tools/local_agent/nano/gen.py --n 5 --seed 1     # print samples
"""
from __future__ import annotations

import json
import random
from pathlib import Path
import re

# ---------------- vocab ----------------
TYPE_NAMES = {
    "text_editor": ["text editor", "editor", "text window", "notepad", "text editor window", "note window", "editor window"],
    "life": ["life window", "game of life", "Game of Life window", "conway's game of life", "life simulation", "life"],
    "cube": ["cube window", "spinning cube", "cube", "3d cube"],
    "orbit": ["orbit window", "orbit", "orbits window", "orbit animation"],
    "gradient": ["gradient window", "gradient", "colour gradient", "color gradient"],
    "test_pattern": ["test pattern", "test pattern window", "test card", "test screen"],
    "verse": ["verse window", "verse", "verse generator"],
    "paint": ["paint window", "paint", "drawing canvas", "paint program", "sketch pad"],
    "mycelium": ["mycelium window", "mycelium", "fungus", "mushroom network"],
    "torus": ["torus window", "torus", "spinning doughnut", "donut", "3d torus"],
    "blocks": ["blocks window", "animated blocks", "blocks"],
    "snake": ["snake game", "game of snake", "snake"],
    "quadra": ["quadra game", "falling blocks game", "quadra", "tetris", "falling blocks"],
    "rogue": ["rogue game", "dungeon crawler", "roguelike", "dungeon game", "rogue"],
    "tr808": ["drum machine", "tr808", "808", "tr-808", "beat box"],
    "synth": ["synth", "synthesizer", "synth window", "keyboard synth"],
    "tracker": ["tracker", "music tracker", "tracker window"],
    "board": ["message board", "bulletin board", "board window", "notice board"],
    "feed": ["feed", "activity feed", "act log", "feed window"],
    "garden": ["garden", "garden window", "niff's garden"],
    "terminal": ["terminal", "shell", "terminal window", "command line"],
    "browser": ["browser", "web browser", "browser window"],
    "gallery": ["gallery", "art gallery", "primer gallery", "gallery window"],
    "find": ["search box", "find window", "search window", "find box"],
}
TYPE_PLURAL = {"text_editor": ["text editors", "editors", "text windows", "notepads", "editor windows"],
               "life": ["life windows", "Game of Life windows", "life simulations"],
               "cube": ["cube windows", "cubes", "spinning cubes"], "orbit": ["orbit windows", "orbits"],
               "gradient": ["gradient windows", "gradients"], "test_pattern": ["test patterns", "test cards"],
               "verse": ["verse windows", "verses"], "paint": ["paint windows", "drawing canvases"]}
for _t, _n in TYPE_NAMES.items():  # the rest take an s
    TYPE_PLURAL.setdefault(_t, [_n[0] + ("es" if _n[0].endswith("x") else "s"), _n[1] + ("es" if _n[1].endswith("x") else "s")])
TITLE_WORDS = ["Notes", "Plan", "Todo", "Ideas", "Draft", "Log", "Journal", "Inbox", "Clock", "Ledger", "Memo",
               "Scratch", "Recipes", "Poems", "Tasks", "Shopping", "Diary", "Work", "Home", "Garden", "Music",
               "Story", "Letters", "Budget", "Lyrics", "Quotes", "Agenda", "Report", "Index", "Keep", "Old", "New",
               "First", "Second", "Third", "Alpha", "Beta", "Gamma", "Left", "Right", "Top", "Bottom", "Main",
               "Source", "Copy", "Target", "Backup", "Archive", "Readme", "Help", "Summary", "Week",
               "Fruit", "Colors", "Banner", "Sign", "Caption", "Title", "Credits", "Menu", "Board", "Chat", "Box",
               "Mover", "Corner", "Wide", "Tall", "Petri", "Lab", "Desk", "Studio", "Atlas", "Orchard", "Comet",
               "Harbor", "Lantern", "Meadow", "Pebble", "Quill", "Raven", "Saffron", "Tundra", "Velvet", "Willow",
               "Zephyr", "Ember", "Fable", "Glacier", "Hollow", "Ivy", "Juniper", "Kettle", "Moss", "Nimbus", "A",
               "B", "C", "D", "X", "Y", "Z", "One", "Two", "Three", "Four", "Red", "Green", "Blue", "Ant", "Bee",
               "Cat", "Dog", "Owl", "Fox"]
WORDS = ["hello", "world", "alive", "fresh", "done", "ready", "yes", "no", "maybe", "start", "stop", "go", "wait",
         "apple", "banana", "cherry", "grape", "lemon", "mango", "milk", "eggs", "bread", "butter", "cheese", "rice",
         "tea", "coffee", "sugar", "salt", "red", "green", "blue", "yellow", "purple", "orange", "black", "white",
         "cat", "dog", "fish", "bird", "horse", "rabbit", "tiger", "moon", "sun", "star", "rain", "snow", "wind",
         "cloud", "sea", "river", "tree", "leaf", "stone", "fire", "ice", "night", "day", "dawn", "dusk", "wib",
         "wob", "dos", "alpha", "beta", "one", "two", "three", "four", "five", "buy stamps", "call mum",
         "water the plants", "fix the bike", "pay rent", "walk the dog", "my drawing", "opening soon",
         "ready when you are", "see you soon", "back in five", "keep me", "the end", "once upon a time",
         "good morning", "good night", "it works", "all done", "seven blue herons", "the quick brown fox",
         "hello there", "new file", "first line", "second line", "third line", "old words", "nothing here"]
BIG_WORDS = ["HELLO", "WIB", "WOB", "DOS", "HI", "RAIN", "WELCOME", "GO", "NEW", "OPEN", "SALE", "HOME", "STOP", "YES",
             "NO", "WOW", "ART", "CAT", "SUN", "MOON", "STAR", "JAZZ", "FUN", "BYE", "OK", "EXIT", "MENU", "PLAY",
             "GAME", "LOVE", "COOL", "BOOM", "ZAP", "NEWS", "TODAY", "HELP", "BEST", "TEA", "Hi", "Yo", "Hey"]
FONTS = {"standard": ["", "standard"], "slant": ["slant"], "small": ["small"], "big": ["big"], "banner": ["banner"],
         "block": ["block"], "script": ["script"], "shadow": ["shadow"], "mini": ["mini"], "lean": ["lean"]}
TOPICS = ["rain", "snow", "the moon", "the sea", "autumn", "cats", "night", "the sun", "spring", "winter",
          "summer", "trees", "the wind", "stars", "rivers", "birds", "coffee", "mountains", "fog", "dawn", "love",
          "time", "home", "the city", "flowers", "the forest", "dreams", "silence", "clouds", "fire"]
POEM_LINES = ["soft {t} on the roof", "the {t} is quiet tonight", "I watch the {t} again", "{t} and nothing else",
              "a small song of {t}", "{t} drifts over the street", "the world is full of {t}", "slow {t} at the window",
              "morning keeps the {t}", "we wait for {t}", "{t} in the evening light", "every {t} goes home"]
SEQS = {
    "days": ["Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"],
    "months": ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October",
               "November", "December"],
    "numbers": [str(i) for i in range(1, 21)],
    "letters": list("ABCDEFGHIJ"),
}
NUMW = {2: ["2", "two"], 3: ["3", "three"], 4: ["4", "four"], 5: ["5", "five"], 6: ["6", "six"]}
REGION_NAMES = {
    "left": ["the left half", "the left side", "the left half of the screen", "the left", "the left side of the screen"],
    "right": ["the right half", "the right side", "the right half of the screen", "the right", "the right side of the screen"],
    "top": ["the top half", "the top", "the top half of the screen", "the upper half"],
    "bottom": ["the bottom half", "the bottom", "the bottom half of the screen", "the lower half"],
    "topleft": ["the top left corner", "the top-left corner", "the upper left corner"],
    "topright": ["the top right corner", "the top-right corner", "the upper right corner"],
    "bottomleft": ["the bottom left corner", "the bottom-left corner", "the lower left corner"],
    "bottomright": ["the bottom right corner", "the bottom-right corner", "the lower right corner"],
    "center": ["the center", "the centre", "the middle", "the exact center", "the middle of the screen"],
}
OPEN_VERBS = ["open", "Open", "create", "make", "start", "show", "add", "launch", "bring up", "give me", "I want",
              "put up", "spawn", "Please open", "can you open", "new", "i need", "pop open", "fire up"]


def c(r, xs):
    return r.choice(xs)


def a_an(r, phrase: str) -> str:
    if r.random() < .08:  # "open the paint window" still means open one
        return "the " + phrase
    if r.random() < .06:
        return phrase
    return ("an " if phrase[0].lower() in "aeiou" else "a ") + phrase


def q(r, text: str) -> str:
    """Quote a piece of text the way people do in requests."""
    return c(r, [f"'{text}'", f'"{text}"', text, f"'{text}'", f'"{text}"'])


def ptoks(s: str) -> str:
    """Program string for a text literal: words space-separated, punctuation split, newline -> /."""
    from tok import tokenize
    lines = s.split("\n")
    return " / ".join(" ".join(tokenize(ln)) for ln in lines)


# ---------------- scene builders ----------------
class Prog:
    def __init__(self):
        self.st: list[str] = []
        self.nv = 0

    def var(self) -> str:
        v = "$" + "abcdefgh"[self.nv]
        self.nv += 1
        return v

    def add(self, s: str) -> None:
        self.st.append(s)

    def text(self) -> str:
        return " ; ".join(self.st)


def win_phrase(r, typ: str, title: str | None = None, article=True) -> str:
    name = c(r, TYPE_NAMES[typ])
    if r.random() < .04:
        name = f'"{name}"' 
    if title:
        t = c(r, [f"{name} titled {title}", f"{name} called {title}", f"{name} named {title}",
                  f"{title} {name}" if typ == "text_editor" else f"{name} titled {title}",
                  f"{name} with the title {title}"])
    else:
        t = name
    return a_an(r, t) if article else t


def content_spec(r):
    """Text to write in an editor: (english phrase, text with newlines)."""
    k = r.random()
    if k < 0.3:
        w = c(r, WORDS)
        return c(r, [f"type {q(r, w)}", f"write {q(r, w)}", f"with the text {q(r, w)}", f"saying {q(r, w)}",
                     f"that says {q(r, w)}", f"holding {q(r, w)}", f"containing {q(r, w)}"]), w
    if k < 0.5:
        items = r.sample([w for w in WORDS if " " not in w], r.randint(2, 5))
        lst = ", ".join(items[:-1]) + c(r, [" and ", ", and ", ", "]) + items[-1]
        how = c(r, ["", " on separate lines", " one per line", " each on its own line"])
        return c(r, [f"listing {lst}{how}", f"with a list: {lst}", f"write {lst}{how}",
                     f"a list of {lst}{how}", f"with the lines {lst}"]), "\n".join(items)
    if k < 0.7:
        kind = c(r, list(SEQS))
        seq = SEQS[kind]
        i = r.randint(0, len(seq) - 3)
        j = r.randint(i + 1, min(len(seq) - 1, i + 6))
        how = c(r, ["", " one per line", ", one per line", " on separate lines", ", each on its own line"])
        if kind == "numbers":
            ph = c(r, [f"the numbers {seq[i]} to {seq[j]}{how}", f"count from {seq[i]} to {seq[j]}{how}",
                       f"numbers {seq[i]} through {seq[j]}{how}"])
        else:
            ph = c(r, [f"the {kind} {seq[i]} to {seq[j]}{how}", f"{seq[i]} through {seq[j]}{how}",
                       f"the {kind} from {seq[i]} to {seq[j]}{how}"])
        return ph, "\n".join(seq[i:j + 1])
    if k < 0.85:
        topic = c(r, TOPICS)
        n = r.choice([2, 3, 4])
        t = topic.split()[-1]
        lines = [ln.format(t=t) for ln in r.sample(POEM_LINES, n)]
        if not any(t in ln for ln in lines):
            lines[0] = f"{t} {lines[0]}"
        nw = c(r, NUMW[n])
        kind = c(r, ["poem", "short poem", "verse", "few lines"] + (["haiku"] if n == 3 else []))
        ph = c(r, [f"write a {nw} line {kind} about {topic}", f"with a {kind} about {topic} on {nw} lines",
                   f"a {nw}-line {kind} about {topic}", f"write a {kind} about {topic}, {nw} lines",
                   f"write a {kind} about {topic} in it, on {nw} lines", f"compose a {nw} line {kind} about {topic}"])
        if kind == "haiku" and r.random() < .5:
            ph = f"write a haiku about {topic}"
        return ph, "\n".join(lines)
    a, b = r.sample([w for w in WORDS if " " not in w], 2)
    return c(r, [f"type {a}, then on the next line {b}", f"put {a} on one line and {b} on the next",
                 f"write {a} and {b} on two lines"]), f"{a}\n{b}"


def g_open(r):
    p = Prog()
    n = r.choice([1, 1, 1, 2, 2, 3, 4])
    specs = []
    if n > 1 and r.random() < .35:
        typ = c(r, list(TYPE_NAMES))
        for _ in range(n):
            v = p.var(); p.add(f"open {v} {typ}"); specs.append(v)
        eng = f"{c(r, OPEN_VERBS)} {c(r, NUMW.get(n, [str(n)]))} {c(r, TYPE_PLURAL[typ])}"
        return eng, p, specs
    parts = []
    for _ in range(n):
        typ = c(r, list(TYPE_NAMES))
        title = c(r, TITLE_WORDS) if r.random() < .3 else None
        v = p.var()
        p.add(f"open {v} {typ}" + (f' title " {title} "' if title else ""))
        parts.append(win_phrase(r, typ, title))
        specs.append(v)
    lst = parts[0] if n == 1 else ", ".join(parts[:-1]) + c(r, [" and ", ", and ", " plus "]) + parts[-1]
    if r.random() < .15 and n == 1:
        return c(r, [lst, f"{lst} please", f"I need {lst}"]), p, specs
    return f"{c(r, OPEN_VERBS)} {lst}", p, specs


def g_text(r):
    p = Prog()
    v = p.var()
    title = c(r, TITLE_WORDS) if r.random() < .4 else None
    p.add(f"open {v} text_editor" + (f' title " {title} "' if title else ""))
    ph, text = content_spec(r)
    p.add(f'write {v} " {ptoks(text)} "')
    w = win_phrase(r, "text_editor", title)
    eng = c(r, [f"{c(r, OPEN_VERBS)} {w} and {ph}", f"{ph} in {w}", f"{ph} in a new {c(r, TYPE_NAMES['text_editor'])}",
                f"in {w}, {ph}", f"{c(r, OPEN_VERBS)} {w} {ph}"])
    if title and "new" in eng and title not in eng:
        eng = f"{ph} in {w}"
    return eng, p, [v]


def g_figlet(r):
    p = Prog()
    v = p.var()
    title = c(r, TITLE_WORDS) if r.random() < .3 else None
    word = c(r, BIG_WORDS)
    font = c(r, list(FONTS))
    fph = c(r, FONTS[font])
    p.add(f"open {v} text_editor" + (f' title " {title} "' if title else ""))
    p.add(f'figlet {v} " {word} " {font}')
    big = c(r, ["in big letters", "in big FIGlet letters", "as a figlet banner", "in giant letters",
                "in large ascii letters", "as big ascii art", "in figlet"])
    fs = f" in the {fph} font" if fph else ""
    w = win_phrase(r, "text_editor", title)
    eng = c(r, [f"{c(r, OPEN_VERBS)} {w} and write {word} {big}{fs}", f"write {word} {big}{fs} in {w}",
                f"{word} {big}{fs} in {w}", f"in {w}, write {word} {big}{fs}"])
    if r.random() < .25:
        ph, text = content_spec(r)
        p.add(f'write {v} " / {ptoks(text)} "')
        eng += c(r, [" and below it, ", ", then underneath ", " and under it in plain text "]) + ph
    return eng, p, [v]


def arrange(r, p: Prog, vs: list[str]):
    """English and program for laying out the windows in vs."""
    n = len(vs)
    k = r.random()
    if n >= 2 and k < .3:
        p.add("layout " + " ".join(vs))
        return c(r, ["side by side", "in a row", "in a single row", "next to each other", "left to right",
                     "side by side, not overlapping", "in one row, none overlapping", "in a horizontal row"])
    if n >= 2 and k < .5:
        p.add("layout " + " | ".join(vs))
        return c(r, ["stacked in a column", "stacked vertically", "in one column", "on top of each other",
                     "stacked, none overlapping", "in a vertical column"])
    if n in (4, 6) and k < .65:
        cols = 2 if n == 4 else c(r, [2, 3])
        rows = n // cols
        p.add("layout " + " | ".join(" ".join(vs[i * cols:(i + 1) * cols]) for i in range(rows)))
        return c(r, [f"in a {rows} by {cols} grid", f"as a {rows}x{cols} grid", f"in a grid of {rows} rows and {cols} columns",
                     f"in a {rows} by {cols} grid ({rows} rows, {cols} columns)"])
    if n >= 2 and k < .75:
        p.add(c(r, ["tile"]))
        return c(r, ["tiled", "and tile them", "tiled so none overlap", "and tile them so they fill the screen"])
    if n >= 2 and k < .82:
        p.add("cascade")
        return c(r, ["cascaded", "and cascade them", "in a cascade"])
    reg = c(r, ["left", "right", "top", "bottom"])
    if n == 1:
        p.add(f"fill {vs[0]} {reg}")
        return c(r, [f"on {c(r, REGION_NAMES[reg])}", f"filling {c(r, REGION_NAMES[reg])}", f"across {c(r, REGION_NAMES[reg])}"])
    if r.random() < .5:
        p.add(f"layout in {reg} " + " | ".join(vs))
        return c(r, [f"stacked in a column on {c(r, REGION_NAMES[reg])}", f"in a column on {c(r, REGION_NAMES[reg])}"])
    p.add(f"layout in {reg} " + " ".join(vs))
    return c(r, [f"in a row on {c(r, REGION_NAMES[reg])}", f"side by side on {c(r, REGION_NAMES[reg])}"])


def g_layout(r):
    p = Prog()
    n = r.choice([2, 2, 3, 3, 4, 4, 6])
    same = r.random() < .5
    vs, parts = [], []
    typ0 = c(r, list(TYPE_NAMES))
    for _ in range(n):
        typ = typ0 if same else c(r, list(TYPE_NAMES))
        v = p.var(); p.add(f"open {v} {typ}"); vs.append(v)
        parts.append(win_phrase(r, typ))
    how = arrange(r, p, vs)
    if same:
        what = f"{c(r, NUMW.get(n, [str(n)]))} {c(r, TYPE_PLURAL[typ0])}"
    else:
        what = ", ".join(parts[:-1]) + " and " + parts[-1]
    return c(r, [f"{c(r, OPEN_VERBS)} {what} {how}", f"{what} {how}", f"make {what} {how}"]), p, vs


def g_place(r):
    """One new window put somewhere: the request people try first ("open a cube on the left")."""
    p = Prog()
    typ = c(r, list(TYPE_NAMES))
    title = c(r, TITLE_WORDS) if r.random() < .15 else None
    v = p.var(); p.add(f"open {v} {typ}" + (f' title " {title} "' if title else ""))
    w = win_phrase(r, typ, title)
    if r.random() < .7:
        reg = c(r, ["left", "right", "top", "bottom"])
        p.add(f"fill {v} {reg}")
        where = f"{c(r, ['on', 'on', 'at', 'filling'])} {c(r, REGION_NAMES[reg])}"
    else:
        reg = c(r, ["topleft", "topright", "bottomleft", "bottomright", "center"])
        p.add(f"put {v} {reg}")
        where = f"in {c(r, REGION_NAMES[reg])}"
    return c(r, [f"{c(r, OPEN_VERBS)} {w} {where}", f"{c(r, OPEN_VERBS)} {w} {where}", f"{w} {where}", f"put {w} {where}",
                 f"{where}, {c(r, OPEN_VERBS).lower()} {w}"]), p, [v]


def g_pair_place(r):
    """Two (or three) windows placed by halves or relation: left/right, top/bottom, beside, under, above."""
    p = Prog()
    ts = [c(r, list(TYPE_NAMES)) for _ in range(2)]
    titles = [c(r, TITLE_WORDS) if (t == "text_editor" and r.random() < .5) else None for t in ts]
    vs = []
    for t, ti in zip(ts, titles):
        v = p.var(); p.add(f"open {v} {t}" + (f' title " {ti} "' if ti else "")); vs.append(v)
    a, b = win_phrase(r, ts[0], titles[0]), win_phrase(r, ts[1], titles[1])
    k = r.randint(0, 5)
    if k == 0:
        p.add(f"fill {vs[0]} left ; fill {vs[1]} right")
        eng = c(r, [f"put {a} on {c(r, REGION_NAMES['left'])} and {b} on {c(r, REGION_NAMES['right'])}",
                    f"{a} on the left, {b} on the right"])
    elif k == 1:
        p.add(f"fill {vs[0]} right ; fill {vs[1]} left")
        eng = f"put {a} on {c(r, REGION_NAMES['right'])} and {b} on {c(r, REGION_NAMES['left'])}"
    elif k == 2:
        p.add(f"fill {vs[0]} top ; fill {vs[1]} bottom")
        eng = c(r, [f"put {a} on {c(r, REGION_NAMES['top'])} and {b} on {c(r, REGION_NAMES['bottom'])}",
                    f"{a} across the top and {b} across the bottom"])
    elif k == 3:
        p.add(f"layout {vs[0]} {vs[1]}")
        eng = c(r, [f"{c(r, OPEN_VERBS)} {a} with {b} beside it on its right", f"{a} and {b} to its right",
                    f"{a}, and {b} to the right of it", f"{a} with {b} next to it"])
    elif k == 4:
        p.add(f"layout {vs[0]} | {vs[1]}")
        eng = c(r, [f"{c(r, OPEN_VERBS)} {a} and {b} under it", f"{a} with {b} below it",
                    f"{a} on top and {b} below it", f"{a} and {b} underneath"])
    else:
        p.add(f"layout {vs[1]} | {vs[0]}")
        eng = c(r, [f"{a} with {b} above it", f"{c(r, OPEN_VERBS)} {a} and put {b} above it", f"{a} and {b} on top of it"])
    if titles[0] and r.random() < .5:
        ph, text = content_spec(r)
        p.st.insert(2, f'write {vs[0]} " {ptoks(text)} "')
        eng = eng.replace(a, f"{a} {ph}", 1) if a in eng else eng
        if ph not in eng:
            p.st.pop(2)
    return eng, p, vs


def g_size(r):
    p = Prog()
    typ = c(r, list(TYPE_NAMES))
    v = p.var(); p.add(f"open {v} {typ}")
    w, h = r.randint(15, 100), r.randint(5, 40)
    p.add(f"size {v} {w} {h}")
    eng = c(r, [f"{c(r, OPEN_VERBS)} {win_phrase(r, typ)} {w} cells wide and {h} tall", f"{a_an(r, f'{w} by {h}')} {c(r, TYPE_NAMES[typ])}",
                f"{c(r, OPEN_VERBS)} {win_phrase(r, typ)} sized {w} wide and {h} tall", f"{c(r, OPEN_VERBS)} {a_an(r, f'{w}x{h}')} {c(r, TYPE_NAMES[typ])}"])
    k = r.random()
    if k < .3:
        x, y = r.randint(0, 100), r.randint(0, 30)
        p.add(f"move {v} {x} {y}")
        at = c(r, [f" at x={x}, y={y}", f" at {x}, {y}", f" at position {x},{y}", f" at x {x} y {y}"])
        if r.random() < .5:
            eng += at
        else:  # position first, then size: "a text editor at x=10, y=5 sized 50 wide and 15 tall"
            eng = c(r, [f"{c(r, OPEN_VERBS)} {win_phrase(r, typ)}{at} sized {w} wide and {h} tall",
                        f"{c(r, OPEN_VERBS)} {win_phrase(r, typ)}{at}, {w} wide and {h} tall",
                        f"{c(r, TYPE_NAMES[typ])}{at} with size {w} by {h}"])
    elif k < .6:
        reg = c(r, ["topleft", "topright", "bottomleft", "bottomright", "center"])
        p.add(f"put {v} {reg}")
        eng += c(r, [f" in {c(r, REGION_NAMES[reg])}", f" placed in {c(r, REGION_NAMES[reg])}"])
    if r.random() < .15:  # the screen size is context, not an argument
        eng += c(r, [" (desktop is 160 by 48)", " on the 160 by 48 screen", " (the screen is 160x48)"])
    return eng, p, [v]


def existing(r, n=None):
    """A desktop that already has windows: setup ops for the eval runner and the words to name them."""
    n = n or r.randint(1, 4)
    wins = []
    titles = r.sample(TITLE_WORDS, n)
    for i in range(n):
        typ = c(r, list(TYPE_NAMES))
        wins.append({"type": typ, "title": titles[i] if typ == "text_editor" else None})
    return wins


def ref(r, w, wins):
    """English and selector for one existing window."""
    if w["title"] and (r.random() < .8 or sum(x["type"] == w["type"] for x in wins) > 1):
        t = w["title"]
        return c(r, [f"the window titled {t}", f"the {t} window", t, f"the window called {t}", f"{t}"]), f'[ title " {t} " ]'
    if len(wins) == 1:
        return c(r, ["the window", "the open window", "that window", "it", f"the {c(r, TYPE_NAMES[w['type']])}"]), "[ only ]"
    return f"the {c(r, TYPE_NAMES[w['type']])}", f"[ type {w['type']} ]"


def g_existing(r):
    """Change windows that are already there (resize, move, focus, close, keep, edit)."""
    p = Prog()
    k = r.randint(0, 13)
    wins = existing(r)
    tw = [w for w in wins if w["title"]]
    w = c(r, tw) if tw and r.random() < .7 else c(r, wins)
    if sum(x["type"] == w["type"] for x in wins) > 1 and not w["title"]:
        w = wins[0]
        if not w["title"] and sum(x["type"] == w["type"] for x in wins) > 1:
            k = 6
    rp, sel = ref(r, w, wins)
    if k == 0:
        W, H = r.randint(15, 120), r.randint(5, 40)
        p.add(f"size {sel} {W} {H}")
        eng = c(r, [f"make {rp} {W} wide and {H} tall", f"resize {rp} to {W} by {H}", f"make {rp} exactly {W} by {H}"])
    elif k == 1:
        W = r.randint(15, 160)
        p.add(f"size {sel} {W} =")
        eng = c(r, [f"make {rp} {W} wide, keeping its height", f"make {rp} narrower: {W} wide", f"set the width of {rp} to {W}"])
    elif k == 2:
        x, y = r.randint(0, 120), r.randint(0, 40)
        p.add(f"move {sel} {x} {y}")
        eng = c(r, [f"move {rp} to x={x}, y={y}", f"move {rp} to {x}, {y} without resizing it", f"put {rp} at {x},{y}",
                    f"drag {rp} to x={x}, y={y}", f"would you mind moving {rp} to x={x}, y={y} without resizing it"])
    elif k == 3:
        reg = c(r, ["topleft", "topright", "bottomleft", "bottomright", "center"])
        if reg == "topleft" and r.random() < .5:
            p.add(f"move {sel} 0 0")
        else:
            p.add(f"put {sel} {reg}")
        eng = c(r, [f"move {rp} to {c(r, REGION_NAMES[reg])}", f"move {rp} to {c(r, REGION_NAMES[reg])}, keeping its size",
                    f"put {rp} in {c(r, REGION_NAMES[reg])}", f"drag {rp} to {c(r, REGION_NAMES[reg])}",
                    f"{c(r, ['shift', 'slide', 'push'])} {rp} into {c(r, REGION_NAMES[reg])}, same size"])
    elif k == 4:
        reg = c(r, ["left", "right", "top", "bottom"])
        p.add(f"fill {sel} {reg}")
        eng = c(r, [f"move {rp} to {c(r, REGION_NAMES[reg])}", f"make {rp} fill {c(r, REGION_NAMES[reg])}", f"put {rp} on {c(r, REGION_NAMES[reg])}"])
    elif k == 5:
        p.add(f"focus {sel}")
        eng = c(r, [f"bring {rp} to the front", f"focus {rp}", f"put {rp} in front", f"make {rp} the front window", f"raise {rp}"])
    elif k == 6:
        if r.random() < .5:
            p.add("close [ all ]")
            eng = c(r, ["close every window", "close all the windows", "close everything", "clear the desktop", "close all windows"])
        else:
            typ = w["type"]
            p.add(f"close [ type {typ} ]")
            eng = c(r, [f"close the {c(r, TYPE_PLURAL[typ])}", f"close all the {c(r, TYPE_PLURAL[typ])}", f"close only the {c(r, TYPE_PLURAL[typ])}",
                        f"close every {c(r, TYPE_NAMES[typ])}"])
    elif k == 7:
        p.add(f"close {sel}")
        eng = c(r, [f"close {rp}", f"close {rp} and leave the others", f"shut {rp}", f"get rid of {rp}"])
    elif k == 8:
        p.add(f"keep {sel}")
        eng = c(r, [f"close all the windows except {rp}", f"close everything but {rp}", f"close every window except {rp}"])
    elif k == 9:
        p.add("close [ front ]")
        eng = c(r, ["close the front window", "close the front window and nothing else", "close the window on top", "close the topmost window"])
    elif k == 10:
        n = r.choice([20, 30, 40, 50, 60])
        p.add(f"close [ narrower {n} ]")
        eng = c(r, [f"close every window that is narrower than {n} cells", f"close the windows narrower than {n}", f"close any window less than {n} wide"])
    elif k == 11:
        p.add("layout [ all ]")
        eng = c(r, ["arrange them in one row, none overlapping", "put all the windows in a row", "line the windows up side by side",
                    "arrange the open windows in a row"])
    elif k == 12:
        p.add(c(r, ["tile"]))
        eng = c(r, ["tile all the windows", "tile the windows so none overlap", "lay out all the windows so none of them overlap", "tile everything"])
    else:
        p.add("cascade")
        eng = c(r, ["cascade the windows", "cascade all the windows"])
    if r.random() < .25 and not eng.startswith(("close every", "close all", "clear")):
        intro = c(r, [f"{c(r, NUMW.get(len(wins), [str(len(wins))]))} windows are open. ", "There are some windows open. ", ""])
        eng = intro + eng[0].upper() + eng[1:]
    return eng, p, wins


def g_edit(r):
    """Edit text in an editor that is already open."""
    p = Prog()
    t = c(r, TITLE_WORDS)
    wins = [{"type": "text_editor", "title": t}] + existing(r, r.randint(0, 2))
    rp, sel = ref(r, wins[0], wins)
    if len(wins) == 1 and r.random() < .4:
        rp, sel = c(r, ["the text editor", "the open editor", "the editor", "the editor that is already open"]), "[ type text_editor ]"
    k = r.randint(0, 5)
    if k == 0:
        w = c(r, WORDS)
        p.add(f'replace {sel} " {ptoks(w)} "')
        eng = c(r, [f"replace the contents of {rp} with {q(r, w)}", f"replace the text in {rp} with the word {w}",
                    f"wipe {rp} and write {q(r, w)}"])
    elif k == 1:
        w = c(r, WORDS)
        p.add(f'write {sel} " / {ptoks(w)} "')
        eng = c(r, [f"add the line {q(r, w)} under the existing text in {rp}", f"append a line saying {q(r, w)} to {rp}",
                    f"add {q(r, w)} on a new line in {rp}"])
    elif k == 2:
        p.add(f"reverse {sel}")
        eng = c(r, [f"rewrite the list in {rp} in reverse order", f"reverse the order of the lines in {rp}", f"flip the list in {rp} upside down"])
    elif k == 3:
        other = c(r, [x for x in TITLE_WORDS if x != t])
        p.add(f'copy {sel} [ title " {other} " ]')
        eng = c(r, [f"copy the text of {rp} into the {other} window", f"copy the text from {rp} into {other}, replacing what it holds"])
    elif k == 4:
        word = c(r, BIG_WORDS)
        p.add(f'figlet {sel} " {word} " standard')
        eng = c(r, [f"write the big letters {word} in {rp}", f"write {word} in big letters in {rp}", f"add {word} as a figlet banner to {rp}"])
    else:
        s = c(r, WORDS) + " " + c(r, WORDS)
        p.add(f'replace {sel} " {ptoks(s)} "')
        eng = c(r, [f"fix the typo in {rp} so it reads: {s}", f"correct {rp} so that it reads: {s}", f"change {rp} to say {q(r, s)}"])
    return eng, p, wins


def g_combo(r):
    """Two or three of the above joined: 'X, then Y'."""
    gens = [g_open, g_text, g_figlet, g_layout, g_pair_place, g_size]
    e1, p1, vs = c(r, gens)(r)
    if r.random() < .5 and vs:
        v = c(r, vs)
        k = r.randint(0, 2)
        if k == 0:
            p1.add(f"close {v}")
            return e1 + c(r, [", then close the first one", ", then close it"]) if v == "$a" else e1 + ", then close the first one", _fix_close(p1), vs
        if k == 1:
            p1.add(f"focus {v}")
            return e1 + c(r, [", then bring the first one to the front", " and make the first window the front window"]), _fix_focus(p1), vs
        p1.add("tile")
        return e1 + c(r, [", then tile them", " and tile everything"]), p1, vs
    wins = existing(r)
    pre = c(r, ["close everything, then ", "close all the windows, then ", "clear the desktop and "])
    p = Prog(); p.add("close [ all ]")
    for s in p1.st:
        p.add(s)
    return pre + e1[0].lower() + e1[1:], p, wins


def _fix_close(p):
    p.st[-1] = "close $a"
    return p


def _fix_focus(p):
    p.st[-1] = "focus $a"
    return p


# ---------------- compositional scenes (v2) ----------------
SENT_WORDS = ["the", "a", "quick", "brown", "fox", "jumps", "over", "lazy", "dog", "cat", "sat", "on", "mat", "sun",
              "rises", "slowly", "in", "east", "we", "all", "love", "small", "windows", "old", "computer", "hums",
              "quietly", "night", "my", "friend", "likes", "green", "tea", "and", "toast", "rain", "falls", "every",
              "day", "this", "is", "test", "of", "the", "desk", "bright", "stars", "shine", "above", "river"]


def sentence(r):
    ws = [c(r, SENT_WORDS) for _ in range(r.randint(4, 10))]
    ws[0] = ws[0].capitalize()
    return " ".join(ws) + c(r, [".", ".", "!", ""])


def editor_content(r, v, p, idx, title):
    """Content for one new editor in a scene: (phrase attached to the window, or None)."""
    k = r.random()
    if k < .35:
        return None
    if k < .55:
        w = c(r, WORDS)
        p.add(f'write {v} " {ptoks(w)} "')
        return c(r, [f"holding {q(r, w)}", f"saying {q(r, w)}", f"with the text {q(r, w)}", f"holding the word {w}",
                     f"containing {q(r, w)}"])
    if k < .7:
        items = r.sample([w for w in WORDS if " " not in w], r.randint(2, 4))
        p.add(f'write {v} " {" / ".join(items)} "')
        lst = ", ".join(items[:-1]) + " and " + items[-1]
        return c(r, [f"listing {lst} on separate lines", f"with the lines {', '.join(q(r, x) for x in items[:-1])} and {q(r, items[-1])}",
                     f"listing {lst}"])
    if k < .85:
        word = c(r, BIG_WORDS)
        font = c(r, ["standard", "standard", "slant", "small", "big"])
        p.add(f'figlet {v} " {word} " {font}')
        fs = "" if font == "standard" else c(r, [f" in the {font} font", f" in {font} letters"])
        return c(r, [f"with {word} in big letters{fs}", f"showing {word} in big FIGlet letters{fs}", f"with {word} as a figlet banner{fs}"])
    st = sentence(r)
    p.add(f'write {v} " {ptoks(st)} "')
    return c(r, [f"with the sentence: {st}", f"that says: {st}"])


def g_scene(r):
    """Several new windows with titles and content, an arrangement, and maybe a follow-up step."""
    p = Prog()
    n = r.choice([2, 2, 3, 3, 4])
    wins = []
    for i in range(n):
        typ = c(r, ["text_editor"] * 3 + list(TYPE_NAMES))
        title = c(r, TITLE_WORDS) if typ == "text_editor" and r.random() < .6 else None
        v = p.var()
        p.add(f"open {v} {typ}" + (f' title " {title} "' if title else ""))
        wins.append({"v": v, "type": typ, "title": title})
    # contents (kept in program order after the opens, as in the gold programs)
    phr = []
    for i, w in enumerate(wins):
        ph = editor_content(r, w["v"], p, i, w["title"]) if w["type"] == "text_editor" else None
        phr.append(ph)
    parts = [win_phrase(r, w["type"], w["title"]) + (f" {ph}" if ph else "") for w, ph in zip(wins, phr)]
    vs = [w["v"] for w in wins]
    k = r.random()
    if n == 3 and k < .15:
        p.add(f"layout {vs[0]} {vs[1]} | {vs[2]}")
        eng = f"{c(r, OPEN_VERBS)} {parts[0]}, {parts[1]} to its right, and {parts[2]} under both of them"
    elif n == 2 and k < .25:
        a, b = c(r, [("left", "right"), ("right", "left"), ("top", "bottom"), ("bottom", "top")])
        p.add(f"fill {vs[0]} {a} ; fill {vs[1]} {b}")
        eng = c(r, [f"{parts[0]} on {c(r, REGION_NAMES[a])}, and {parts[1]} on {c(r, REGION_NAMES[b])}",
                    f"{c(r, OPEN_VERBS)} {parts[0]} on {c(r, REGION_NAMES[a])} and {parts[1]} in {c(r, REGION_NAMES[b])}"])
    elif n == 2 and k < .4:
        rel = c(r, ["right", "below", "above"])
        if rel == "right":
            p.add(f"layout {vs[0]} {vs[1]}")
            eng = f"{c(r, OPEN_VERBS)} {parts[0]}, and {parts[1]} {c(r, ['to its right', 'beside it on its right', 'next to it'])}"
        elif rel == "below":
            p.add(f"layout {vs[0]} | {vs[1]}")
            eng = f"{c(r, OPEN_VERBS)} {parts[0]}, and {parts[1]} {c(r, ['under it', 'below it', 'underneath'])}"
        else:
            p.add(f"layout {vs[1]} | {vs[0]}")
            eng = f"{c(r, OPEN_VERBS)} {parts[0]}, and put {parts[1]} above it"
    else:
        lst = ", ".join(parts[:-1]) + c(r, [" and ", ", and "]) + parts[-1]
        how = arrange(r, p, vs) if r.random() < .75 else None
        eng = f"{c(r, OPEN_VERBS)} {lst}" + (f", {how}" if how else "")
    # follow-up
    k = r.random()
    if k < .15:
        w = c(r, wins)
        p.add(f"close {w['v']}")
        nm = f"the {w['title']} window" if w["title"] else (f"the {c(r, TYPE_NAMES[w['type']])}" if sum(x['type'] == w['type'] for x in wins) == 1 else None)
        if w is wins[0] and (nm is None or r.random() < .5):
            nm = "the first one"
        if nm is None:
            p.st.pop()
        else:
            eng += c(r, [f", then close {nm}", f", and then close {nm}"])
    elif k < .3:
        w = c(r, wins)
        nm = f"the {w['title']} window" if w["title"] else (f"the {c(r, TYPE_NAMES[w['type']])}" if sum(x['type'] == w['type'] for x in wins) == 1 else None)
        if nm:
            p.add(f"focus {w['v']}")
            eng += c(r, [f", then make {nm} the front window", f", then bring {nm} to the front"])
    return eng, p, vs


def g_each(r):
    """N editors each with its own item: 'write 1, 2, 3, 4 into them, one number each' / 'the letter of the title'."""
    p = Prog()
    n = r.choice([2, 3, 4])
    if r.random() < .5:
        titles = r.sample(["A", "B", "C", "D", "X", "Y", "Z", "Left", "Right", "One", "Two", "Three", "Four"], n)
        vs = []
        for t in titles:
            v = p.var(); p.add(f'open {v} text_editor title " {t} "'); vs.append(v)
        how = arrange(r, p, vs) if r.random() < .7 else None
        for v, t in zip(vs, titles):
            p.add(f'write {v} " {t} "')
        tl = ", ".join(titles[:-1]) + " and " + titles[-1]
        eng = f"{c(r, OPEN_VERBS)} {c(r, NUMW.get(n, [str(n)]))} text editors titled {tl}" + (f" {how}" if how else "") + \
            c(r, [", and write the letter of the title in each", ", and write each one's title in it", ", and type its own title into each"])
        return eng, p, vs
    items = [str(i) for i in range(1, n + 1)] if r.random() < .5 else r.sample([w for w in WORDS if " " not in w], n)
    vs = []
    for _ in range(n):
        v = p.var(); p.add(f"open {v} text_editor"); vs.append(v)
    how = arrange(r, p, vs)
    for v, it in zip(vs, items):
        p.add(f'write {v} " {it} "')
    il = ", ".join(items[:-1]) + c(r, [", ", " and ", ", and "]) + items[-1]
    eng = c(r, [f"make {c(r, NUMW.get(n, [str(n)]))} text editors {how} and write {il} into them, one each",
                f"{c(r, OPEN_VERBS)} {c(r, NUMW.get(n, [str(n)]))} editors {how}, and type {il} in them, one per editor"])
    if n == 2 and r.random() < .4:
        p = Prog(); p.add("open $a text_editor"); p.add("open $b text_editor")
        p.add(f'write $a " {items[0]} "'); p.add(f'write $b " {items[1]} "')
        eng = f"{c(r, OPEN_VERBS)} two text editors, type {q(r, items[0])} in the first and {q(r, items[1])} in the second"
        if r.random() < .5:
            p.add("close $a"); eng += ", then close the first"
    return eng, p, vs


def g_existing_multi(r):
    """Two steps on windows that are already open."""
    p = Prog()
    wins = existing(r, r.randint(2, 4))
    k = r.randint(0, 7)
    titled = [w for w in wins if w["title"]]
    if k == 0:
        w = c(r, wins)
        rp, sel = ref(r, w, wins)
        p.add(f"close {sel}"); p.add(c(r, ["layout [ all ]", "tile"]))
        eng = f"close {rp} and " + ("put the remaining windows in a row" if p.st[-1].startswith("layout") else c(r, ["tile what is left", "tile the rest"]))
    elif k == 1 and len(titled) >= 2:
        a, b = r.sample(titled, 2)
        ra, rb = c(r, ["left", "top"]), None
        rb = "right" if ra == "left" else "bottom"
        p.add(f'fill [ title " {a["title"]} " ] {ra} ; fill [ title " {b["title"]} " ] {rb}')
        eng = f"move the {a['title']} window to {c(r, REGION_NAMES[ra])} and the {b['title']} window to {c(r, REGION_NAMES[rb])}"
    elif k == 2 and titled:
        w = c(r, titled)
        reg = c(r, ["left", "right", "top", "bottom", "full"])
        p.add(f'keep [ title " {w["title"]} " ] ; fill [ title " {w["title"]} " ] {reg}')
        where = "the whole screen" if reg == "full" else c(r, REGION_NAMES[reg])
        eng = c(r, [f"close every window except {w['title']}, then make {w['title']} fill {where}",
                    f"keep only {w['title']} and stretch it over {where}"])
    elif k == 3:
        typ = c(r, [t for t in TYPE_NAMES if t != "text_editor"])
        wins = [{"type": "text_editor", "title": None}] + [x for x in wins if x["type"] != "text_editor"]
        p.add(f"find $a [ type text_editor ] ; open $b {typ} ; focus $a")
        eng = f"{c(r, OPEN_VERBS)} {win_phrase(r, typ)}, then bring the existing text editor to the front"
    elif k == 4 and titled:
        w = c(r, titled)
        word = c(r, WORDS)
        p.add(f'focus [ title " {w["title"]} " ] ; write [ title " {w["title"]} " ] " {ptoks(word)} "')
        eng = f"bring the window titled {w['title']} to the front and type {q(r, word)} into it"
    elif k == 5 and len(titled) >= 2:
        ts = [w["title"] for w in titled]
        r.shuffle(ts)
        p.add("layout " + " ".join(f'[ title " {t} " ]' for t in ts))
        lst = ", ".join(ts[:-1]) + " and " + ts[-1]
        eng = c(r, [f"put the windows {lst} side by side in that order from left to right",
                    f"reorder the windows so they read {', '.join(ts)} from left to right in a row",
                    f"arrange {lst} left to right in a row"])
    elif k == 6:
        p.add("close [ all ]")
        typ = c(r, list(TYPE_NAMES))
        p.add(f"open $a {typ}")
        eng = c(r, [f"close everything, then open one fresh {c(r, TYPE_NAMES[typ])}", f"start over with just one {c(r, TYPE_NAMES[typ])}"])
    else:
        p.add("close [ type text_editor ]")
        eng = c(r, ["close the windows that hold text", "close the two windows that hold text, leave the others",
                    "close all the text editor windows but leave the other windows"])
    return eng, p, wins


def g_sentence(r):
    p = Prog()
    st = sentence(r)
    p.add("open $a text_editor"); p.add(f'write $a " {ptoks(st)} "')
    return c(r, [f"open a text editor and write the sentence: {st}", f"write this in a new editor: {st}",
                 f"type the sentence {st} into a text editor"]), p, ["$a"]



def g_misc(r):
    """Phrasings seen in real requests that the other builders don't produce."""
    p = Prog()
    k = r.randint(0, 5)
    if k == 0:  # "open three windows: a text editor, a life window and an orbit window"
        n = r.choice([2, 3, 4])
        ts = [c(r, list(TYPE_NAMES)) for _ in range(n)]
        vs = []
        for t in ts:
            v = p.var(); p.add(f"open {v} {t}"); vs.append(v)
        lst = ", ".join(win_phrase(r, t) for t in ts[:-1]) + " and " + win_phrase(r, ts[-1])
        how = arrange(r, p, vs) if r.random() < .4 else ""
        return f"{c(r, OPEN_VERBS)} {c(r, NUMW[n])} windows{(' ' + how) if how else ''}: {lst}", p, vs
    if k == 1:  # "two windows stacked vertically: an editor on top and a life window below it"
        a, b = c(r, list(TYPE_NAMES)), c(r, list(TYPE_NAMES))
        p.add(f"open $a {a} ; open $b {b}")
        if r.random() < .5:
            p.add("layout $a | $b")
            return f"{c(r, OPEN_VERBS)} two windows stacked vertically: {win_phrase(r, a)} on top and {win_phrase(r, b)} below it", p, ["$a", "$b"]
        p.add("layout $a $b")
        return f"{c(r, OPEN_VERBS)} two windows side by side: {win_phrase(r, a)} on the left and {win_phrase(r, b)} on the right", p, ["$a", "$b"]
    if k == 2:  # "make a 2 by 3 grid (2 rows, 3 columns) of six gradient windows"
        rows, cols = c(r, [(2, 2), (2, 3), (3, 2), (1, 3), (3, 1)])
        n = rows * cols
        t = c(r, list(TYPE_NAMES))
        vs = []
        for _ in range(n):
            v = p.var(); p.add(f"open {v} {t}"); vs.append(v)
        p.add("layout " + " | ".join(" ".join(vs[i * cols:(i + 1) * cols]) for i in range(rows)))
        nw = c(r, NUMW.get(n, [str(n)]))
        return c(r, [f"make a {rows} by {cols} grid ({rows} rows, {cols} columns) of {nw} {c(r, TYPE_PLURAL[t])}",
                     f"make a {rows} by {cols} grid of {nw} {c(r, TYPE_PLURAL[t])}, none overlapping",
                     f"a {rows}x{cols} grid of {c(r, TYPE_PLURAL[t])}"]), p, vs
    if k == 3:  # two small windows in corners
        a, b = c(r, list(TYPE_NAMES)), c(r, list(TYPE_NAMES))
        ra, rb = r.sample(["topleft", "topright", "bottomleft", "bottomright"], 2)
        w, h = r.choice([20, 24, 30, 40]), r.choice([8, 10, 12])
        p.add(f"open $a {a} ; open $b {b} ; size $a {w} {h} ; size $b {w} {h} ; put $a {ra} ; put $b {rb}")
        p.st = [p.st[0].replace(f" ; size $a {w} {h} ; size $b {w} {h}", " ; size $a 30 10 ; size $b 30 10")]
        return (f"{c(r, OPEN_VERBS)} {win_phrase(r, a)} in {c(r, REGION_NAMES[ra])} and {win_phrase(r, b)} in "
                f"{c(r, REGION_NAMES[rb])}, {c(r, ['small', 'both small', 'small, not overlapping'])}"), p, ["$a", "$b"]
    if k == 4:  # a window filling the whole screen
        t = c(r, list(TYPE_NAMES))
        p.add(f"open $a {t} ; fill $a full")
        return c(r, [f"{c(r, OPEN_VERBS)} {win_phrase(r, t)} that fills the whole screen",
                     f"{c(r, OPEN_VERBS)} {win_phrase(r, t)} covering the full screen", f"a full screen {c(r, TYPE_NAMES[t])}"]), p, ["$a"]
    # one window placed, another unplaced: "a text editor with WELCOME in big letters, and a life window on the right"
    t = c(r, [x for x in TYPE_NAMES if x != "text_editor"])
    reg = c(r, ["right", "bottom"])
    word = c(r, BIG_WORDS)
    p.add(f'open $a text_editor ; figlet $a " {word} " standard ; open $b {t} ; fill $a {"left" if reg == "right" else "top"} ; fill $b {reg}')
    return (f"make a title card: a text editor with {word} in big letters, and {win_phrase(r, t)} on "
            f"{c(r, REGION_NAMES[reg])}"), p, ["$a", "$b"]


# ---------------- pictures and primers ----------------
_ART = None


def art_words():
    """(subjects, primer names): words that name pieces in the catalogue, and the primer file names."""
    global _ART
    if _ART is None:
        frozen = Path(__file__).with_name("art_words.json")
        if frozen.exists():  # a frozen copy of this function's result, saved where the jgs set is present; lets training run where the jgs set is absent (HF Jobs)
            d = json.loads(frozen.read_text())
            _ART = (d["subjects"], d["primers"])
            return _ART
        import art
        from collections import Counter
        cat = art.catalogue(with_art=False)
        cnt = Counter(w for e in cat for w in e["words"][:3] if w.isalpha() and len(w) > 2)
        subj = sorted(w for w, k in cnt.items() if k >= 2 and not w.endswith("s"))
        _ART = (subj, [e["name"] for e in cat if e["kind"] == "primer"])
    return _ART


PIC_NOUNS = ["picture", "ascii picture", "ascii art", "drawing", "artwork", "piece of ascii art", "image",
             "ascii drawing", "art window", "picture window"]
PIC_PLURAL = ["pictures", "ascii pictures", "artworks", "drawings", "images", "ascii drawings", "art windows",
              "bits of ascii art", "pieces of art"]
EXTRA_SUBJ = ["kitten", "puppy", "transfer", "swap", "token", "whale", "mint", "burn", "usdt", "eth", "pepe", "gas",
              "bridge", "vault", "block", "robot", "ghost", "dragon", "coin", "rocket"]


def subj(r):
    s, _ = art_words()
    return c(r, EXTRA_SUBJ) if r.random() < .12 else c(r, s)


def g_picture(r):
    p = Prog()
    k = r.random()
    _, primers = art_words()
    if k < .22:  # one picture of a thing
        x = subj(r); v = p.var(); p.add(f'picture {v} " {x} "')
        eng = c(r, [f"show {a_an(r, x)}", f"draw {a_an(r, x)}", f"{c(r, OPEN_VERBS)} {a_an(r, c(r, PIC_NOUNS))} of {a_an(r, x)}",
                    f"{c(r, ['a', 'an', 'some'])} {x} {c(r, PIC_NOUNS)}".replace("a a", "an a"),
                    f"{c(r, OPEN_VERBS)} {a_an(r, x)} picture", f"ascii art of {a_an(r, x)}", f"put {a_an(r, x)} on the desk",
                    f"I want to see {a_an(r, x)}", f"picture of {a_an(r, x)}"])
        vs = [v]
    elif k < .40:  # N random pictures or primers
        n = r.choice([2, 3, 3, 4, 5, 5, 6, 8])
        prim = r.random() < .5
        vs = []
        for _ in range(n):
            v = p.var(); p.add(f'{"primer" if prim else "picture"} {v} " any "'); vs.append(v)
        what = c(r, ["primers", "random primers", "primer windows", "different primers"]) if prim else \
            c(r, PIC_PLURAL + ["random pictures", "random ascii art windows"])
        eng = c(r, [f"{c(r, OPEN_VERBS)} {c(r, NUMW.get(n, [str(n)]))} {what}", f"{c(r, NUMW.get(n, [str(n)]))} {what}",
                    f"{c(r, OPEN_VERBS)} {c(r, NUMW.get(n, [str(n)]))} {what} please"])
    elif k < .58:  # N pictures of one thing
        n = r.choice([2, 3, 3, 4, 5])
        x = subj(r)
        if r.random() < .3:
            x += "s"
        prim = r.random() < .35
        vs = []
        for _ in range(n):
            v = p.var(); p.add(f'{"primer" if prim else "picture"} {v} " {x} "'); vs.append(v)
        what = f"{x} {c(r, ['primers', 'primer windows'])}" if prim else \
            c(r, [f"{x} {c(r, PIC_PLURAL)}", f"{c(r, PIC_PLURAL)} of {x}", f"{x}"])
        eng = c(r, [f"{c(r, OPEN_VERBS)} {c(r, NUMW.get(n, [str(n)]))} {what}", f"{c(r, NUMW.get(n, [str(n)]))} {what}",
                    f"make a collage of {c(r, NUMW.get(n, [str(n)]))} {what}"])
    elif k < .78:  # a list of different things
        n = r.choice([2, 2, 3, 3, 4, 5])
        xs = [subj(r) for _ in range(n)]
        vs = []
        for x in xs:
            v = p.var(); p.add(f'picture {v} " {x} "'); vs.append(v)
        lst = ", ".join(a_an(r, x) for x in xs[:-1]) + c(r, [" and ", ", and "]) + a_an(r, xs[-1])
        eng = c(r, [f"show {lst}", f"{c(r, OPEN_VERBS)} {c(r, PIC_PLURAL)} of {lst}", f"draw {lst}",
                    f"{c(r, PIC_PLURAL)}: {', '.join(xs)}"])
    else:  # primers by name
        n = r.choice([1, 1, 2, 3, 3, 4])
        names = r.sample(primers, n)
        vs = []
        for nm in names:
            v = p.var(); p.add(f'primer {v} " {ptoks(nm)} "'); vs.append(v)
        lst = names[0] if n == 1 else ", ".join(names[:-1]) + c(r, [" and ", ", and "]) + names[-1]
        word = "primers" if n > 1 else "primer"
        eng = c(r, [f"{c(r, OPEN_VERBS)} the {lst} {word}", f"{c(r, OPEN_VERBS)} {word} {lst}",
                    f"{c(r, OPEN_VERBS)} these {word}: {lst}", f"{c(r, OPEN_VERBS)} {lst}"])
        if n > 1 and r.random() < .3:
            eng = f"Open exactly these {c(r, NUMW.get(n, [str(n)]))} primers: {lst}"
    if len(vs) >= 2 and r.random() < .35:
        eng = f"{eng} {arrange(r, p, vs)}"
    return eng, p, vs


# ---------------- what else a desk can do ----------------
APPS = ["habit tracker", "water tracker", "shopping list", "tea timer", "pomodoro timer", "reading list", "mood diary", "score keeper",
        "bill splitter", "packing list", "plant watering log", "counter", "countdown", "to do list", "tip calculator", "guest list",
        "dice roller", "coin flipper", "chore chart", "workout log", "recipe scaler", "film list", "quiz about birds", "stopwatch",
        "savings jar", "phone book", "cat feeding log", "bug tracker", "sleep diary", "names picker", "vote counter", "spelling quiz"]
APP_FOR = ["", "", "", " for the kitchen", " for my band", " for two people", " with a reset button", " with big buttons", " for work",
           " for the week", " that adds them up", " with ten rows", " for my cat", " for the garden", " that beeps", " with a total"]
APP_THAT = ["counts my coffees", "tracks how much water I drink", "tells me when the tea is ready", "keeps score for two teams",
            "lists what to pack", "splits a bill between friends", "remembers who has paid", "picks a name at random",
            "counts down to the talk", "asks me spelling words", "logs my runs", "rolls two dice", "tracks my moods", "adds up my spending"]
FINDS = ["cheese", "the note about rain", "what i wrote about the sea", "the drawing of a cat", "yesterday's notes", "my shopping list",
         "anything about the talk", "messages from wib", "what wob said about sleep", "the poem from last week", "big files",
         "old drawings", "the letter to scramble", "everything about tea", "notes from monday", "the recipe", "that song",
         "posts about the garden", "the budget", "what happened last night", "my habit tracker"]
THINGS = WORDS + ["the kettle is on", "who left the light on?", "anyone seen the cat?", "back at four", "the talk is on the 26th",
                  "i like it here", "new drums tonight", "it is raining on my desk", "please water the garden"]


def g_desk(r):
    """Verbs that act on the desk or beyond it: apps, search, the board, the voice, the next desk, night work, the tape, the sky, undo."""
    p = Prog()
    k = r.choices(range(9), weights=[5, 4, 3, 2, 3, 3, 2, 2, 2])[0]
    vs = []
    if k == 0:
        v = p.var(); vs = [v]
        if r.random() < .6:
            x = (c(r, APPS) if r.random() < .6 else f"{c(r, [w for w in WORDS if ' ' not in w])} {c(r, ['list', 'tracker', 'counter', 'timer', 'log', 'diary'])}") + c(r, APP_FOR)
            eng = c(r, [f"{c(r, OPEN_VERBS[:9])} me {a_an(r, x)}", f"make {a_an(r, 'app')}: {x}", f"build {a_an(r, x)}", f"build me {a_an(r, x)}",
                        f"i need an app for this: {x}", f"new app: {x}", f"write me {a_an(r, x)} app", f"make a little app, {x}",
                        f"create a {x} app", f"generate {a_an(r, x)}", f"can you build {a_an(r, x)}"])
        else:
            x = c(r, APP_THAT)
            eng = c(r, [f"make an app that {x}", f"build me something that {x}", f"i want a window that {x}", f"make a little program that {x}",
                        f"write an app that {x}", f"new app that {x}", f"build a tool that {x}"])
        p.add(f'app {v} " {ptoks(x)} "')
    elif k == 1:
        x = c(r, FINDS) if r.random() < .6 else c(r, WORDS)
        p.add(f'search " {ptoks(x)} "')
        eng = c(r, [f"find {x}", f"search for {x}", f"where is {x}", f"look for {x}", f"where did I put {x}", f"find me {x}",
                    f"search the desk for {q(r, x)}", f"show me {x} if you can find it", f"can you find {x}", f"look up {x}", f"where's {x}?"])
    elif k == 2:
        x = c(r, THINGS)
        p.add(f'post " {ptoks(x)} "')
        eng = c(r, [f"post {q(r, x)} on the board", f"post on the message board: {x}", f"tell the board {q(r, x)}", f"put {q(r, x)} on the notice board",
                    f"write {q(r, x)} on the message board", f"post: {x}", f"leave a message on the board saying {q(r, x)}"])
    elif k == 3:
        x = c(r, THINGS)
        p.add(f'say " {ptoks(x)} "')
        eng = c(r, [f"say {q(r, x)}", f"say {q(r, x)} out loud", f"speak the words {q(r, x)}", f"read this aloud: {x}", f"say aloud {q(r, x)}"])
    elif k == 4:
        x = c(r, THINGS); d = c(r, ["left", "right"])
        p.add(f'send " {ptoks(x)} " {d}')
        eng = c(r, [f"send {q(r, x)} to the desk on the {d}", f"send a note saying {q(r, x)} to the {d}", f"send {q(r, x)} over the {d} edge",
                    f"pass a note to the next desk on the {d}: {x}", f"throw {q(r, x)} over to the {d} desk", f"send the desk on the {d} a note: {x}"])
    elif k == 5:
        job, names = c(r, [("tidy", ["tidy the desk", "tidy up", "clean up old files", "put old things away", "archive old stuff"]),
                           ("tests", ["run the tests", "check everything works", "test the desk"]),
                           ("apps", ["build the queued apps", "build my app ideas", "make the apps on the list"]),
                           ("index", ["index everything", "rebuild the search index", "refresh the index"])])
        h, m = r.randint(0, 23), c(r, [0, 0, 0, 15, 30, 45])
        if r.random() < .35:
            h12 = h % 12 or 12
            at = f"{h12}{'' if not m else ':%02d' % m}{c(r, ['', ' '])}{'am' if h < 12 else 'pm'}"
        else:
            at = f"{h}:{m:02d}" if m or r.random() < .7 else f"{h:02d}:00"
        p.add(f"later {job} {h} {m}")
        x = c(r, names)
        eng = c(r, [f"{x} at {at}", f"at {at}, {x}", f"tonight at {at} {x}", f"every night at {at} {x}", f"{x} overnight at {at}", f"schedule: {x}, {at}"])
    elif k == 6:
        on = r.random() < .6
        p.add("record " + ("start" if on else "stop"))
        eng = c(r, ["start recording", "record the desk", "record this session", "start the tape", "record what I do", "begin recording"] if on else
                ["stop recording", "stop the tape", "end the recording", "that's enough recording", "finish recording"])
    elif k == 7:
        w = c(r, ["rain", "snow", "drizzle", "clear"])
        p.add(f"weather {w}")
        eng = c(r, ["stop the rain", "stop the snow", "clear the sky", "clear weather", "make it stop raining", "no more snow"] if w == "clear" else
                [f"make it {w}", f"let it {w}", f"start the {w}", f"i want {w}", f"{w} please", f"turn on the {w}"])
    else:
        p.add("undo")
        eng = c(r, ["undo", "undo that", "put it back", "put the windows back where they were", "take that back", "undo the last move", "oops undo"])
    if vs and r.random() < .2:
        eng += " " + arrange(r, p, vs)
    elif r.random() < .15 and k not in (2, 3, 4):   # one more thing first or after
        e2, p2, _ = c(r, [g_open, g_existing])(r)
        if vs: return eng, p, vs
        p2.st += p.st
        return e2.rstrip(".") + c(r, [" and then ", ", then ", " and "]) + eng, p2, vs
    return eng, p, vs


GENS = [(g_open, 3), (g_place, 2), (g_text, 3), (g_figlet, 2), (g_layout, 3), (g_pair_place, 3), (g_size, 2), (g_existing, 4),
        (g_edit, 2), (g_combo, 2), (g_scene, 6), (g_each, 2), (g_existing_multi, 3), (g_sentence, 1), (g_misc, 2), (g_picture, 5), (g_desk, 9)]


PREFIXES = ["please ", "can you ", "could you ", "could you please ", "hello, could you please ", "hi! ", "hey, ",
            "i'd like to ", "i want to ", "i wanna ", "oops, ", "ok so ", "quick one: ", "i keep wanting to ",
            "would you ", "hello! ", "right, ", "now ", "so ", "um ", "go ahead and ", "let's "]
SUFFIXES = [" please", " for me?", " thanks", ", i mean", " oh and thanks", "!", " please!", " thx", ", ta",
            " right now", " if you can"]


def _typo(r, w):
    if len(w) < 4:
        return w
    i = r.randrange(len(w) - 1)
    k = r.random()
    if k < .4:
        return w[:i] + w[i + 1] + w[i] + w[i + 2:]
    if k < .7:
        return w[:i] + w[i + 1:]
    return w[:i] + w[i] + w[i:]


def noisy(r, eng: str, prog: str) -> tuple[str, str]:
    """Make the request look typed by a person: politeness, filler, lowercase, dropped articles and
    punctuation, typos in words the program does not copy."""
    from tok import tokenize
    ptok = set(prog.split())
    if r.random() < .3:
        eng = c(r, PREFIXES) + eng[0].lower() + eng[1:]
    if r.random() < .2:
        eng = eng.rstrip(".") + c(r, SUFFIXES)
    if r.random() < .2:  # terse: drop articles the program does not need
        eng = " ".join(w for w in eng.split(" ") if not (w.lower() in ("a", "an", "the") and w not in ptok))
    has_punct_content = any(t in ptok for t in (".", ",", "!", "?", "'", ":"))
    if r.random() < .15 and not has_punct_content:
        eng = re.sub(r"[.,!?;:]", "", eng)
    if r.random() < .25 and "figlet" not in prog:
        eng = eng.lower()
        prog = " ".join(t if t in _DSL_WORDS else t.lower() for t in prog.split())
    if r.random() < .25:
        words = eng.split(" ")
        for i, w in enumerate(words):
            core = tokenize(w)
            if r.random() < .08 and core and core[0].isalpha() and not (set(core) & ptok):
                words[i] = w.replace(core[0], _typo(r, core[0]), 1)
        eng = " ".join(words)
    return eng, prog


_DSL_WORDS = None


def sample(r: random.Random) -> tuple[str, str]:
    global _DSL_WORDS
    if _DSL_WORDS is None:
        from grammar import WORDS as LANGUAGE
        _DSL_WORDS = set(LANGUAGE)
    gen = r.choices([g for g, _ in GENS], weights=[w for _, w in GENS])[0]
    eng, p, _ = gen(r)
    eng = re.sub(r"\s+", " ", eng).strip()
    if r.random() < .5:
        eng = eng[0].upper() + eng[1:]
    if r.random() < .4:
        eng += "."
    prog = p.text()
    if r.random() < .5:
        eng, prog = noisy(r, eng, prog)
    return re.sub(r"\s+", " ", eng).strip(), prog


if __name__ == "__main__":
    import argparse
    import sys
    from pathlib import Path
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    ap = argparse.ArgumentParser()
    ap.add_argument("--n", type=int, default=10)
    ap.add_argument("--seed", type=int, default=0)
    a = ap.parse_args()
    r = random.Random(a.seed)
    for _ in range(a.n):
        e, prog = sample(r)
        print(e, "\n   ->", prog)
