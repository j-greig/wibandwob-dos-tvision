"""The command language the nano model writes, as data. The model file carries this table (runtime.export), so the
desk's own reader (app/nano/grammar.cpp) and this one accept exactly the same programs and neither lists a word twice.

A program is statements parted by `;`. Each statement is a verb and a pattern:

    +v      a new window variable: $a, then $b ... $h        +e   the same, for a window known to hold text
    S       windows: a variable, or [ type T ] [ title " words " ] [ front ] [ only ] [ all ] [ text ] [ narrower N ] [ wider N ]
    E       one window that holds text: such a variable, or [ type text_editor ] [ title .. ] [ text ] [ front ] [ only ]
    s       words in quotes, / is a line break                D    a number            N    a number, or = for "as it is"
    @set    one word of a set below                            ?t   nothing, or: title " words "
    L       rows of windows, top to bottom, parted by |; may start with: in left|right|top|bottom

The model says what (which windows, which words, which arrangement); the desk works out where. So a model of a few
hundred kilobytes never does arithmetic.
"""
from __future__ import annotations

SETS = {
    "types": ["text_editor", "life", "cube", "orbit", "gradient", "test_pattern", "verse", "paint",
              "mycelium", "torus", "blocks", "snake", "quadra", "rogue", "tr808", "synth", "tracker", "board", "feed",
              "garden", "terminal", "browser", "gallery", "find"],
    "regions": ["left", "right", "top", "bottom", "topleft", "topright", "bottomleft", "bottomright", "center", "full"],
    "sides": ["left", "right"],
    "halves": ["left", "right", "top", "bottom"],
    "fonts": ["standard", "slant", "small", "big", "banner", "block", "script", "shadow", "mini", "lean"],
    "jobs": ["tidy", "tests", "apps", "index"],
    "tape": ["start", "stop"],
    "skies": ["rain", "snow", "drizzle", "clear"],
}
VERBS = {
    "open": "+v @types ?t", "picture": "+v s", "primer": "+v s", "find": "+e S",
    "write": "E s", "replace": "E s", "figlet": "E s @fonts", "reverse": "E", "copy": "E E",
    "close": "S", "keep": "S", "focus": "S", "layout": "L", "tile": "", "cascade": "",
    "fill": "S @regions", "put": "S @regions", "size": "S N N", "move": "S N N",
    "app": "+v s", "search": "s", "post": "s", "say": "s", "send": "s @sides", "later": "@jobs D D",
    "record": "@tape", "weather": "@skies", "undo": "",
}
SEL_KINDS = ["type", "title", "front", "only", "all", "text", "narrower", "wider"]
VARS = ["$" + c for c in "abcdefgh"]
END = "</s>"
# Every word that belongs to the language itself. A copied word among them is not a copy to the model.
WORDS = list(dict.fromkeys(list(VERBS) + ["title", "in", "[", "]", "|", ";", '"', "/", "="] + SEL_KINDS + VARS +
                           [w for s in SETS.values() for w in s]))


def table() -> dict:
    return {"sets": SETS, "verbs": VERBS}


class Constraint:
    """Which words may come next. A stack of symbols: a pattern's own, and a few that only occur inside one."""
    NULLABLE = {"?t", "L*"}

    def __init__(self):
        self.stack = ["first"]
        self.vars: list[str] = []
        self.texts: set[str] = set()
        self.new_type_pending = False

    def _takes(self, s: str, t: str) -> bool:
        if s in ("first", "verb"): return t in VERBS or (t == END and s == "verb")
        if s == "sep": return t in (";", END)
        if s in ("+v", "+e"): return len(self.vars) < len(VARS) and t == VARS[len(self.vars)]
        if s[0] == "@": return t in SETS[s[1:]]
        if s == "s": return t == '"'
        if s == "s1": return t not in ('"', ";", END)
        if s == "s2": return t not in (";", END)
        if s in ("S", "L1"): return t in self.vars or t == "["
        if s == "E": return t in self.texts or t == "["
        if s == "Sk": return t in SEL_KINDS
        if s == "Ek": return t in ("type", "title", "only", "front", "text")
        if s == "]": return t == "]"
        if s == "D": return t.isdigit()
        if s == "N": return t.isdigit() or t == "="
        if s == "?t": return t == "title"
        if s == "L": return t == "in" or self._takes("S", t)
        if s == "L*": return t == "|" or self._takes("S", t)
        if s == "text_editor": return t == "text_editor"
        return False

    def ok(self, t: str) -> bool:
        for s in reversed(self.stack):
            if self._takes(s, t):
                return True
            if s not in self.NULLABLE:
                return False
        return False

    def feed(self, t: str) -> None:
        while self.stack and not self._takes(self.stack[-1], t) and self.stack[-1] in self.NULLABLE:
            self.stack.pop()
        if not self.stack or not self._takes(self.stack[-1], t):
            raise ValueError(f"{t!r} cannot come here")
        s = self.stack.pop()
        push = lambda *syms: self.stack.extend(reversed(syms))
        if s in ("first", "verb"):
            if t != END: push(*VERBS[t].split(), "sep")
        elif s == "sep":
            if t == ";": push("verb")
        elif s in ("+v", "+e"):
            self.vars.append(t)
            if s == "+e": self.texts.add(t)
        elif s == "@types":
            # only `open` names a type outside a selector, and its variable is the last one made
            if t == "text_editor" and (not self.stack or self.stack[-1] != "]"): self.texts.add(self.vars[-1])
        elif s == "s": push("s1")
        elif s == "s1": push("s2")
        elif s == "s2":
            if t != '"': push("s2")
        elif s in ("S", "E"):
            if t == "[": push(s + "k")
        elif s in ("Sk", "Ek"):
            args = {"type": ["@types" if s == "Sk" else "text_editor"], "title": ["s"], "narrower": ["D"], "wider": ["D"]}
            push(*args.get(t, []), "]")
        elif s == "?t": push("s")
        elif s in ("L", "L1", "L*"):
            if t == "in": push("@halves", "L1")
            elif t == "|": push("L1")
            elif t == "[": push("Sk", "L*")
            else: push("L*")


def valid(program: str) -> str:
    """"" for a program the language takes, else what is wrong with it."""
    con = Constraint()
    try:
        for t in program.replace(";", " ; ").split():
            con.feed(t)
        return "" if con.ok(END) else "it stops in the middle"
    except ValueError as e:
        return str(e)
