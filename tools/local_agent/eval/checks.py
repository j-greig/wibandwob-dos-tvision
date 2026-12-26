"""Deterministic verifiers for the local-agent eval.

Each check is check(state, **args) -> (ok: bool, reason: str). `state` is the JSON from
GET /state (keys: windows[], canvas{width,height}). Checks read only that state; no model judging.

Geometry: windows are placed in cells on the canvas (160x49 in the eval instance; the usable
height is canvas.height - 1, the same area `tile` fills). Every check also requires all windows
to lie inside that area unless called with inbounds=False. Checks that talk about layout also
require that the matched windows do not overlap.

A selector is a dict: {"type": "life"}, {"title": "Notes"}, {"title_contains": "Not"},
or both. An empty selector matches every window.
"""
from __future__ import annotations

import json
from pathlib import Path
from typing import Callable

Result = tuple[bool, str]


# ---------- helpers ----------

def _area(state: dict) -> tuple[int, int]:
    c = state.get("canvas") or {}
    return int(c.get("width", 160)), int(c.get("height", 49)) - 1


def _wins(state: dict) -> list[dict]:
    return list(state.get("windows") or [])


def _match(w: dict, sel: dict | None) -> bool:
    sel = sel or {}
    if "type" in sel and w.get("type") != sel["type"]:
        return False
    t = (w.get("title") or "")
    if "title" in sel and t.strip().lower() != str(sel["title"]).strip().lower():
        return False
    if "title_contains" in sel and str(sel["title_contains"]).lower() not in t.lower():
        return False
    return True


def _sel(state: dict, sel: dict | None) -> list[dict]:
    return [w for w in _wins(state) if _match(w, sel)]


def _r(w: dict) -> tuple[int, int, int, int]:
    r = w["rect"]
    return r["x"], r["y"], r["w"], r["h"]


def _fmt(sel: dict | None) -> str:
    return str(sel or "any window")


def _inside(state: dict, ws: list[dict]) -> Result:
    W, H = _area(state)
    for w in ws:
        x, y, ww, hh = _r(w)
        if x < 0 or y < 0 or ww < 1 or hh < 1 or x + ww > W or y + hh > H:
            return False, f"{w['id']} ({w['type']}) rect {x},{y} {ww}x{hh} is outside the {W}x{H} desktop"
    return True, "inside"


def _overlap(ws: list[dict]) -> Result:
    for i, a in enumerate(ws):
        ax, ay, aw, ah = _r(a)
        for b in ws[i + 1:]:
            bx, by, bw, bh = _r(b)
            if ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah:
                return False, f"{a['id']} and {b['id']} overlap"
    return True, "no overlap"


def _guard(state: dict, inbounds: bool, ws: list[dict] | None = None) -> Result:
    if not inbounds:
        return True, ""
    return _inside(state, _wins(state) if ws is None else ws)


def _content(w: dict) -> str:
    return str((w.get("props") or {}).get("content") or "")


# ---------- checks ----------

def empty(state: dict, **_) -> Result:
    n = len(_wins(state))
    return (n == 0, "desktop is empty" if n == 0 else f"{n} windows still open")


def count(state: dict, n: int | None = None, min: int | None = None, max: int | None = None,
          sel: dict | None = None, inbounds: bool = True, no_overlap: bool = False) -> Result:
    ws = _sel(state, sel)
    k = len(ws)
    if n is not None and k != n:
        return False, f"{k} windows match {_fmt(sel)}, want exactly {n}"
    if min is not None and k < min:
        return False, f"{k} windows match {_fmt(sel)}, want at least {min}"
    if max is not None and k > max:
        return False, f"{k} windows match {_fmt(sel)}, want at most {max}"
    ok, why = _guard(state, inbounds)
    if not ok:
        return ok, why
    if no_overlap:
        ok, why = _overlap(ws)
        if not ok:
            return ok, why
    return True, f"{k} windows match {_fmt(sel)}"


def types(state: dict, types: list[str], exact: bool = True, inbounds: bool = True,
          no_overlap: bool = False) -> Result:
    have = sorted(w["type"] for w in _wins(state))
    want = sorted(types)
    if exact:
        if have != want:
            return False, f"window types are {have}, want {want}"
    else:
        rest = list(have)
        for t in want:
            if t in rest:
                rest.remove(t)
            else:
                return False, f"no {t} window; have {have}"
    ok, why = _guard(state, inbounds)
    if not ok:
        return ok, why
    if no_overlap:
        ok, why = _overlap(_wins(state))
        if not ok:
            return ok, why
    return True, f"types {have}"


def absent(state: dict, sel: dict) -> Result:
    ws = _sel(state, sel)
    return (not ws, f"no window matches {_fmt(sel)}" if not ws
            else f"{len(ws)} window(s) still match {_fmt(sel)}: {[w['id'] for w in ws]}")


def titled(state: dict, title: str, type: str | None = None, inbounds: bool = True) -> Result:
    sel = {"title": title, **({"type": type} if type else {})}
    ws = _sel(state, sel)
    if not ws:
        return False, f"no window with title {title!r}" + (f" and type {type}" if type else "") + \
            f"; titles are {[w.get('title') for w in _wins(state)]}"
    ok, why = _guard(state, inbounds)
    return (ok, why) if not ok else (True, f"window titled {title!r} found")


def text(state: dict, contains: list[str] | str = (), sel: dict | None = None,
         min_lines: int | None = None, max_lines: int | None = None, ci: bool = True,
         equals: str | None = None, absent_text: list[str] | str = (), inbounds: bool = True) -> Result:
    """Some matching text_editor window holds the text. The substrings must all be in one window."""
    if isinstance(contains, str):
        contains = [contains]
    if isinstance(absent_text, str):
        absent_text = [absent_text]
    sel = {"type": "text_editor", **(sel or {})}
    ws = _sel(state, sel)
    if not ws:
        return False, f"no text_editor window matches {_fmt(sel)}"
    why_last = ""
    for w in ws:
        body = _content(w)
        hay = body.lower() if ci else body
        if equals is not None:
            if body.strip() != equals.strip():
                why_last = f"{w['id']} content {body[:60]!r} != {equals!r}"
                continue
        miss = [s for s in contains if (s.lower() if ci else s) not in hay]
        if miss:
            why_last = f"{w['id']} content {body[:60]!r} lacks {miss}"
            continue
        bad = [s for s in absent_text if (s.lower() if ci else s) in hay]
        if bad:
            why_last = f"{w['id']} content still holds {bad}"
            continue
        lines = [ln for ln in body.split("\n") if ln.strip()]
        if min_lines is not None and len(lines) < min_lines:
            why_last = f"{w['id']} has {len(lines)} non-empty lines, want >= {min_lines}"
            continue
        if max_lines is not None and len(lines) > max_lines:
            why_last = f"{w['id']} has {len(lines)} non-empty lines, want <= {max_lines}"
            continue
        ok, why = _guard(state, inbounds)
        return (ok, why) if not ok else (True, f"{w['id']} holds the text")
    return False, why_last


def figlet(state: dict, text: str, font: str | None = None, sel: dict | None = None,
           inbounds: bool = True) -> Result:
    """A text_editor window has a figlet_history entry with this text (and font if given)."""
    sel = {"type": "text_editor", **(sel or {})}
    for w in _sel(state, sel):
        for h in (w.get("props") or {}).get("figlet_history") or []:
            if str(h.get("text", "")).strip().lower() == text.strip().lower() and \
                    (font is None or h.get("font") == font):
                ok, why = _guard(state, inbounds)
                return (ok, why) if not ok else (True, f"{w['id']} has figlet {text!r}")
    return False, f"no figlet {text!r}" + (f" in font {font}" if font else "") + f" in {_fmt(sel)}"


def row(state: dict, n: int, sel: dict | None = None, tol: int = 1) -> Result:
    """n matching windows side by side: same top edge, left to right, none overlapping."""
    ws = sorted(_sel(state, sel), key=lambda w: _r(w)[0])
    if len(ws) != n:
        return False, f"{len(ws)} windows match {_fmt(sel)}, want {n}"
    ys = [_r(w)[1] for w in ws]
    if max(ys) - min(ys) > tol:
        return False, f"tops differ: {ys}"
    for a, b in zip(ws, ws[1:]):
        if _r(a)[0] + _r(a)[2] > _r(b)[0]:
            return False, f"{a['id']} runs into {b['id']}"
    ok, why = _inside(state, _wins(state))
    return (ok, why) if not ok else (True, f"{n} windows in a row")


def column(state: dict, n: int, sel: dict | None = None, tol: int = 1) -> Result:
    ws = sorted(_sel(state, sel), key=lambda w: _r(w)[1])
    if len(ws) != n:
        return False, f"{len(ws)} windows match {_fmt(sel)}, want {n}"
    xs = [_r(w)[0] for w in ws]
    if max(xs) - min(xs) > tol:
        return False, f"left edges differ: {xs}"
    for a, b in zip(ws, ws[1:]):
        if _r(a)[1] + _r(a)[3] > _r(b)[1]:
            return False, f"{a['id']} runs into {b['id']}"
    ok, why = _inside(state, _wins(state))
    return (ok, why) if not ok else (True, f"{n} windows in a column")


def grid(state: dict, rows: int, cols: int, sel: dict | None = None, tol: int = 1) -> Result:
    """rows*cols matching windows on a grid: `rows` distinct tops, `cols` distinct lefts, no overlap."""
    ws = _sel(state, sel)
    if len(ws) != rows * cols:
        return False, f"{len(ws)} windows match {_fmt(sel)}, want {rows * cols}"

    def clusters(vals: list[int]) -> int:
        vals = sorted(vals)
        k, last = 0, None
        for v in vals:
            if last is None or v - last > tol:
                k += 1
            last = v
        return k

    ky, kx = clusters([_r(w)[1] for w in ws]), clusters([_r(w)[0] for w in ws])
    if (ky, kx) != (rows, cols):
        return False, f"layout has {ky} rows and {kx} columns, want {rows}x{cols}"
    ok, why = _overlap(ws)
    if not ok:
        return ok, why
    ok, why = _inside(state, _wins(state))
    return (ok, why) if not ok else (True, f"{rows}x{cols} grid")


def left_of(state: dict, a: dict, b: dict) -> Result:
    """Window a lies wholly to the left of window b (a's right edge <= b's left edge)."""
    wa, wb = _sel(state, a), _sel(state, b)
    if len(wa) != 1 or len(wb) != 1:
        return False, f"{len(wa)} windows match {_fmt(a)}, {len(wb)} match {_fmt(b)}; want one each"
    xa, _, wa_w, _ = _r(wa[0])
    xb = _r(wb[0])[0]
    if xa + wa_w > xb:
        return False, f"{wa[0]['id']} ends at x={xa + wa_w}, {wb[0]['id']} starts at x={xb}"
    ok, why = _inside(state, _wins(state))
    return (ok, why) if not ok else (True, "a is left of b")


def above(state: dict, a: dict, b: dict) -> Result:
    wa, wb = _sel(state, a), _sel(state, b)
    if len(wa) != 1 or len(wb) != 1:
        return False, f"{len(wa)} windows match {_fmt(a)}, {len(wb)} match {_fmt(b)}; want one each"
    ya, ha = _r(wa[0])[1], _r(wa[0])[3]
    if ya + ha > _r(wb[0])[1]:
        return False, f"{wa[0]['id']} ends at y={ya + ha}, {wb[0]['id']} starts at y={_r(wb[0])[1]}"
    ok, why = _inside(state, _wins(state))
    return (ok, why) if not ok else (True, "a is above b")


def region(state: dict, sel: dict, where: str, inbounds: bool = True) -> Result:
    """Every matching window (at least one) lies wholly in the left, right, top or bottom half."""
    ws = _sel(state, sel)
    if not ws:
        return False, f"no window matches {_fmt(sel)}"
    W, H = _area(state)
    for w in ws:
        x, y, ww, hh = _r(w)
        good = {"left": x + ww <= W // 2 + 1, "right": x >= W // 2 - 1,
                "top": y + hh <= H // 2 + 1, "bottom": y >= H // 2 - 1}[where]
        if not good:
            return False, f"{w['id']} rect {x},{y} {ww}x{hh} is not in the {where} half of {W}x{H}"
    ok, why = _guard(state, inbounds)
    return (ok, why) if not ok else (True, f"in the {where} half")


def size(state: dict, sel: dict, w: int | None = None, h: int | None = None,
         min_w: int | None = None, min_h: int | None = None, tol: int = 0) -> Result:
    ws = _sel(state, sel)
    if len(ws) != 1:
        return False, f"{len(ws)} windows match {_fmt(sel)}, want one"
    _, _, ww, hh = _r(ws[0])
    if w is not None and abs(ww - w) > tol:
        return False, f"width {ww}, want {w}"
    if h is not None and abs(hh - h) > tol:
        return False, f"height {hh}, want {h}"
    if min_w is not None and ww < min_w:
        return False, f"width {ww}, want >= {min_w}"
    if min_h is not None and hh < min_h:
        return False, f"height {hh}, want >= {min_h}"
    ok, why = _inside(state, _wins(state))
    return (ok, why) if not ok else (True, f"size {ww}x{hh}")


def at(state: dict, sel: dict, x: int | None = None, y: int | None = None, tol: int = 1) -> Result:
    ws = _sel(state, sel)
    if len(ws) != 1:
        return False, f"{len(ws)} windows match {_fmt(sel)}, want one"
    wx, wy, _, _ = _r(ws[0])
    if x is not None and abs(wx - x) > tol:
        return False, f"x={wx}, want {x}"
    if y is not None and abs(wy - y) > tol:
        return False, f"y={wy}, want {y}"
    ok, why = _inside(state, _wins(state))
    return (ok, why) if not ok else (True, f"at {wx},{wy}")


def cascade(state: dict, n: int) -> Result:
    """n windows with strictly stepping top-left corners (front window furthest in)."""
    ws = sorted(_wins(state), key=lambda w: -w.get("z", 0))  # back to front
    if len(ws) != n:
        return False, f"{len(ws)} windows, want {n}"
    for a, b in zip(ws, ws[1:]):
        if not (_r(b)[0] > _r(a)[0] and _r(b)[1] > _r(a)[1]):
            return False, f"{b['id']} does not step right and down from {a['id']}"
    ok, why = _inside(state, ws)
    return (ok, why) if not ok else (True, f"{n} windows cascaded")


def focused(state: dict, sel: dict) -> Result:
    """The matching window (exactly one) is the front window."""
    ws = _sel(state, sel)
    if len(ws) != 1:
        return False, f"{len(ws)} windows match {_fmt(sel)}, want one"
    w = ws[0]
    front = min(_wins(state), key=lambda x: x.get("z", 0))
    if front["id"] != w["id"] or not w.get("focused"):
        return False, f"front window is {front['id']} ({front['type']}), not {w['id']}"
    return True, f"{w['id']} is in front"


def _primer_name(w: dict) -> str | None:
    path = (w.get("props") or {}).get("path") or (w.get("props") or {}).get("primer_path")
    return Path(str(path)).stem if path else None


def _primer_tags() -> dict:
    """Curated tags from every module's primer-tags.json, read at check time so goals name no private art."""
    root = Path(__file__).resolve().parents[3]
    tags: dict = {}
    for f in sorted(root.glob("modules*/*/primer-tags.json")):
        try:
            tags.update(json.loads(f.read_text()))
        except (OSError, ValueError):
            pass
    return tags


def _visible(w: dict, others: list[dict]) -> float:
    """Fraction of w's cells not covered by windows in front of it (lower z is in front)."""
    x, y, ww, hh = _r(w)
    front = [_r(o) for o in others if o is not w and o.get("z", 0) < w.get("z", 0)]
    shown = sum(1 for cy in range(y, y + hh) for cx in range(x, x + ww)
                if not any(ox <= cx < ox + ow and oy <= cy < oy + oh for ox, oy, ow, oh in front))
    return shown / max(ww * hh, 1)


def primers(state: dict, names: list[str] | None = None, tags_any: list[str] | None = None,
            min: int | None = None, max: int | None = None, no_overlap: bool = False,
            no_overlap_all: bool = False, overlap: bool = False, min_visible: float | None = None,
            inbounds: bool = True) -> Result:
    """Primer windows (props.path set). names: the exact set of primer names. tags_any: every primer has
    one of these curated tags. min/max: primer count. no_overlap: primers do not overlap each other;
    no_overlap_all: no window overlaps any other; overlap: at least one primer pair overlaps;
    min_visible: each primer keeps this fraction of its cells uncovered."""
    ws = [w for w in _wins(state) if _primer_name(w)]
    got = sorted(_primer_name(w) for w in ws)
    if names is not None and got != sorted(names):
        return False, f"primers {got}, wanted exactly {sorted(names)}"
    if tags_any:
        tags = _primer_tags()
        want = {t.lower() for t in tags_any}
        off = [n for n in got if not want & {str(t).lower() for t in tags.get(n, {}).get("tags", [])}]
        if off:
            return False, f"primers {off} have none of the tags {sorted(want)}"
    if min is not None and len(ws) < min:
        return False, f"{len(ws)} primers, wanted at least {min}"
    if max is not None and len(ws) > max:
        return False, f"{len(ws)} primers, wanted at most {max}"
    if no_overlap:
        ok, why = _overlap(ws)
        if not ok:
            return False, why
    if no_overlap_all:
        ok, why = _overlap(_wins(state))
        if not ok:
            return False, why
    if overlap and _overlap(ws)[0]:
        return False, "no two primers overlap; the goal asked for overlap"
    if min_visible is not None:
        low = [(_primer_name(w), round(_visible(w, ws), 2)) for w in ws if _visible(w, ws) < min_visible]
        if low:
            return False, f"primers less than {min_visible:.0%} visible: {low}"
    ok, why = _guard(state, inbounds, ws)
    if not ok:
        return False, why
    return True, f"{len(ws)} primers: {got}"


def all_of(state: dict, parts: list[dict]) -> Result:
    """Every sub-check passes. parts: [{"check": name, "args": {...}}, ...]."""
    reasons = []
    for p in parts:
        ok, why = CHECKS[p["check"]](state, **p.get("args", {}))
        if not ok:
            return False, f"{p['check']}: {why}"
        reasons.append(f"{p['check']}: {why}")
    return True, "; ".join(reasons)


CHECKS: dict[str, Callable[..., Result]] = {
    "empty": empty, "count": count, "types": types, "absent": absent, "titled": titled,
    "text": text, "figlet": figlet, "row": row, "column": column, "grid": grid,
    "left_of": left_of, "above": above, "region": region, "size": size, "at": at,
    "cascade": cascade, "focused": focused, "primers": primers, "all": all_of,
}


def run_check(name: str, state: dict, args: dict | None = None) -> Result:
    """Run one named check; a crash inside a check is a failure with the error as the reason."""
    try:
        return CHECKS[name](state, **(args or {}))
    except Exception as e:  # noqa: BLE001
        return False, f"check {name} crashed: {type(e).__name__}: {e}"
