"""WibWob-DOS command programs: the output language of the nano model, and the executor that runs them.

A program is a list of tokens; statements end with `;`. The model only has to say *what* (which windows,
which words, which arrangement); the executor does the geometry against the live /state, so a model of a few
hundred kilobytes never does arithmetic.

    open $a TYPE                      open a window, bind it to $a ($a..$h)
    title $a " words "                set its title (open with a title: put title right after open)
    write $a " line / line "          append text (/ is a line break)
    replace SEL " text "              replace the text
    figlet $a " WORD " FONT           big letters (FONT: standard slant small big banner ...)
    reverse SEL                       reverse the order of the lines
    copy SEL SEL                      copy the first window's text into the second (replacing)
    close SEL                         close every window SEL matches
    keep SEL                          close every window SEL does not match
    focus SEL                         bring the first match to the front
    layout [in REGION] ITEMS | ITEMS  rows of windows, top to bottom; each row left to right; fills the area
    tile | cascade                    the app's own tile and cascade
    fill SEL REGION                   resize to fill a region (left right top bottom topleft ... full)
    put SEL REGION                    keep the size, move into the region (corners, edges, center)
    size SEL W H                      W or H may be = (keep)
    move SEL X Y                      X or Y may be = (keep)

SEL is $a, or a bracketed selector: [ type T ] [ title " words " ] [ front ] [ only ] [ all ] [ text ]
[ narrower N ] [ wider N ]. ITEMS in layout are SELs; a multi-window SEL adds all its windows in z order.

Windows the program opens get a free slot at once (default size by type), so a program that never places
them still leaves no overlap.
"""
from __future__ import annotations

from dataclasses import dataclass, field

import json
import sys
from pathlib import Path

import httpx

TYPES = ["text_editor", "life", "cube", "orbit", "gradient", "test_pattern", "verse", "paint"]
REGIONS = ["left", "right", "top", "bottom", "topleft", "topright", "bottomleft", "bottomright", "center", "full"]
FONTS = ["standard", "slant", "small", "big", "banner", "block", "bubble", "digital", "lean", "mini", "script",
         "shadow", "smslant", "doom", "larry3d", "starwars"]
VARS = [f"${c}" for c in "abcdefgh"]
DEFAULT_SIZE = {"text_editor": (60, 16)}


class ProgramError(Exception):
    pass


@dataclass
class Rect:
    x: int
    y: int
    w: int
    h: int

    def overlaps(self, o: "Rect") -> bool:
        return self.x < o.x + o.w and o.x < self.x + self.w and self.y < o.y + o.h and o.y < self.y + self.h


# ---------------- parsing ----------------

def split_statements(tokens: list[str]) -> list[list[str]]:
    out, cur, in_str = [], [], False
    for t in tokens:
        if t == '"':
            in_str = not in_str
        if t == ";" and not in_str:
            if cur:
                out.append(cur)
            cur = []
        else:
            cur.append(t)
    if in_str:
        raise ProgramError("unclosed string")
    if cur:
        out.append(cur)
    return out


def read_string(toks: list[str], i: int) -> tuple[str, int]:
    if i >= len(toks) or toks[i] != '"':
        raise ProgramError(f"expected string at {toks[i:i + 3]}")
    j = toks.index('"', i + 1)
    words = toks[i + 1:j]
    lines, cur = [], []
    for w in words:
        if w == "/":
            lines.append(" ".join(cur)); cur = []
        else:
            cur.append(w)
    lines.append(" ".join(cur))
    return "\n".join(lines), j + 1


def detok(s: str) -> str:
    """Undo the tokenizer's splitting of punctuation: 'hello , world .' -> 'hello, world.'"""
    for p in [" ,", " .", " !", " ?", " :", " ;", " '", "' "]:
        s = s.replace(p, p.strip() if p != "' " else "'")
    return s


# ---------------- executor ----------------

@dataclass
class Executor:
    api: httpx.Client
    vars: dict[str, str] = field(default_factory=dict)
    log: list[str] = field(default_factory=list)

    # state helpers
    def state(self) -> dict:
        return self.api.get("/state").json()

    def area(self) -> tuple[int, int]:
        c = self.state().get("canvas") or {}
        return int(c.get("width", 160)), int(c.get("height", 49)) - 1

    def wins(self) -> list[dict]:
        return sorted(self.state().get("windows") or [], key=lambda w: w.get("z", 0))  # front first

    def rect_of(self, wid: str) -> Rect:
        for w in self.wins():
            if w["id"] == wid:
                r = w["rect"]
                return Rect(r["x"], r["y"], r["w"], r["h"])
        raise ProgramError(f"window {wid} is gone")

    # selectors
    def select(self, toks: list[str], i: int) -> tuple[list[str], int]:
        t = toks[i] if i < len(toks) else None
        if t in VARS:
            if t not in self.vars:
                raise ProgramError(f"{t} was never opened or found")
            return [self.vars[t]], i + 1
        if t != "[":
            raise ProgramError(f"expected selector at {toks[i:i + 3]}")
        j = i + 1
        kind = toks[j]
        ws = self.wins()
        if kind == "type":
            typ = toks[j + 1]; j += 2
            ids = [w["id"] for w in ws if w["type"] == typ]
        elif kind == "title":
            s, j = read_string(toks, j + 1)
            ids = [w["id"] for w in ws if (w.get("title") or "").strip().lower() == detok(s).strip().lower()]
        elif kind in ("front", "only"):
            ids = [ws[0]["id"]] if ws else []
            j += 1
        elif kind == "all":
            ids = [w["id"] for w in ws]; j += 1
        elif kind == "text":
            ids = [w["id"] for w in ws if w["type"] == "text_editor"
                   and str((w.get("props") or {}).get("content") or "").strip()]
            j += 1
        elif kind in ("narrower", "wider"):
            n = int(toks[j + 1]); j += 2
            ids = [w["id"] for w in ws if (w["rect"]["w"] < n if kind == "narrower" else w["rect"]["w"] > n)]
        else:
            raise ProgramError(f"unknown selector {kind}")
        if j >= len(toks) or toks[j] != "]":
            raise ProgramError("selector not closed")
        return ids, j + 1

    def one(self, toks, i) -> tuple[str, int]:
        ids, j = self.select(toks, i)
        if not ids:
            raise ProgramError(f"no window matches {' '.join(toks[i:j])}")
        return ids[0], j

    def need_editor(self, wid: str) -> None:
        w = next((x for x in self.wins() if x["id"] == wid), None)
        if not w or w["type"] != "text_editor":
            raise ProgramError(f"{wid} is not a text editor")

    def open_art(self, text: str, primer_only: bool = False) -> str:
        """Open the artwork that best fits the words: a primer window, or a text window holding a jgs piece."""
        sys.path.insert(0, str(Path(__file__).resolve().parent))
        import art
        if not hasattr(Executor, "_pickers"):
            cat = art.catalogue()
            Executor._pickers = (art.Picker(cat), art.Picker([e for e in cat if e["kind"] == "primer"]))
        picker = Executor._pickers[1 if primer_only else 0]
        used = getattr(self, "_art_used", set())
        e = picker.pick(text, used)
        self._art_used = used | {e["id"]}
        r = self.free_slot(e["w"] + 2, e["h"] + 2)
        if e.get("app"):
            res = self.api.post("/menu/command", json={"command": "open_primer", "args": {
                "path": e["name"] + ".txt", "x": str(r.x), "y": str(r.y), "w": str(r.w), "h": str(r.h), "want_id": "1"}})
            res.raise_for_status()
            return json.loads(res.json()["result"])["id"]
        res = self.api.post("/windows", json={"type": "text_editor", "title": e["title"] + (" (jgs)" if e["kind"] == "jgs" else ""),
                                              "rect": {"x": r.x, "y": r.y, "w": r.w, "h": r.h}})
        res.raise_for_status()
        wid = res.json()["id"]
        self.api.post(f"/windows/{wid}/send_text", json={"content": e["art"], "mode": "replace"}).raise_for_status()
        return wid

    # geometry
    def region_rect(self, region: str) -> Rect:
        W, H = self.area()
        hw, hh = W // 2, H // 2
        return {"left": Rect(0, 0, hw, H), "right": Rect(hw, 0, W - hw, H), "top": Rect(0, 0, W, hh),
                "bottom": Rect(0, hh, W, H - hh), "topleft": Rect(0, 0, hw, hh), "topright": Rect(hw, 0, W - hw, hh),
                "bottomleft": Rect(0, hh, hw, H - hh), "bottomright": Rect(hw, hh, W - hw, H - hh),
                "center": Rect(0, 0, W, H), "full": Rect(0, 0, W, H)}[region]

    def move(self, wid: str, r: Rect) -> None:
        self.api.post(f"/windows/{wid}/move", json={"x": r.x, "y": r.y, "w": r.w, "h": r.h}).raise_for_status()

    def free_slot(self, w: int, h: int) -> Rect:
        W, H = self.area()
        taken = [Rect(**x["rect"]) for x in self.wins()]
        for ww, hh in [(w, h), (w * 2 // 3, h * 2 // 3), (w // 2, h // 2), (24, 8)]:
            ww, hh = min(ww, W), min(hh, H)
            for y in range(0, H - hh + 1):
                for x in range(0, W - ww + 1, 2):
                    r = Rect(x, y, ww, hh)
                    if not any(r.overlaps(t) for t in taken):
                        return r
        return Rect(0, 0, min(w, W), min(h, H))

    def layout(self, rows: list[list[str]], area: Rect) -> None:
        rows = [r for r in rows if r]
        if not rows:
            raise ProgramError("empty layout")
        rh = area.h // len(rows)
        for ri, row in enumerate(rows):
            y = area.y + ri * rh
            h = rh if ri < len(rows) - 1 else area.h - ri * rh
            cw = area.w // len(row)
            for ci, wid in enumerate(row):
                x = area.x + ci * cw
                w = cw if ci < len(row) - 1 else area.w - ci * cw
                self.move(wid, Rect(x, y, w, h))

    # statements
    def run(self, tokens: list[str]) -> None:
        for st in split_statements(tokens):
            self.step(st)
            self.log.append(" ".join(st))

    def step(self, t: list[str]) -> None:
        op = t[0]
        if op == "open":
            var, typ = t[1], t[2]
            if var not in VARS or typ not in TYPES:
                raise ProgramError(f"bad open {t[:3]}")
            body: dict = {"type": typ}
            rest = t[3:]
            if rest[:1] == ["title"]:
                s, _ = read_string(rest, 1)
                body["title"] = detok(s)
            w, h = DEFAULT_SIZE.get(typ, (50, 16))
            r = self.free_slot(w, h)
            body["rect"] = {"x": r.x, "y": r.y, "w": r.w, "h": r.h}
            res = self.api.post("/windows", json=body)
            res.raise_for_status()
            self.vars[var] = res.json()["id"]
        elif op in ("picture", "primer"):
            var = t[1]
            if var not in VARS:
                raise ProgramError(f"bad {op} {t[:2]}")
            s, _ = read_string(t, 2)
            self.vars[var] = self.open_art(detok(s), primer_only=op == "primer")
        elif op == "find":
            ids, _ = self.select(t, 2)
            if not ids:
                raise ProgramError(f"find: nothing matches {' '.join(t[2:])}")
            self.vars[t[1]] = ids[0]
        elif op in ("write", "replace"):
            wid, j = self.one(t, 1)
            self.need_editor(wid)
            s, _ = read_string(t, j)
            self.api.post(f"/windows/{wid}/send_text", json={"content": detok(s),
                          "mode": "append" if op == "write" else "replace"}).raise_for_status()
        elif op == "figlet":
            wid, j = self.one(t, 1)
            self.need_editor(wid)
            s, j = read_string(t, j)
            font = t[j] if j < len(t) else "standard"
            self.api.post(f"/windows/{wid}/send_figlet", json={"text": s, "font": font}).raise_for_status()
        elif op == "reverse":
            wid, _ = self.one(t, 1)
            w = next(x for x in self.wins() if x["id"] == wid)
            lines = [ln for ln in str((w.get("props") or {}).get("content") or "").split("\n") if ln.strip()]
            self.api.post(f"/windows/{wid}/send_text", json={"content": "\n".join(reversed(lines)),
                          "mode": "replace"}).raise_for_status()
        elif op == "copy":
            src, j = self.one(t, 1)
            dst, _ = self.one(t, j)
            w = next(x for x in self.wins() if x["id"] == src)
            text = str((w.get("props") or {}).get("content") or "")
            self.api.post(f"/windows/{dst}/send_text", json={"content": text, "mode": "replace"}).raise_for_status()
        elif op == "close":
            ids, _ = self.select(t, 1)
            for wid in ids:
                self.api.post(f"/windows/{wid}/close", json={})
        elif op == "keep":
            ids, _ = self.select(t, 1)
            for w in self.wins():
                if w["id"] not in ids:
                    self.api.post(f"/windows/{w['id']}/close", json={})
        elif op == "focus":
            wid, _ = self.one(t, 1)
            self.api.post(f"/windows/{wid}/focus", json={}).raise_for_status()
        elif op in ("tile", "cascade"):
            self.api.post(f"/windows/{op}", json={}).raise_for_status()
        elif op == "layout":
            j = 1
            area = self.region_rect("full")
            if t[j:j + 1] == ["in"]:
                area = self.region_rect(t[j + 1]); j += 2
            rows, cur, seen = [], [], set()
            while j < len(t):
                if t[j] == "|":
                    rows.append(cur); cur = []; j += 1
                    continue
                ids, j = self.select(t, j)
                for wid in ids:
                    if wid not in seen:
                        cur.append(wid); seen.add(wid)
            rows.append(cur)
            self.layout(rows, area)
        elif op in ("fill", "put"):
            ids, j = self.select(t, 1)
            reg = self.region_rect(t[j])
            for wid in ids:
                if op == "fill":
                    self.move(wid, reg)
                else:
                    r = self.rect_of(wid)
                    w, h = min(r.w, reg.w), min(r.h, reg.h)
                    x = {"left": reg.x, "topleft": reg.x, "bottomleft": reg.x}.get(t[j], reg.x + reg.w - w)
                    y = {"top": reg.y, "topleft": reg.y, "topright": reg.y}.get(t[j], reg.y + reg.h - h)
                    if t[j] in ("center", "full"):
                        x, y = reg.x + (reg.w - w) // 2, reg.y + (reg.h - h) // 2
                    if t[j] in ("left", "right"):
                        y = r.y if r.y + h <= reg.y + reg.h else reg.y
                    if t[j] in ("top", "bottom"):
                        x = r.x if r.x + w <= reg.x + reg.w else reg.x
                    self.move(wid, Rect(x, y, w, h))
        elif op in ("size", "move"):
            ids, j = self.select(t, 1)
            a, b = t[j], t[j + 1]
            W, H = self.area()
            for wid in ids:
                r = self.rect_of(wid)
                if op == "size":
                    r.w = r.w if a == "=" else min(int(a), W)
                    r.h = r.h if b == "=" else min(int(b), H)
                    r.x, r.y = min(r.x, W - r.w), min(r.y, H - r.h)
                else:
                    r.x = r.x if a == "=" else int(a)
                    r.y = r.y if b == "=" else int(b)
                self.move(wid, r)
        else:
            raise ProgramError(f"unknown statement {op}")


def tokenize_program(s: str) -> list[str]:
    return s.replace(";", " ; ").split()


def run_program(api: httpx.Client, program: str | list[str]) -> tuple[bool, str]:
    toks = tokenize_program(program) if isinstance(program, str) else program
    ex = Executor(api)
    try:
        ex.run(toks)
        return True, "ok"
    except (ProgramError, ValueError, IndexError, KeyError, StopIteration, httpx.HTTPError) as e:
        return False, f"{type(e).__name__}: {e} (after {len(ex.log)} statements)"


# ---------------- grammar for constrained decoding ----------------
OPS = ["open", "picture", "primer", "find", "write", "replace", "figlet", "reverse", "copy", "close", "keep", "focus", "layout", "tile",
       "cascade", "fill", "put", "size", "move"]
SEL_KINDS = ["type", "title", "front", "only", "all", "text", "narrower", "wider"]
END = "</s>"


def _is(*ws):
    s = set(ws)
    return lambda t: t in s


def grammar():
    """Coroutine: `pred = g.send(token)`; each pred says which next tokens keep the program valid.
    Prime with next(g). Programs it accepts always parse in Executor (variables are opened before use)."""
    defined: list[str] = []
    editors: set[str] = set()  # variables known to hold a text editor (find binds an unknown type)

    def sel(text_only=False):
        ok_vars = editors if text_only else defined
        t = yield (lambda x: x in ok_vars or x == "[")
        if t != "[":
            return
        k = yield (_is("type", "title", "only", "front", "text") if text_only else _is(*SEL_KINDS))
        if k == "type":
            yield (_is("text_editor") if text_only else _is(*TYPES))
        elif k == "title":
            yield from string()
        elif k in ("narrower", "wider"):
            yield str.isdigit
        yield _is("]")

    def string():
        yield _is('"')
        n = 0
        while True:
            t = yield (lambda x, n=n: (x not in ('"', ";", END)) or (x == '"' and n > 0))
            if t == '"':
                return
            n += 1

    def num():
        yield (lambda x: x.isdigit() or x == "=")

    first = True
    while True:
        op = yield (lambda x, f=first: x in OPS or (x == END and not f))
        if op == END:
            while True:
                yield lambda x: False
        first = False
        if op in ("picture", "primer"):
            v = VARS[len(defined)] if len(defined) < len(VARS) else None
            yield _is(v)
            yield from string()
            defined.append(v)
        elif op in ("open", "find"):
            v = VARS[len(defined)] if len(defined) < len(VARS) else None
            yield _is(v)
            if op == "open":
                typ = yield _is(*TYPES)
                t = yield _is("title", ";", END)
                defined.append(v)
                if typ == "text_editor":
                    editors.add(v)
                if t == "title":
                    yield from string()
                else:
                    if t == END:
                        while True:
                            yield lambda x: False
                    continue
            else:
                yield from sel()
                defined.append(v)
                editors.add(v)
        elif op in ("write", "replace"):
            yield from sel(True); yield from string()
        elif op == "figlet":
            yield from sel(True); yield from string(); yield _is(*FONTS)
        elif op == "reverse":
            yield from sel(True)
        elif op in ("close", "keep", "focus"):
            yield from sel()
        elif op == "copy":
            yield from sel(True); yield from sel(True)
        elif op in ("tile", "cascade"):
            pass
        elif op in ("fill", "put"):
            yield from sel(); yield _is(*REGIONS)
        elif op in ("size", "move"):
            yield from sel(); yield from num(); yield from num()
        elif op == "layout":
            t = yield (lambda x: x == "in" or x in defined or x == "[")
            if t == "in":
                yield _is("left", "right", "top", "bottom")
                t = yield (lambda x: x in defined or x == "[")
            # first item: t already read
            if t == "[":
                k = yield _is(*SEL_KINDS)
                if k == "type":
                    yield _is(*TYPES)
                elif k == "title":
                    yield from string()
                elif k in ("narrower", "wider"):
                    yield str.isdigit
                yield _is("]")
            last_bar = False
            while True:
                t = yield (lambda x, lb=last_bar: x in defined or x == "[" or (not lb and x in ("|", ";", END)))
                if t in (";", END):
                    if t == END:
                        while True:
                            yield lambda x: False
                    break
                if t == "|":
                    last_bar = True
                    continue
                last_bar = False
                if t == "[":
                    k = yield _is(*SEL_KINDS)
                    if k == "type":
                        yield _is(*TYPES)
                    elif k == "title":
                        yield from string()
                    elif k in ("narrower", "wider"):
                        yield str.isdigit
                    yield _is("]")
            continue
        t = yield _is(";", END)
        if t == END:
            while True:
                yield lambda x: False


class Constraint:
    """Feeds tokens to the grammar and answers which next tokens are allowed."""

    def __init__(self):
        self.g = grammar()
        self.pred = next(self.g)

    def ok(self, tok: str) -> bool:
        return self.pred(tok)

    def feed(self, tok: str) -> None:
        self.pred = self.g.send(tok)
