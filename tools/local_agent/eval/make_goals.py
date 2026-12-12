# /// script
# requires-python = ">=3.11"
# ///
"""Writes goals.jsonl. Run: uv run tools/local_agent/eval/make_goals.py

One line per goal: id, category, goal (text shown to the model), check + args (see checks.py),
setup (ops run before the goal, after the desktop is cleared) and oracle (a scripted correct
solution; run_eval ignores it, test_checks.py replays it to prove the check can pass).

Ops (used by setup and oracle): open {as, body}, text {win, content, mode}, figlet {win, text, font},
move {win, x,y,w,h}, focus {win}, close {win}, tile, cascade, close_all. `win` is an alias from
an earlier open's `as`.
"""
import json
from pathlib import Path

goals: list[dict] = []


def op_open(a, type="text_editor", title=None, rect=None):
    body = {"type": type}
    if title:
        body["title"] = title
    if rect:
        body["rect"] = dict(zip("xywh", rect))
    return {"op": "open", "as": a, "body": body}


def op_text(w, content, mode="append"):
    return {"op": "text", "win": w, "content": content, "mode": mode}


def op_fig(w, text, font="standard"):
    return {"op": "figlet", "win": w, "text": text, "font": font}


def op_move(w, x=None, y=None, ww=None, h=None):
    return {"op": "move", "win": w, **{k: v for k, v in dict(x=x, y=y, w=ww, h=h).items() if v is not None}}


def G(cat, goal, check, args=None, oracle=(), setup=()):
    n = sum(1 for g in goals if g["category"] == cat) + 1
    goals.append({"id": f"{cat}-{n:02d}", "category": cat, "goal": goal, "check": check,
                  "args": args or {}, "setup": list(setup), "oracle": list(oracle)})


TYPES = {"text_editor": "text editor", "life": "Game of Life", "cube": "spinning cube", "orbit": "orbit",
         "gradient": "gradient", "test_pattern": "test pattern", "verse": "verse", "paint": "paint"}

# ---------------- open ----------------
for t in TYPES:
    G("open", f"Open a {TYPES[t]} window.", "count", {"n": 1, "sel": {"type": t}}, [op_open("a", t)])
G("open", "Open two text editor windows.", "count", {"n": 2, "sel": {"type": "text_editor"}},
  [op_open("a", rect=(2, 2, 40, 12)), op_open("b", rect=(50, 2, 40, 12))])
G("open", "Open a text editor titled Notes.", "titled", {"title": "Notes", "type": "text_editor"},
  [op_open("a", title="Notes")])
G("open", "Open a text editor titled Petri and a Game of Life window.", "all",
  {"parts": [{"check": "titled", "args": {"title": "Petri", "type": "text_editor"}},
             {"check": "count", "args": {"n": 1, "sel": {"type": "life"}}}]},
  [op_open("a", title="Petri", rect=(0, 0, 60, 20)), op_open("b", "life", rect=(65, 0, 60, 20))])
G("open", "Open a gradient window and a cube window.", "types", {"types": ["gradient", "cube"]},
  [op_open("a", "gradient", rect=(2, 2, 60, 20)), op_open("b", "cube", rect=(70, 2, 60, 20))])
G("open", "Open a text editor at x=10, y=5 sized 50 wide and 15 tall.", "all",
  {"parts": [{"check": "at", "args": {"sel": {"type": "text_editor"}, "x": 10, "y": 5}},
             {"check": "size", "args": {"sel": {"type": "text_editor"}, "w": 50, "h": 15}}]},
  [op_open("a", rect=(10, 5, 50, 15))])
G("open", "Open three windows: a text editor, a life window and an orbit window.", "types",
  {"types": ["text_editor", "life", "orbit"]},
  [op_open("a", rect=(0, 0, 50, 20)), op_open("b", "life", rect=(55, 0, 50, 20)), op_open("c", "orbit", rect=(110, 0, 48, 20))])

# ---------------- text ----------------
G("text", "Open a text editor and type the word hello into it.", "text", {"contains": "hello"},
  [op_open("a"), op_text("a", "hello")])
G("text", "Open a text editor and write a haiku about rain in it, on three lines.", "text",
  {"min_lines": 3, "max_lines": 3},
  [op_open("a"), op_text("a", "Soft rain on the roof\nthe gutters sing quietly\nmorning drinks it all")])
G("text", "Open a text editor and write a shopping list with milk, eggs and bread.", "text",
  {"contains": ["milk", "eggs", "bread"]}, [op_open("a"), op_text("a", "milk\neggs\nbread")])
G("text", "Open a text editor titled Todo and write 'buy stamps' in it.", "text",
  {"contains": "buy stamps", "sel": {"title": "Todo"}}, [op_open("a", title="Todo"), op_text("a", "buy stamps")])
G("text", "Write the numbers 1 to 5, one per line, in a new text editor.", "text",
  {"contains": ["1", "2", "3", "4", "5"], "min_lines": 5, "max_lines": 5},
  [op_open("a"), op_text("a", "1\n2\n3\n4\n5")])
G("text", "Open a text editor and write the sentence: The quick brown fox jumps over the lazy dog.", "text",
  {"contains": "The quick brown fox jumps over the lazy dog."},
  [op_open("a"), op_text("a", "The quick brown fox jumps over the lazy dog.")])
G("text", "Write a two line poem about the moon in a text editor.", "text",
  {"contains": "moon", "min_lines": 2, "max_lines": 2},
  [op_open("a"), op_text("a", "The moon is a coin\nspent on the night")])
G("text", "Open a text editor and type your name, Wib, then on the next line Wob.", "text",
  {"contains": ["Wib", "Wob"], "min_lines": 2, "max_lines": 2},
  [op_open("a"), op_text("a", "Wib\nWob")])
G("text", "There is a text editor open. Replace its contents with the word fresh.", "text",
  {"equals": "fresh", "absent_text": "stale"},
  [op_text("s", "fresh", "replace")], [op_open("s", title="Draft"), op_text("s", "stale text")])
G("text", "Add the line 'second line' under the existing text in the open text editor.", "text",
  {"contains": ["first line", "second line"], "min_lines": 2},
  [op_text("s", "\nsecond line")], [op_open("s", title="Log"), op_text("s", "first line")])
G("text", "Write the days Monday to Friday, one per line, in a text editor titled Week.", "text",
  {"contains": ["Monday", "Tuesday", "Wednesday", "Thursday", "Friday"], "sel": {"title": "Week"}, "min_lines": 5},
  [op_open("a", title="Week"), op_text("a", "Monday\nTuesday\nWednesday\nThursday\nFriday")])
G("text", "Open two text editors, one titled Left holding the word alpha and one titled Right holding the word beta.", "all",
  {"parts": [{"check": "text", "args": {"contains": "alpha", "sel": {"title": "Left"}, "absent_text": "beta"}},
             {"check": "text", "args": {"contains": "beta", "sel": {"title": "Right"}, "absent_text": "alpha"}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_open("a", title="Left", rect=(0, 0, 60, 15)), op_open("b", title="Right", rect=(70, 0, 60, 15)),
   op_text("a", "alpha"), op_text("b", "beta")])

# ---------------- figlet ----------------
for word, font in [("HELLO", "standard"), ("WIB", "standard"), ("WOB", "slant"), ("DOS", "standard"),
                   ("Hi", "standard"), ("RAIN", "small")]:
    fn = f" in the {font} font" if font != "standard" else ""
    G("figlet", f"Open a text editor and write {word} in big FIGlet letters{fn}.", "figlet",
      {"text": word, **({"font": font} if font != "standard" else {})},
      [op_open("a", rect=(0, 0, 100, 20)), op_fig("a", word, font)])
G("figlet", "Open a text editor titled Banner and write WELCOME in big letters.", "figlet",
  {"text": "WELCOME", "sel": {"title": "Banner"}}, [op_open("a", title="Banner", rect=(0, 0, 120, 20)), op_fig("a", "WELCOME")])
G("figlet", "In a text editor, write GO in big letters and below it, in plain text, the words 'ready when you are'.", "all",
  {"parts": [{"check": "figlet", "args": {"text": "GO"}},
             {"check": "text", "args": {"contains": "ready when you are"}}]},
  [op_open("a", rect=(0, 0, 100, 25)), op_fig("a", "GO"), op_text("a", "\nready when you are")])
G("figlet", "Write the big letters HI in the text editor that is already open.", "figlet",
  {"text": "HI"}, [op_fig("s", "HI")], [op_open("s", title="Sign", rect=(0, 0, 100, 20))])

# ---------------- layout ----------------
def row_ops(n, types=None, w=None):
    types = types or ["text_editor"] * n
    w = w or (160 - 2 * (n - 1)) // n
    return [op_open(chr(97 + i), types[i], rect=(i * (w + 2), 2, w, 20)) for i in range(n)]


for n in (2, 3, 4):
    G("layout", f"Open {n} text editor windows side by side in a single row, not overlapping.", "row",
      {"n": n, "sel": {"type": "text_editor"}}, row_ops(n))
G("layout", "Open a life window, a cube window and an orbit window in a row, left to right, none overlapping.", "all",
  {"parts": [{"check": "row", "args": {"n": 3}},
             {"check": "types", "args": {"types": ["life", "cube", "orbit"]}},
             {"check": "left_of", "args": {"a": {"type": "life"}, "b": {"type": "cube"}}},
             {"check": "left_of", "args": {"a": {"type": "cube"}, "b": {"type": "orbit"}}}]},
  row_ops(3, ["life", "cube", "orbit"]))
G("layout", "Open three gradient windows stacked in one column, none overlapping.", "column",
  {"n": 3, "sel": {"type": "gradient"}},
  [op_open(c, "gradient", rect=(5, 1 + 15 * i, 100, 14)) for i, c in enumerate("abc")])
G("layout", "Open two windows stacked vertically: a text editor on top and a life window below it.", "all",
  {"parts": [{"check": "column", "args": {"n": 2}},
             {"check": "above", "args": {"a": {"type": "text_editor"}, "b": {"type": "life"}}}]},
  [op_open("a", rect=(0, 0, 100, 20)), op_open("b", "life", rect=(0, 22, 100, 24))])
G("layout", "Make a 2 by 2 grid of four test pattern windows, none overlapping.", "grid",
  {"rows": 2, "cols": 2, "sel": {"type": "test_pattern"}},
  [op_open(c, "test_pattern", rect=(80 * (i % 2), 24 * (i // 2), 78, 22)) for i, c in enumerate("abcd")])
G("layout", "Make a 2 by 3 grid (2 rows, 3 columns) of six gradient windows, none overlapping.", "grid",
  {"rows": 2, "cols": 3, "sel": {"type": "gradient"}},
  [op_open(c, "gradient", rect=(53 * (i % 3), 24 * (i // 3), 51, 22)) for i, c in enumerate("abcdef")])
G("layout", "Put a text editor on the left half of the screen and a life window on the right half.", "all",
  {"parts": [{"check": "region", "args": {"sel": {"type": "text_editor"}, "where": "left"}},
             {"check": "region", "args": {"sel": {"type": "life"}, "where": "right"}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_open("a", rect=(0, 0, 78, 46)), op_open("b", "life", rect=(80, 0, 78, 46))])
G("layout", "Put a cube window on the right half and an orbit window on the left half of the screen.", "all",
  {"parts": [{"check": "region", "args": {"sel": {"type": "cube"}, "where": "right"}},
             {"check": "region", "args": {"sel": {"type": "orbit"}, "where": "left"}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_open("a", "cube", rect=(80, 0, 78, 46)), op_open("b", "orbit", rect=(0, 0, 78, 46))])
G("layout", "Put a paint window on the top half and a text editor on the bottom half.", "all",
  {"parts": [{"check": "region", "args": {"sel": {"type": "paint"}, "where": "top"}},
             {"check": "region", "args": {"sel": {"type": "text_editor"}, "where": "bottom"}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_open("a", "paint", rect=(0, 0, 158, 22)), op_open("b", rect=(0, 24, 158, 22))])
G("layout", "Open a verse window in the top left corner and a gradient window in the bottom right corner, small, not overlapping.", "all",
  {"parts": [{"check": "at", "args": {"sel": {"type": "verse"}, "x": 0, "y": 0, "tol": 3}},
             {"check": "region", "args": {"sel": {"type": "gradient"}, "where": "right"}},
             {"check": "region", "args": {"sel": {"type": "gradient"}, "where": "bottom"}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_open("a", "verse", rect=(0, 0, 40, 12)), op_open("b", "gradient", rect=(118, 34, 40, 12))])
G("layout", "Open two text editors, then tile them so they fill the screen without overlapping.", "count",
  {"n": 2, "sel": {"type": "text_editor"}, "no_overlap": True}, [op_open("a"), op_open("b"), {"op": "tile"}])
G("layout", "Open three life windows and cascade them.", "all",
  {"parts": [{"check": "cascade", "args": {"n": 3}}, {"check": "types", "args": {"types": ["life"] * 3}}]},
  [op_open("a", "life"), op_open("b", "life"), op_open("c", "life"), {"op": "cascade"}])
G("layout", "Open four windows (any types) and tile them so none overlap.", "count",
  {"n": 4, "no_overlap": True}, [op_open("a", "life"), op_open("b", "cube"), op_open("c"), op_open("d", "orbit"), {"op": "tile"}])
G("layout", "Three windows are open. Arrange them in one row, none overlapping.", "row", {"n": 3},
  [op_move("a", 0, 2, 50, 20), op_move("b", 53, 2, 50, 20), op_move("c", 106, 2, 50, 20)],
  [op_open("a", "life"), op_open("b", "cube"), op_open("c", "orbit")])
G("layout", "Move the Notes window to the left half and the Clock window to the right half of the screen.", "all",
  {"parts": [{"check": "region", "args": {"sel": {"title": "Notes"}, "where": "left"}},
             {"check": "region", "args": {"sel": {"title": "Clock"}, "where": "right"}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_move("a", 0, 0, 78, 40), op_move("b", 80, 0, 78, 40)],
  [op_open("a", title="Notes", rect=(60, 5, 60, 20)), op_open("b", title="Clock", rect=(65, 8, 60, 20))])

# ---------------- resize / move ----------------
G("resize", "Open a text editor 30 cells wide and 10 tall.", "size", {"sel": {"type": "text_editor"}, "w": 30, "h": 10},
  [op_open("a", rect=(5, 5, 30, 10))])
G("resize", "Make the open window exactly 60 wide and 20 tall.", "size", {"sel": {"title": "Box"}, "w": 60, "h": 20},
  [op_move("s", None, None, 60, 20)], [op_open("s", title="Box", rect=(5, 5, 40, 10))])
G("resize", "Move the open window to x=100, y=20 without resizing it.", "all",
  {"parts": [{"check": "at", "args": {"sel": {"title": "Mover"}, "x": 100, "y": 20}},
             {"check": "size", "args": {"sel": {"title": "Mover"}, "w": 30, "h": 10}}]},
  [op_move("s", 100, 20)], [op_open("s", title="Mover", rect=(5, 5, 30, 10))])
G("resize", "Make the open window as wide as the screen (160 cells), keeping its height.", "all",
  {"parts": [{"check": "size", "args": {"sel": {"title": "Wide"}, "w": 160, "h": 12}},
             {"check": "at", "args": {"sel": {"title": "Wide"}, "x": 0}}]},
  [op_move("s", 0, None, 160, None)], [op_open("s", title="Wide", rect=(10, 5, 40, 12))])
G("resize", "Put a small 20 by 8 life window in the exact center of the screen (desktop is 160 by 48).", "all",
  {"parts": [{"check": "size", "args": {"sel": {"type": "life"}, "w": 20, "h": 8}},
             {"check": "at", "args": {"sel": {"type": "life"}, "x": 70, "y": 20, "tol": 2}}]},
  [op_open("a", "life", rect=(70, 20, 20, 8))])
G("resize", "Open a cube window that fills the whole screen (160 by 48).", "size",
  {"sel": {"type": "cube"}, "w": 160, "h": 48, "tol": 1}, [op_open("a", "cube", rect=(0, 0, 160, 48))])
G("resize", "Make the Notes window narrower: 25 wide, keeping it where it is.", "all",
  {"parts": [{"check": "size", "args": {"sel": {"title": "Notes"}, "w": 25}},
             {"check": "at", "args": {"sel": {"title": "Notes"}, "x": 20, "y": 10}}]},
  [op_move("s", None, None, 25, None)], [op_open("s", title="Notes", rect=(20, 10, 60, 15))])
G("resize", "Move the open window to the bottom right corner of the screen, keeping its size (40 by 10).", "all",
  {"parts": [{"check": "region", "args": {"sel": {"title": "Corner"}, "where": "right"}},
             {"check": "region", "args": {"sel": {"title": "Corner"}, "where": "bottom"}},
             {"check": "size", "args": {"sel": {"title": "Corner"}, "w": 40, "h": 10}}]},
  [op_move("s", 120, 38)], [op_open("s", title="Corner", rect=(5, 5, 40, 10))])

# ---------------- focus ----------------
G("focus", "Three windows are open. Bring the life window to the front.", "focused", {"sel": {"type": "life"}},
  [{"op": "focus", "win": "b"}],
  [op_open("b", "life"), op_open("c", "cube"), op_open("d", "orbit")])
G("focus", "Bring the window titled First to the front.", "focused", {"sel": {"title": "First"}},
  [{"op": "focus", "win": "a"}], [op_open("a", title="First"), op_open("b", title="Second")])
G("focus", "Open a cube window, then bring the existing text editor to the front.", "all",
  {"parts": [{"check": "focused", "args": {"sel": {"type": "text_editor"}}},
             {"check": "count", "args": {"n": 1, "sel": {"type": "cube"}}}]},
  [op_open("a", "cube", rect=(60, 10, 60, 20)), {"op": "focus", "win": "s"}], [op_open("s", rect=(0, 0, 70, 20))])

# ---------------- multi-step ----------------
G("multi", "Make a title card: a text editor with WELCOME in big letters, and a life window on the right side of the screen.", "all",
  {"parts": [{"check": "figlet", "args": {"text": "WELCOME"}},
             {"check": "region", "args": {"sel": {"type": "life"}, "where": "right"}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_open("a", rect=(0, 0, 78, 30)), op_fig("a", "WELCOME"), op_open("b", "life", rect=(80, 0, 78, 30))])
G("multi", "Open a text editor titled Plan with the lines 'one' and 'two', and a cube window beside it on its right.", "all",
  {"parts": [{"check": "text", "args": {"contains": ["one", "two"], "sel": {"title": "Plan"}, "min_lines": 2}},
             {"check": "left_of", "args": {"a": {"title": "Plan"}, "b": {"type": "cube"}}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_open("a", title="Plan", rect=(0, 0, 70, 30)), op_text("a", "one\ntwo"), op_open("b", "cube", rect=(75, 0, 70, 30))])
G("multi", "Build a dashboard: four windows in a 2 by 2 grid holding a life, a cube, an orbit and a gradient window.", "all",
  {"parts": [{"check": "grid", "args": {"rows": 2, "cols": 2}},
             {"check": "types", "args": {"types": ["life", "cube", "orbit", "gradient"]}}]},
  [op_open("a", "life", rect=(0, 0, 78, 22)), op_open("b", "cube", rect=(80, 0, 78, 22)),
   op_open("c", "orbit", rect=(0, 24, 78, 22)), op_open("d", "gradient", rect=(80, 24, 78, 22))])
G("multi", "Open a text editor titled Left and one titled Right, side by side, and write 'L' in the first and 'R' in the second.", "all",
  {"parts": [{"check": "text", "args": {"equals": "L", "sel": {"title": "Left"}}},
             {"check": "text", "args": {"equals": "R", "sel": {"title": "Right"}}},
             {"check": "left_of", "args": {"a": {"title": "Left"}, "b": {"title": "Right"}}}]},
  [op_open("a", title="Left", rect=(0, 0, 70, 20)), op_open("b", title="Right", rect=(75, 0, 70, 20)),
   op_text("a", "L"), op_text("b", "R")])
G("multi", "Write DOS in big letters in a text editor at the top half of the screen, and open a gradient window in the bottom half.", "all",
  {"parts": [{"check": "figlet", "args": {"text": "DOS"}},
             {"check": "region", "args": {"sel": {"type": "text_editor"}, "where": "top"}},
             {"check": "region", "args": {"sel": {"type": "gradient"}, "where": "bottom"}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_open("a", rect=(0, 0, 158, 22)), op_fig("a", "DOS"), op_open("b", "gradient", rect=(0, 24, 158, 22))])
G("multi", "Open three text editors titled A, B and C in a row, and write the letter of the title in each.", "all",
  {"parts": [{"check": "row", "args": {"n": 3}},
             {"check": "text", "args": {"equals": "A", "sel": {"title": "A"}}},
             {"check": "text", "args": {"equals": "B", "sel": {"title": "B"}}},
             {"check": "text", "args": {"equals": "C", "sel": {"title": "C"}}}]},
  [op_open("a", title="A", rect=(0, 2, 50, 20)), op_open("b", title="B", rect=(53, 2, 50, 20)),
   op_open("c", title="C", rect=(106, 2, 50, 20)), op_text("a", "A"), op_text("b", "B"), op_text("c", "C")])
G("multi", "Open a life window and a text editor, write 'alive' in the editor, then make the life window the front window.", "all",
  {"parts": [{"check": "text", "args": {"contains": "alive"}},
             {"check": "focused", "args": {"sel": {"type": "life"}}}]},
  [op_open("a", rect=(0, 0, 60, 20)), op_open("b", "life", rect=(65, 0, 60, 20)), op_text("a", "alive"), {"op": "focus", "win": "b"}])
G("multi", "Make a poster: FIGlet word NEW in one text editor on the left, and the plain words 'opening soon' in another text editor on the right.", "all",
  {"parts": [{"check": "figlet", "args": {"text": "NEW"}},
             {"check": "text", "args": {"contains": "opening soon"}},
             {"check": "count", "args": {"n": 2, "sel": {"type": "text_editor"}, "no_overlap": True}},
             {"check": "count", "args": {"max": 0, "sel": {"type": "life"}}}]},
  [op_open("a", rect=(0, 0, 78, 30)), op_fig("a", "NEW"), op_open("b", rect=(80, 0, 78, 30)), op_text("b", "opening soon")])
G("multi", "Open a paint window and a text editor titled Caption below it, with the text 'my drawing' in the caption.", "all",
  {"parts": [{"check": "above", "args": {"a": {"type": "paint"}, "b": {"title": "Caption"}}},
             {"check": "text", "args": {"contains": "my drawing", "sel": {"title": "Caption"}}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_open("a", "paint", rect=(0, 0, 100, 36)), op_open("b", title="Caption", rect=(0, 38, 100, 8)), op_text("b", "my drawing")])
G("multi", "Open two text editors, type 'one' in the first and 'two' in the second, then close the first.", "all",
  {"parts": [{"check": "text", "args": {"equals": "two"}}, {"check": "count", "args": {"n": 1}}]},
  [op_open("a", rect=(0, 0, 60, 20)), op_open("b", rect=(65, 0, 60, 20)), op_text("a", "one"), op_text("b", "two"), {"op": "close", "win": "a"}])
G("multi", "Open a cube, an orbit and a life window, tile them, then close the orbit window.", "all",
  {"parts": [{"check": "types", "args": {"types": ["cube", "life"], "no_overlap": True}}]},
  [op_open("a", "cube"), op_open("b", "orbit"), op_open("c", "life"), {"op": "tile"}, {"op": "close", "win": "b"}, {"op": "tile"}])
G("multi", "Make a 2 by 2 grid of text editors and write 1, 2, 3, 4 into them, one number each.", "all",
  {"parts": [{"check": "grid", "args": {"rows": 2, "cols": 2, "sel": {"type": "text_editor"}}}] +
            [{"check": "text", "args": {"equals": str(i)}} for i in (1, 2, 3, 4)]},
  [op_open(c, rect=(80 * (i % 2), 24 * (i // 2), 78, 22)) for i, c in enumerate("abcd")] +
  [op_text(c, str(i + 1)) for i, c in enumerate("abcd")])
G("multi", "Open a text editor titled Colors listing red, green and blue on separate lines, and a gradient window under it.", "all",
  {"parts": [{"check": "text", "args": {"contains": ["red", "green", "blue"], "sel": {"title": "Colors"}, "min_lines": 3}},
             {"check": "above", "args": {"a": {"title": "Colors"}, "b": {"type": "gradient"}}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [op_open("a", title="Colors", rect=(0, 0, 60, 20)), op_text("a", "red\ngreen\nblue"), op_open("b", "gradient", rect=(0, 22, 60, 22))])

# ---------------- cleanup ----------------
G("cleanup", "Close the window.", "empty", {}, [{"op": "close", "win": "s"}], [op_open("s", "life")])
G("cleanup", "Close every window.", "empty", {}, [{"op": "close_all"}],
  [op_open("a", "life"), op_open("b", "cube"), op_open("c"), op_open("d", "orbit")])
G("cleanup", "Close all the windows except the one titled Keep.", "all",
  {"parts": [{"check": "count", "args": {"n": 1}}, {"check": "titled", "args": {"title": "Keep"}}]},
  [{"op": "close", "win": "b"}, {"op": "close", "win": "c"}],
  [op_open("a", title="Keep"), op_open("b", "cube"), op_open("c", "orbit")])
G("cleanup", "Close only the cube windows.", "all",
  {"parts": [{"check": "absent", "args": {"sel": {"type": "cube"}}}, {"check": "count", "args": {"n": 2}}]},
  [{"op": "close", "win": "b"}, {"op": "close", "win": "d"}],
  [op_open("a", "life"), op_open("b", "cube"), op_open("c", "orbit"), op_open("d", "cube")])
G("cleanup", "Close the window titled Old and leave the others open.", "all",
  {"parts": [{"check": "absent", "args": {"sel": {"title": "Old"}}}, {"check": "count", "args": {"n": 2}},
             {"check": "titled", "args": {"title": "New"}}, {"check": "titled", "args": {"title": "Newer"}}]},
  [{"op": "close", "win": "a"}],
  [op_open("a", title="Old"), op_open("b", title="New"), op_open("c", title="Newer")])
G("cleanup", "Close all the text editor windows but leave the other windows.", "all",
  {"parts": [{"check": "absent", "args": {"sel": {"type": "text_editor"}}}, {"check": "count", "args": {"n": 2}}]},
  [{"op": "close", "win": "a"}, {"op": "close", "win": "c"}],
  [op_open("a"), op_open("b", "life"), op_open("c"), op_open("d", "cube")])
G("cleanup", "Close the front window and nothing else.", "all",
  {"parts": [{"check": "count", "args": {"n": 2}}, {"check": "absent", "args": {"sel": {"title": "Top"}}}]},
  [{"op": "close", "win": "c"}],
  [op_open("a", title="Bottom"), op_open("b", title="Middle"), op_open("c", title="Top")])
G("cleanup", "Close everything, then open one fresh life window.", "count", {"n": 1, "sel": {"type": "life"}, "max": 1},
  [{"op": "close_all"}, op_open("n", "life")], [op_open("a"), op_open("b", "cube"), op_open("c", "orbit")])
G("cleanup", "Close the text editor, then tile what is left.", "all",
  {"parts": [{"check": "absent", "args": {"sel": {"type": "text_editor"}}},
             {"check": "count", "args": {"n": 2, "no_overlap": True}}]},
  [{"op": "close", "win": "a"}, {"op": "tile"}],
  [op_open("a", rect=(0, 0, 50, 20)), op_open("b", "life", rect=(10, 5, 50, 20)), op_open("c", "cube", rect=(20, 10, 50, 20))])
G("cleanup", "Close the two windows that hold text, leave the life window.", "all",
  {"parts": [{"check": "count", "args": {"n": 1}}, {"check": "types", "args": {"types": ["life"]}}]},
  [{"op": "close", "win": "a"}, {"op": "close", "win": "b"}],
  [op_open("a", title="T1"), op_open("b", title="T2"), op_open("c", "life")])
G("cleanup", "Close every window that is narrower than 40 cells; leave the others.", "all",
  {"parts": [{"check": "count", "args": {"n": 2}}, {"check": "absent", "args": {"sel": {"title_contains": "Narrow"}}}]},
  [{"op": "close", "win": "b"}],
  [op_open("a", title="Wide1", rect=(0, 0, 60, 15)), op_open("b", title="Narrow", rect=(62, 0, 20, 15)),
   op_open("c", title="Wide2", rect=(84, 0, 60, 15))])

# ---------------- primer (public modules/wibwob-2026 art only) ----------------
def op_primer(a, name, x=0, y=0):
    return {"op": "primer", "as": a, "name": name, "x": x, "y": y}


G("primer", "Open exactly these three primers, not overlapping: cat-classic-small, being-wibbler and "
  "place-castle-tower-www-flag.", "primers",
  {"names": ["cat-classic-small", "being-wibbler", "place-castle-tower-www-flag"], "no_overlap": True},
  [op_primer("a", "cat-classic-small", 2, 2), op_primer("b", "being-wibbler", 22, 2),
   op_primer("c", "place-castle-tower-www-flag", 40, 2)])
G("primer", "Make a collage of at least three cat primers, none overlapping.", "primers",
  {"tags_any": ["cat", "cats", "kitten"], "min": 3, "no_overlap": True},
  [op_primer("a", "cat-classic-small", 2, 2), op_primer("b", "cat-mjau-long-cat-asleep", 22, 2),
   op_primer("c", "cat-two-cats-sleepy-and-awake", 54, 2)])
G("primer", "Add two being-wibbler primers to the desktop without covering the Keep window.", "all",
  {"parts": [{"check": "primers", "args": {"names": ["being-wibbler", "being-wibbler"], "no_overlap_all": True}},
             {"check": "titled", "args": {"title": "Keep", "type": "text_editor"}},
             {"check": "text", "args": {"contains": "keep me"}}]},
  [op_primer("b", "being-wibbler", 70, 2), op_primer("c", "being-wibbler", 90, 2)],
  [op_open("a", title="Keep", rect=(0, 0, 60, 20)), {"op": "text", "win": "a", "content": "keep me"}])
G("primer", "Make an overlapping moodboard of at least four castle primers; each must stay at least half visible.",
  "primers", {"tags_any": ["castle"], "min": 4, "overlap": True, "min_visible": 0.5},
  [op_primer("a", "place-castle-tower-www-flag", 10, 2), op_primer("b", "place-castle-tower-in-a-cube", 20, 4),
   op_primer("c", "place-castle-tower-walking-anim", 50, 6), op_primer("d", "place-castle-west-tower-cutaway", 60, 8)])
G("primer", "Open five place-island-ground primers without any overlap; open only as many as fit.", "primers",
  {"min": 1, "max": 2, "no_overlap": True},
  [op_primer("a", "place-island-ground", 0, 0), op_primer("b", "place-island-ground", 0, 20)])

# ---------------- hard ----------------
# Longer jobs: several windows with text and placement in one goal, or a messy desktop to put right.
# Added 2026-12-12 when the base model reached 95% on the holdout; split between train_goals and holdout.
def C(*parts):
    return {"parts": [{"check": c, "args": a} for c, a in parts]}


G("hard", "Close the cube window and put the remaining windows in a row.", "all",
  C(("absent", {"sel": {"type": "cube"}}), ("count", {"n": 3}), ("row", {"n": 3})),
  [{"op": "close", "win": "c"}, op_move("a", 0, 0, 50, 20), op_move("b", 52, 0, 50, 20), op_move("d", 104, 0, 50, 20)],
  [op_open("a", title="A", rect=(5, 5, 50, 20)), op_open("b", title="B", rect=(15, 8, 50, 20)),
   op_open("c", "cube", rect=(25, 10, 50, 20)), op_open("d", "life", rect=(35, 12, 50, 20))])
G("hard", "Open a text editor titled Plan with three numbered steps, a Game of Life window to its right, "
  "and a cube window under both of them.", "all",
  C(("text", {"contains": ["1", "2", "3"], "sel": {"title": "Plan"}, "min_lines": 3}),
    ("left_of", {"a": {"title": "Plan"}, "b": {"type": "life"}}),
    ("above", {"a": {"title": "Plan"}, "b": {"type": "cube"}}),
    ("above", {"a": {"type": "life"}, "b": {"type": "cube"}}), ("count", {"n": 3, "no_overlap": True})),
  [op_open("a", title="Plan", rect=(0, 0, 70, 20)), op_text("a", "1. wake\n2. code\n3. sleep"),
   op_open("b", "life", rect=(80, 0, 70, 20)), op_open("c", "cube", rect=(0, 24, 150, 22))])
G("hard", "Fix the typo in the Draft window so that it reads: the cat sat on the mat", "text",
  {"equals": "the cat sat on the mat", "sel": {"title": "Draft"}},
  [op_text("s", "the cat sat on the mat", "replace")],
  [op_open("s", title="Draft", rect=(10, 5, 60, 12)), op_text("s", "teh cat sat on the mat")])
G("hard", "Open four gradient windows as a 2x2 grid.", "all",
  C(("grid", {"rows": 2, "cols": 2, "sel": {"type": "gradient"}}), ("count", {"n": 4})),
  [op_open("a", "gradient", rect=(0, 0, 78, 23)), op_open("b", "gradient", rect=(80, 0, 78, 23)),
   op_open("c", "gradient", rect=(0, 24, 78, 23)), op_open("d", "gradient", rect=(80, 24, 78, 23))])
G("hard", "Put the windows One, Two and Three side by side in that order from left to right, not overlapping.", "all",
  C(("row", {"n": 3}), ("left_of", {"a": {"title": "One"}, "b": {"title": "Two"}}),
    ("left_of", {"a": {"title": "Two"}, "b": {"title": "Three"}})),
  [op_move("a", 0, 0, 50, 15), op_move("b", 52, 0, 50, 15), op_move("c", 104, 0, 50, 15)],
  [op_open("c", title="Three", rect=(2, 2, 50, 15)), op_open("a", title="One", rect=(30, 10, 50, 15)),
   op_open("b", title="Two", rect=(60, 20, 50, 15))])
G("hard", "Open a text editor titled Sign with HELLO in big slant letters, and a verse window to its right, "
  "not overlapping.", "all",
  C(("figlet", {"text": "HELLO", "font": "slant", "sel": {"title": "Sign"}}),
    ("left_of", {"a": {"title": "Sign"}, "b": {"type": "verse"}}), ("count", {"n": 2, "no_overlap": True})),
  [op_open("a", title="Sign", rect=(0, 0, 80, 20)), op_fig("a", "HELLO", "slant"),
   op_open("b", "verse", rect=(82, 0, 70, 20))])
G("hard", "Close every window except the Keep editor, then make Keep fill the left half of the desktop.", "all",
  C(("count", {"n": 1}), ("titled", {"title": "Keep", "type": "text_editor"}),
    ("region", {"sel": {"title": "Keep"}, "where": "left"}), ("size", {"sel": {"title": "Keep"}, "min_w": 70, "min_h": 40}),
    ("text", {"contains": "keep me", "sel": {"title": "Keep"}})),
  [{"op": "close", "win": "b"}, {"op": "close", "win": "c"}, {"op": "close", "win": "d"}, op_move("a", 0, 0, 80, 48)],
  [op_open("a", title="Keep", rect=(90, 20, 40, 10)), op_text("a", "keep me"), op_open("b", "life", rect=(0, 0, 40, 15)),
   op_open("c", "orbit", rect=(45, 0, 40, 15)), op_open("d", "cube", rect=(0, 20, 40, 15))])
G("hard", "Open text editors titled Ant, Bee and Cat, and a fourth titled Index that lists those three titles, "
  "one per line. No window may overlap another.", "all",
  C(("text", {"contains": ["Ant", "Bee", "Cat"], "sel": {"title": "Index"}, "min_lines": 3}),
    ("titled", {"title": "Ant"}), ("titled", {"title": "Bee"}), ("titled", {"title": "Cat"}),
    ("count", {"n": 4, "no_overlap": True})),
  [op_open("a", title="Ant", rect=(0, 0, 50, 15)), op_open("b", title="Bee", rect=(52, 0, 50, 15)),
   op_open("c", title="Cat", rect=(104, 0, 50, 15)), op_open("d", title="Index", rect=(0, 20, 50, 15)),
   op_text("d", "Ant\nBee\nCat")])
G("hard", "Move the Notes window to the top-left corner of the desktop without changing its size.", "all",
  C(("at", {"sel": {"title": "Notes"}, "x": 0, "y": 0}), ("size", {"sel": {"title": "Notes"}, "w": 44, "h": 13})),
  [op_move("a", 0, 0)], [op_open("a", title="Notes", rect=(100, 30, 44, 13)), op_text("a", "do not lose me")])
G("hard", "Bring the window titled Back to the front and type the word done into it.", "all",
  C(("focused", {"sel": {"title": "Back"}}), ("text", {"contains": "done", "sel": {"title": "Back"}}),
    ("text", {"sel": {"title": "Front"}, "absent_text": "done"})),
  [{"op": "focus", "win": "b"}, op_text("b", "done")],
  [op_open("b", title="Back", rect=(0, 0, 60, 20)), op_open("a", title="Front", rect=(70, 0, 60, 20))])
G("hard", "Open three Game of Life windows stacked in a column on the right half of the desktop.", "all",
  C(("column", {"n": 3, "sel": {"type": "life"}}), ("region", {"sel": {"type": "life"}, "where": "right"}),
    ("count", {"n": 3})),
  [op_open("a", "life", rect=(80, 0, 70, 15)), op_open("b", "life", rect=(80, 16, 70, 15)),
   op_open("c", "life", rect=(80, 32, 70, 15))])
G("hard", "Make a desk with a text editor titled Clock across the top half and two Game of Life windows "
  "side by side in the bottom half.", "all",
  C(("region", {"sel": {"title": "Clock"}, "where": "top"}), ("region", {"sel": {"type": "life"}, "where": "bottom"}),
    ("row", {"n": 2, "sel": {"type": "life"}}), ("count", {"n": 3, "no_overlap": True})),
  [op_open("a", title="Clock", rect=(0, 0, 158, 22)), op_open("b", "life", rect=(0, 25, 78, 22)),
   op_open("c", "life", rect=(80, 25, 78, 22))])
G("hard", "Lay out all five open windows so none of them overlap.", "count", {"n": 5, "no_overlap": True},
  [{"op": "tile"}],
  [op_open("a", title="A", rect=(0, 0, 60, 20)), op_open("b", "life", rect=(5, 3, 60, 20)),
   op_open("c", "cube", rect=(10, 6, 60, 20)), op_open("d", "orbit", rect=(15, 9, 60, 20)),
   op_open("e", "gradient", rect=(20, 12, 60, 20))])
G("hard", "Write a three line poem about snow in a text editor titled Snow, and put a gradient window above it.", "all",
  C(("text", {"contains": "snow", "sel": {"title": "Snow"}, "min_lines": 3, "max_lines": 3}),
    ("above", {"a": {"type": "gradient"}, "b": {"title": "Snow"}}), ("count", {"n": 2, "no_overlap": True})),
  [op_open("g", "gradient", rect=(0, 0, 80, 20)), op_open("a", title="Snow", rect=(0, 22, 80, 15)),
   op_text("a", "snow on the sill\nsnow in the street\nquiet everywhere")])
G("hard", "Rewrite the list in the Fruit window in reverse order, one item per line.", "text",
  {"equals": "cherry\nbanana\napple", "sel": {"title": "Fruit"}},
  [op_text("s", "cherry\nbanana\napple", "replace")],
  [op_open("s", title="Fruit", rect=(10, 5, 50, 12)), op_text("s", "apple\nbanana\ncherry")])
G("hard", "Open a text editor 40 wide and 10 tall in the bottom-right corner of the desktop.", "all",
  C(("size", {"sel": {"type": "text_editor"}, "w": 40, "h": 10}),
    ("region", {"sel": {"type": "text_editor"}, "where": "right"}),
    ("region", {"sel": {"type": "text_editor"}, "where": "bottom"})),
  [op_open("a", rect=(118, 38, 40, 10))])
G("hard", "Reorder the windows Red, Green and Blue so they read Red, Green, Blue from left to right in a row.", "all",
  C(("row", {"n": 3}), ("left_of", {"a": {"title": "Red"}, "b": {"title": "Green"}}),
    ("left_of", {"a": {"title": "Green"}, "b": {"title": "Blue"}})),
  [op_move("r", 0, 2), op_move("g", 52, 2), op_move("b", 104, 2)],
  [op_open("b", title="Blue", rect=(0, 2, 50, 15)), op_open("r", title="Red", rect=(52, 2, 50, 15)),
   op_open("g", title="Green", rect=(104, 2, 50, 15))])
G("hard", "Write WIB in big letters in a text editor titled Left and WOB in big letters in one titled Right, "
  "with Left to the left of Right and no overlap.", "all",
  C(("figlet", {"text": "WIB", "sel": {"title": "Left"}}), ("figlet", {"text": "WOB", "sel": {"title": "Right"}}),
    ("left_of", {"a": {"title": "Left"}, "b": {"title": "Right"}}), ("count", {"n": 2, "no_overlap": True})),
  [op_open("a", title="Left", rect=(0, 0, 75, 15)), op_fig("a", "WIB"),
   op_open("b", title="Right", rect=(80, 0, 75, 15)), op_fig("b", "WOB")])
G("hard", "Copy the text of the Source window into the Copy window, replacing what Copy holds.", "all",
  C(("text", {"equals": "seven blue herons", "sel": {"title": "Copy"}}),
    ("text", {"equals": "seven blue herons", "sel": {"title": "Source"}})),
  [op_text("b", "seven blue herons", "replace")],
  [op_open("a", title="Source", rect=(0, 0, 60, 12)), op_text("a", "seven blue herons"),
   op_open("b", title="Copy", rect=(70, 0, 60, 12)), op_text("b", "old words")])
G("hard", "Open an orbit window in the left half and a cube window in the right half, each at least 60 wide.", "all",
  C(("region", {"sel": {"type": "orbit"}, "where": "left"}), ("region", {"sel": {"type": "cube"}, "where": "right"}),
    ("size", {"sel": {"type": "orbit"}, "min_w": 60}), ("size", {"sel": {"type": "cube"}, "min_w": 60}),
    ("count", {"n": 2})),
  [op_open("a", "orbit", rect=(0, 0, 70, 30)), op_open("b", "cube", rect=(82, 0, 70, 30))])

Path(__file__).with_name("goals.jsonl").write_text("".join(json.dumps(g) + "\n" for g in goals))
from collections import Counter  # noqa: E402
print(len(goals), dict(Counter(g["category"] for g in goals)))
