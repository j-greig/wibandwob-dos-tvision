# /// script
# requires-python = ">=3.11"
# dependencies = ["httpx"]
# ///
"""Local-model agent loop for WibWob-DOS.

A model served by llama-server (OpenAI-compatible /v1/chat/completions, started
with --jinja) drives the running WibWob-DOS API through flat verb_noun tools,
shaped like the Nemotron tool data (BOLT-DATA-STYLE.md): one id name (window_id),
flat x/y/w/h, one-sentence descriptions with prerequisites and failure cases.

Client-side tools: place_window (named slot), read_screen (screen as text),
finish_task (end), speak (macOS say, only with --speak).

Harness guarantees:
- after every step the model gets a "# CURRENT STATE" JSON block: desktop size,
  windows with owner (you/pre-existing), text summary, free space, overlaps;
- every rect sent to the API is clamped so the window stays on the desktop;
- finish_task is refused while (done_blockers): no successful read_screen since the last change
  (or none yet), a window is off the desktop, a window the agent opened overlaps another outside
  an approved layered layout, the goal asks for text and a text_editor the agent opened is empty,
  or fewer windows of a type are open than the goal asks for (extract_requirements: one model call
  reads the goal as data; an explicit require= wins).
- after finish_task succeeds no further tool call in the same reply is dispatched.

    uv run tools/local_agent/loop.py --goal "open a window and write a haiku in it"

Importable: run_goal(goal, api, llm, steps, think) -> dict (steps + final state).
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

import httpx

WINDOW_TYPES = ["text_editor", "test_pattern", "gradient", "life", "orbit", "cube", "verse", "paint"]
SLOTS = ["left", "right", "top", "bottom", "top-left", "top-right", "bottom-left", "bottom-right",
         "centre", "thirds-1", "thirds-2", "thirds-3", "full"]
MIN_W, MIN_H = 12, 5
LAYOUTS = ["row", "column", "grid", "cascade", "hero", "pyramid", "moodboard"]
PRIMER_LAYOUTS = [lay for lay in LAYOUTS if lay != "cascade"]
# Approved overlaps are per run: run_goal keeps a dict {frozenset({id_a, id_b}): {id_a: rect_a, id_b: rect_b}} filled
# when a layered layout (moodboard or overlap > 0) places windows. An approval lapses as soon as either
# window's rect differs from the approved one (moved, closed, re-laid out, id reused).
Approvals = dict[frozenset, dict[str, dict]]


def _wrap(idx: list[int], sizes, gap: int, limit: int, axis: int) -> list[list[int]]:
    """Greedy flex-wrap: fill a line along axis (0 = width, 1 = height) until it would pass limit."""
    lines, cur, used = [], [], 0
    for i in idx:
        need = sizes[i][axis] + (gap if cur else 0)
        if cur and used + need > limit:
            lines.append(cur); cur, used = [], 0; need = sizes[i][axis]
        cur.append(i); used += need
    return lines + ([cur] if cur else [])


def _pack_rows(rows, sizes, gap, align, x0, y0, bw, bh, out):
    rws = [sum(sizes[i][0] for i in r) + gap * (len(r) - 1) for r in rows]
    rhs = [max(sizes[i][1] for i in r) for r in rows]
    y = y0 + (bh - (sum(rhs) + gap * (len(rows) - 1))) // 2
    for r, rw, rh in zip(rows, rws, rhs):
        x = x0 + (bw - rw) // 2
        for i in r:
            w, h = sizes[i]
            dy = 0 if align == "top" else (rh - h if align == "bottom" else (rh - h) // 2)
            out[i] = {"x": x, "y": y + dy, "w": w, "h": h}
            x += w + gap
        y += rh + gap
    return max(rws), sum(rhs) + gap * (len(rows) - 1)


def _pack_cols(cols, sizes, gap, x0, y0, bw, bh, out):
    cws = [max(sizes[i][0] for i in c) for c in cols]
    chs = [sum(sizes[i][1] for i in c) + gap * (len(c) - 1) for c in cols]
    x = x0 + (bw - (sum(cws) + gap * (len(cols) - 1))) // 2
    for c, cw, ch in zip(cols, cws, chs):
        y = y0 + (bh - ch) // 2
        for i in c:
            w, h = sizes[i]
            out[i] = {"x": x, "y": y, "w": w, "h": h}  # a column shares its left edge
            y += h + gap
        x += cw + gap
    return sum(cws) + gap * (len(cols) - 1), max(chs)


def _fit_line(sizes: list[tuple[int, int]], gap: int, limit: int, axis: int, floor: int) -> list[tuple[int, int]]:
    """Shrink sizes along axis so one line fits in limit; unchanged when it already fits or cannot fit at floor."""
    total = sum(s[axis] for s in sizes) + gap * (len(sizes) - 1)
    room = limit - gap * (len(sizes) - 1)
    if total <= limit or room < floor * len(sizes):
        return sizes
    each = room // len(sizes)
    return [(each, s[1]) if axis == 0 else (s[0], each) for s in sizes]


def _hit(a: dict, b: dict) -> bool:
    return a["x"] < b["x"] + b["w"] and b["x"] < a["x"] + a["w"] and a["y"] < b["y"] + b["h"] and b["y"] < a["y"] + a["h"]


def _shown(rects: list[dict], i: int) -> float:
    """Fraction of rects[i]'s cells not covered by the rects after it (opened later, so in front)."""
    r, front = rects[i], rects[i + 1:]
    shown = sum(1 for y in range(r["y"], r["y"] + r["h"]) for x in range(r["x"], r["x"] + r["w"])
                if not any(f["x"] <= x < f["x"] + f["w"] and f["y"] <= y < f["y"] + f["h"] for f in front))
    return shown / max(r["w"] * r["h"], 1)


def arrange(sizes: list[tuple[int, int]], layout: str, gap: int, align: str, W: int, H: int,
            cols: int = 0) -> list[dict] | str:
    """Flex-like packing at own sizes, group centred. row and column first shrink their windows to share one
    line evenly, and wrap onto new lines only when even the minimum size overflows the desktop; hero wraps the
    side windows into columns. Returns rects or an error."""
    n, out = len(sizes), [None] * len(sizes)
    idx = list(range(n))
    if layout == "row":
        sizes = _fit_line(sizes, gap, W, 0, MIN_W)
    elif layout == "column":
        sizes = _fit_line(sizes, gap, H, 1, MIN_H)
    if layout == "row":
        rows = _wrap(idx, sizes, gap, W, 0)
    elif layout == "grid":
        # true grid: every window in a column shares its left edge, every window in a row its top edge;
        # cells shrink evenly when the grid would overflow the desktop
        k = min(n, cols if cols else (2 if n <= 4 else 3))
        nr = -(-n // k)
        cw = [max(sizes[i][0] for i in idx[c::k]) for c in range(k)]
        rh = [max(sizes[i][1] for i in idx[r * k:(r + 1) * k]) for r in range(nr)]
        if sum(cw) + gap * (k - 1) > W:
            cw = [max(MIN_W, (W - gap * (k - 1)) // k)] * k
        if sum(rh) + gap * (nr - 1) > H:
            rh = [max(MIN_H, (H - gap * (nr - 1)) // nr)] * nr
        tw, th = sum(cw) + gap * (k - 1), sum(rh) + gap * (nr - 1)
        if tw > W or th > H:
            return f"grid is {tw}x{th}, desktop is {W}x{H}; try fewer windows"
        x0, y0 = (W - tw) // 2, (H - th) // 2
        for i in idx:
            r, c = divmod(i, k)
            out[i] = {"x": x0 + sum(cw[:c]) + gap * c, "y": y0 + sum(rh[:r]) + gap * r,
                      "w": min(sizes[i][0], cw[c]), "h": min(sizes[i][1], rh[r])}
        return out
    elif layout == "cascade":
        # each window one step right and down from the one before; the caller raises them in order
        w = min(max(s[0] for s in sizes), W - 3 * (n - 1))
        h = min(max(s[1] for s in sizes), H - 2 * (n - 1))
        if w < MIN_W or h < MIN_H:
            return f"cascade of {n} windows does not fit the {W}x{H} desktop; try fewer windows"
        x0, y0 = (W - w - 3 * (n - 1)) // 2, (H - h - 2 * (n - 1)) // 2
        for i in idx:
            out[i] = {"x": x0 + 3 * i, "y": y0 + 2 * i, "w": w, "h": h}
        return out
    elif layout == "pyramid":
        rows = [[0]] + _wrap(idx[1:], sizes, gap, W, 0) if n > 1 else [[0]]
    elif layout == "column":
        cols = _wrap(idx, sizes, gap, H, 1)
        tw, th = _pack_cols(cols, sizes, gap, 0, 0, W, H, out)
        return out if tw <= W and th <= H else f"column group is {tw}x{th}, desktop is {W}x{H}; try grid or fewer windows"
    elif layout == "hero":
        hw, hh = sizes[0]
        rest = idx[1:]
        side: list[dict | None] = [None] * n
        sw, sh = _pack_cols(_wrap(rest, sizes, gap, H, 1), sizes, gap, 0, 0, 0, 0, side) if rest else (0, 0)
        tw, th = hw + (gap + sw if rest else 0), max(hh, sh)
        if tw > W or th > H:
            return f"hero group is {tw}x{th}, desktop is {W}x{H}; try grid or fewer windows"
        x0, y0 = (W - tw) // 2, (H - th) // 2
        out[0] = {"x": x0, "y": y0 + (th - hh) // 2, "w": hw, "h": hh}
        if rest:
            _pack_cols(_wrap(rest, sizes, gap, H, 1), sizes, gap, x0 + hw + gap, y0, sw, th, out)
        return out
    elif layout == "moodboard":
        # hero in the centre, the rest pinned around it on a ring, each overlapping the hero's edge by about a third
        import math
        big = [f"{w}x{h}" for w, h in sizes if w > W or h > H]
        if big:
            return f"moodboard windows {', '.join(big)} do not fit the {W}x{H} desktop"
        hw, hh = sizes[0]
        cx, cy = W // 2, H // 2
        rest = idx[1:]

        def ring(f: float) -> list[dict]:
            o = [None] * len(sizes)
            o[0] = {"x": cx - hw // 2, "y": cy - hh // 2, "w": hw, "h": hh}
            for j, i in enumerate(rest):
                w, h = sizes[i]
                a = -math.pi / 2 + (2 * math.pi * j / max(1, len(rest))) + 0.4 * (j % 2)
                rx, ry = hw / 2 + w * f, hh / 2 + h * f
                x = int(cx + rx * math.cos(a) - w / 2)
                y = int(cy + ry * math.sin(a) - h / 2)
                o[i] = {"x": max(0, min(x, W - w)), "y": max(0, min(y, H - h)), "w": w, "h": h}
            return o

        # compose opens the centre window last, so it sits in front of the ring; spread the ring until
        # every window keeps at least 60% of its cells uncovered, while each still overlaps another
        best, best_vis = None, -1.0
        for f in (0.2, 0.3, 0.4, 0.5, 0.6, 0.8, 1.0):
            o = ring(f)
            z = o[1:] + o[:1]
            vis = min(_shown(z, i) for i in range(len(z)))
            touching = all(any(_hit(o[i], o[j]) for j in range(len(o)) if j != i) for i in range(len(o)))
            if vis >= 0.6 and touching:
                return o
            if vis > best_vis:
                best, best_vis = o, vis
        # a large centre window leaves no room for a ring: lay the windows out as a staggered row instead,
        # in opening order, each overlapping the one before by a fraction q of the narrower width
        zi = idx[1:] + idx[:1]
        for q in (0.3, 0.2, 0.1):
            o, x = [None] * len(sizes), 0
            for j, i in enumerate(zi):
                w, h = sizes[i]
                if j:
                    x -= int(q * min(w, sizes[zi[j - 1]][0]))
                y = (H - h) // 2 + (-1 if j % 2 else 1) * min((H - h) // 2, h // 4)
                o[i] = {"x": x, "y": y, "w": w, "h": h}
                x += w
            if x > W:
                continue
            for r in o:
                r["x"] += (W - x) // 2
            z = [o[i] for i in zi]
            vis = min(_shown(z, i) for i in range(len(z)))
            if vis >= 0.6 and vis > best_vis:
                return o
        return best
    else:
        return f"layout must be one of {LAYOUTS}"
    tw, th = _pack_rows(rows, sizes, gap, align, 0, 0, W, H, out)
    return out if tw <= W and th <= H else f"{layout} group is {tw}x{th}, desktop is {W}x{H}; try another layout or fewer windows"


SPEAK_MAX_WORDS = 20
SAY_VOICES = {"wib": "Sandy (English (UK))", "wob": "Grandpa (English (UK))", "scramble": "Good News"}

# model-facing name -> (method, api path or "client")
ROUTES: dict[str, tuple[str, str]] = {
    "list_windows": ("GET", "/state"),
    "open_window": ("POST", "/windows"),
    "write_text": ("POST", "/windows/{window_id}/send_text"),
    "write_figlet": ("POST", "/windows/{window_id}/send_figlet"),
    "move_window": ("POST", "/windows/{window_id}/move"),
    "place_window": ("client", ""),
    "focus_window": ("POST", "/windows/{window_id}/focus"),
    "close_window": ("POST", "/windows/{window_id}/close"),
    "close_all_windows": ("POST", "/windows/close_all"),
    "set_theme": ("POST", "/theme/variant"),
    "set_theme_mode": ("POST", "/theme/mode"),
    "read_screen": ("client", ""),
    "finish_task": ("client", ""),
    "speak": ("client", ""),
    "find_primers": ("client", ""),
    "open_primer": ("POST", "/primers/batch"),
    "arrange_windows": ("client", ""),
    "compose_primers": ("client", ""),
}
DEFAULT_TOOLS = [n for n in ROUTES if n != "speak"]
NO_CHANGE = {"list_windows", "read_screen", "finish_task", "speak", "find_primers"}

SYSTEM = """# ROLE
You operate WibWob-DOS, a text-mode desktop of windows, by calling tools. You change the desktop until it matches the user's goal, check it, then finish.

# DESKTOP
The desktop is {w} cells wide and {h} cells tall. x runs 0..{w} left to right, y runs 0..{h} top to bottom. Windows are at least 12 wide and 5 tall.

# TURNS
- In each turn, call exactly one tool. Do not write tool calls as text.
- Keep any text you write to one short sentence.
- After each step you receive a block headed "# CURRENT STATE". It is context about the desktop, not a new request. The goal stays the one in the first user message.

# TASK RULES
- When the goal names a position for one window (left, right, top half, corner, centre), open the window, then call place_window with the matching slot.
- When the goal asks for several windows side by side, in a row, stacked or in a grid: open every window first, then call arrange_windows once with all their ids and layout row, column or grid (for an R by C grid pass columns C). To cascade windows use layout cascade. Do not place them one by one.
- Words that relate two windows mean a layout with the ids in reading order: "B beside A" or "B on the right of A" is row [A, B]; "B under A" or "B below A" is column [A, B]; "B above A" is column [B, A].
- When the goal asks for text, a poem or a list, call write_text on a text_editor window with lines set to the list of lines, all in one call. Write as many lines as the goal asks for, and use the topic word of the goal (for example sea in a poem about the sea) in the text itself.
- When the goal asks for big letters, a title card or figlet, open a text_editor and call write_figlet on it. Pass font when the goal names one (for example slant).
- When the goal asks for a theme or light/dark mode, call set_theme or set_theme_mode first.
- When a tool returns an error, read it and fix the call. Do not repeat the same call.

- For pictures from the primer library: call find_primers with the topic words of the request, then call compose_primers once with the best names, most important first, and the layout that suits the topic (hero for one main subject, pyramid for something above others, row or grid for a gathering, moodboard only when the goal asks for an overlapping collage; overlap 5, 10 or 15 only when the goal asks for layering). It fits them into the free part of the desktop. If it reports dropped or failed primers, say so in finish_task's summary. When the goal names one primer and a number ("three X primers"), repeat that exact name that many times in names; never substitute a similar primer. Never use place_window on primers.

# COMPLETION
finish_task is refused while any of these fails; the refusal says which:
1. You called read_screen after your last change, and it succeeded.
2. Every window lies inside the desktop.
3. Windows you opened do not overlap any other window, except windows that compose_primers or arrange_windows laid out as a moodboard, a cascade or with overlap, while they stay where it put them.
4. When the goal asks for text or figlet, every text_editor you opened holds text or figlet. A window marked "text": "(empty)" is not done.
5. When the goal names a window type and number (for example "two text editors", "a cube"), at least that many windows of that type are open.
Check positions and content against the goal yourself before finish_task; they are not checked for you.
{speech}
# EXAMPLES
Goal "three windows in a row": open_window type gradient; open_window type life; open_window type orbit; arrange_windows with the three ids, layout row; read_screen; finish_task.
Goal "title card HI with a cube on the right": open_window type text_editor title HI; write_figlet text HI; place_window left; open_window type cube; place_window right; read_screen; finish_task.
Goal "three figure-wib-and-wob-walking primers in a row": compose_primers names [figure-wib-and-wob-walking, figure-wib-and-wob-walking, figure-wib-and-wob-walking] layout row; read_screen; finish_task."""

SPEECH = """
# SPEECH
You can make three characters speak with speak(character, line). Lines are at most 20 words.
- wib: a playful artist, lowercase, bright images. Example: "ooh the rain window is glowing... i want it bigger"
- wob: a precise scientist, plain and exact. Example: "Three windows, no overlap. Layout confirmed."
- scramble: a deadpan cat, one flat line. Example: "I am not reading the haiku."
Rules: when the goal asks a character to speak, call speak with that character. After a visible change you may call speak once. Never call speak in place of a tool that the goal needs.
"""


def _wid(ids: list[str]) -> dict:
    d: dict = {"type": "string", "description": "id of an open window, from the current state"}
    if ids:
        d["enum"] = ids
    return d


def tool_specs(names: list[str], ids: list[str], W: int, H: int) -> list[dict]:
    """Flat schemas, rebuilt each turn with the live window ids. Bounds go in the descriptions
    because the Bolt chat template does not render minimum/maximum."""
    xywh = {
        "x": {"type": "integer", "description": f"left edge, 0..{W - MIN_W}"},
        "y": {"type": "integer", "description": f"top edge, 0..{H - MIN_H}"},
        "w": {"type": "integer", "description": f"width, {MIN_W}..{W}"},
        "h": {"type": "integer", "description": f"height, {MIN_H}..{H}"},
    }
    wid = _wid(ids)
    specs = {
        "list_windows": ("List every open window with id, type, title, position and text. Use it when you need ids.", {}, []),
        "open_window": ("Open a new window and return its id. x, y, w, h are optional; without them it opens at a default spot. Use place_window afterwards for named positions.",
                        {"type": {"type": "string", "enum": WINDOW_TYPES, "description": "window type; text_editor holds text"},
                         "title": {"type": "string", "description": "window title"}, **xywh}, ["type"]),
        "write_text": ("Write into a text_editor window; fails on other types. Give lines (one string per line) for poems and lists, "
                       "or text for one literal string. mode append adds after existing text (lines start on a new line), replace clears it first. "
                       "Example: lines [\"first line\", \"second line\"]. Returns the window's non-empty line count.",
                       {"window_id": wid,
                        "lines": {"type": "array", "items": {"type": "string"}, "description": "the lines to write, one string per line"},
                        "text": {"type": "string", "description": "literal text, used when lines is not given"},
                        "mode": {"type": "string", "enum": ["append", "replace"], "description": "append (default) or replace"}},
                       ["window_id"]),
        "write_figlet": ("Write big FIGlet letters into a text_editor window. Only text_editor windows. Keep the text short (one or two words).",
                         {"window_id": wid, "text": {"type": "string", "description": "the word(s) to draw"},
                          "font": {"type": "string", "description": "FIGlet font name, e.g. standard, slant, big, small (default standard)"}},
                         ["window_id", "text"]),
        "move_window": ("Move and resize a window to exactly x, y, w, h. Prefer place_window for halves, thirds and corners.",
                        {"window_id": wid, **xywh}, ["window_id", "x", "y", "w", "h"]),
        "place_window": ("Put a window into a named slot of the desktop: halves, quarters, thirds (thirds-1 is the left column), centre or full.",
                         {"window_id": wid, "slot": {"type": "string", "enum": SLOTS}}, ["window_id", "slot"]),
        "focus_window": ("Bring a window to the front.", {"window_id": wid}, ["window_id"]),
        "close_window": ("Close one window.", {"window_id": wid}, ["window_id"]),
        "close_all_windows": ("Close every window. Only when the goal asks for a clean desktop.", {}, []),
        "set_theme": ("Change the colour theme of the whole desktop.",
                      {"variant": {"type": "string", "enum": ["monochrome", "dark_pastel", "ega"]}}, ["variant"]),
        "set_theme_mode": ("Switch the whole desktop between light and dark.",
                           {"mode": {"type": "string", "enum": ["light", "dark"]}}, ["mode"]),
        "read_screen": ("Return the screen as text: each window's position, overlaps, free space and the visible text. Call it after your last change and before finish_task.", {}, []),
        "finish_task": ("Submit the result and end the task. You MUST call read_screen first. Refused while a window you opened is empty or overlaps another. Nothing can be done after it succeeds.",
                        {"summary": {"type": "string", "description": "one sentence on what is on screen"}}, ["summary"]),
        "arrange_windows": ("Lay out several windows as one group at their own sizes, centred on the desktop. row: side by side. column: stacked. grid: rows of two or three, or columns per row. cascade: overlapping, each one step right and down, the last in front. hero: the first window large on one side, the rest stacked beside it. pyramid: one on top, the rest in a row below. moodboard: the first in the centre, the rest overlapping around it like a collage. Choose the layout that suits the topic.",
                            {"window_ids": {"type": "array", "items": wid, "description": "windows in order; the first is the hero"},
                             "layout": {"type": "string", "enum": LAYOUTS},
                             "columns": {"type": "integer", "description": "grid only: windows per row (default 2 for up to four windows, else 3)"},
                             "gap": {"type": "integer", "description": "cells between windows, 0..6 (default 2)"},
                             "align": {"type": "string", "enum": ["centre", "top", "bottom"], "description": "how windows of different heights line up in a row (default top)"}},
                            ["window_ids", "layout"]),
        "compose_primers": ("Open several primers and lay them out as one centred group in the largest free area of the desktop, at each primer's own size. "
                            "Tries your layout, then other non-layered layouts, then drops primers from the end of the list until the group fits. "
                            "Returns the window ids and rects, the layout used, and the names that were unknown, too large, dropped or failed; ok is false when nothing opened.",
                            {"names": {"type": "array", "items": {"type": "string"}, "description": "primer names from find_primers, most important first"},
                             "layout": {"type": "string", "enum": PRIMER_LAYOUTS, "description": "preferred layout"},
                             "gap": {"type": "integer", "description": "cells between windows, 0..6 (default 2)"},
                             "overlap": {"type": "integer", "enum": [0, 5, 10, 15], "description": "percent of each window edge that may overlap its neighbour, for a layered collage (default 0)"}},
                            ["names", "layout"]),
        "find_primers": ("Search the ASCII art primer library with the topic words of the request (a phrase is fine, e.g. 'sleepy cat under the moon'). Matches names, descriptions and synonym tags; best matches first, each with width, height in cells and the words it matched. topics says per word: shown, more matches than shown, larger than the desktop, or no art.",
                         {"query": {"type": "string", "description": "topic words or a short phrase"}}, ["query"]),
        "open_primer": ("Open a primer picture as a window with its top-left at x, y. The window takes the primer's own size; returns its id.",
                        {"name": {"type": "string", "description": "primer name from find_primers"},
                         "x": xywh["x"], "y": xywh["y"]}, ["name", "x", "y"]),
        "speak": (f"Make a character say one line out loud. At most {SPEAK_MAX_WORDS} words. Does not change the desktop.",
                  {"character": {"type": "string", "enum": list(SAY_VOICES)},
                   "line": {"type": "string", "description": f"what they say, at most {SPEAK_MAX_WORDS} words"}},
                  ["character", "line"]),
    }
    out = []
    for n in names:
        desc, props, req = specs[n]
        out.append({"type": "function", "function": {"name": n, "description": desc,
                    "parameters": {"type": "object", "properties": props, "required": req}}})
    return out


# ---------- geometry ----------

def desktop_size(state: dict) -> tuple[int, int]:
    c = state.get("canvas", {})
    return int(c.get("width", 80)), int(c.get("height", 25)) - 1  # last row is the status line


def clamp_rect(r: dict, W: int, H: int) -> dict:
    w = max(MIN_W, min(int(r.get("w") or W // 2), W))
    h = max(MIN_H, min(int(r.get("h") or H // 2), H))
    x = max(0, min(int(r.get("x") or 0), W - w))
    y = max(0, min(int(r.get("y") or 0), H - h))
    return {"x": x, "y": y, "w": w, "h": h}


def slot_rect(slot: str, W: int, H: int) -> dict:
    hw, hh, t = W // 2, H // 2, W // 3
    table = {
        "left": (0, 0, hw, H), "right": (hw, 0, W - hw, H),
        "top": (0, 0, W, hh), "bottom": (0, hh, W, H - hh),
        "top-left": (0, 0, hw, hh), "top-right": (hw, 0, W - hw, hh),
        "bottom-left": (0, hh, hw, H - hh), "bottom-right": (hw, hh, W - hw, H - hh),
        "centre": (W // 4, H // 4, hw, hh), "full": (0, 0, W, H),
        "thirds-1": (0, 0, t, H), "thirds-2": (t, 0, t, H), "thirds-3": (2 * t, 0, W - 2 * t, H),
    }
    x, y, w, h = table[slot]
    return {"x": x, "y": y, "w": w, "h": h}


def free_rects(rects: list[dict], W: int, H: int, n: int = 3, min_area: int = 120) -> list[dict]:
    """Up to n largest empty rectangles, found greedily (largest, mark it used, repeat)."""
    occ = [[False] * W for _ in range(H)]
    for r in rects:
        for yy in range(max(0, r["y"]), min(H, r["y"] + r["h"])):
            for xx in range(max(0, r["x"]), min(W, r["x"] + r["w"])):
                occ[yy][xx] = True
    out = []
    for _ in range(n):
        best = (0, None)
        hist = [0] * W
        for yy in range(H):
            for xx in range(W):
                hist[xx] = 0 if occ[yy][xx] else hist[xx] + 1
            stack: list[int] = []
            for xx in range(W + 1):
                cur = hist[xx] if xx < W else 0
                while stack and hist[stack[-1]] >= cur:
                    hh = hist[stack.pop()]
                    left = stack[-1] + 1 if stack else 0
                    area = hh * (xx - left)
                    if area > best[0]:
                        best = (area, {"x": left, "y": yy - hh + 1, "w": xx - left, "h": hh})
                stack.append(xx)
        if best[0] < min_area:
            break
        f = best[1]
        out.append(f)
        for yy in range(f["y"], f["y"] + f["h"]):
            for xx in range(f["x"], f["x"] + f["w"]):
                occ[yy][xx] = True
    return out


def overlaps(rects: list[tuple[str, dict]]) -> list[str]:
    out = []
    for i, (a, ra) in enumerate(rects):
        for b, rb in rects[i + 1:]:
            if (ra["x"] < rb["x"] + rb["w"] and rb["x"] < ra["x"] + ra["w"]
                    and ra["y"] < rb["y"] + rb["h"] and rb["y"] < ra["y"] + ra["h"]):
                out.append(f"{a}/{b}")
    return out


# ---------- state ----------

def _text_summary(w: dict) -> str | None:
    if w.get("type") != "text_editor":
        return None
    p = w.get("props") or {}
    figs = [str(h.get("text", "")) for h in (p.get("figlet_history") or [])]
    body = str(p.get("content") or "").strip()
    if figs and not body:
        return "figlet: " + ", ".join(figs)
    if not body:
        return "(empty)"
    lines = body.splitlines()
    return f"{len(lines)} lines: " + body[:120].replace("\n", " / ")


def _is_empty(w: dict) -> bool:
    return _text_summary(w) == "(empty)"


def screen_state(api: httpx.Client, owned: set[str] | None = None) -> dict:
    s = api.get("/state").json()
    W, H = desktop_size(s)
    owned = owned or set()
    wins = []
    for w in s.get("windows", []):
        r = w.get("rect") or {}
        d = {"id": w.get("id"), "type": w.get("type"), "title": w.get("title"),
             "owner": "you" if w.get("id") in owned else "pre-existing",
             "x": r.get("x"), "y": r.get("y"), "w": r.get("w"), "h": r.get("h")}
        t = _text_summary(w)
        if t is not None:
            d["text"] = t
        wins.append(d)
    rects = [(w["id"], {k: w[k] for k in "xywh"}) for w in wins if w["x"] is not None]
    off = [i for i, r in rects if r["x"] < 0 or r["y"] < 0 or r["x"] + r["w"] > W or r["y"] + r["h"] > H]
    return {"desktop": {"w": W, "h": H}, "windows": wins, "free": free_rects([r for _, r in rects], W, H),
            "overlaps": overlaps(rects), "off_screen": off, "_raw": s}


def state_block(st: dict) -> str:
    pub = {k: v for k, v in st.items() if not k.startswith("_")}
    return "# CURRENT STATE\n" + json.dumps(pub, separators=(",", ":"))


def look_text(api: httpx.Client, owned: set[str], max_chars: int = 1800) -> tuple[str, bool]:
    """Screen as text, and whether the screenshot capture worked."""
    st = screen_state(api, owned)
    shot_ok = False
    lines = [f"desktop {st['desktop']['w']}x{st['desktop']['h']}"]
    for w in st["windows"]:
        lines.append(f"window {w['id']} {w['type']} '{w['title']}' ({w['owner']}) x={w['x']} y={w['y']} w={w['w']} h={w['h']}"
                     f" (right edge {w['x'] + w['w']}, bottom {w['y'] + w['h']})" + (f" text: {w['text']}" if "text" in w else ""))
    if not st["windows"]:
        lines.append("no windows open")
    lines.append("overlaps: " + (", ".join(st["overlaps"]) or "none"))
    lines.append("off screen: " + (", ".join(st["off_screen"]) or "none"))
    lines.append("free: " + (", ".join(f"x={f['x']} y={f['y']} w={f['w']} h={f['h']}" for f in st["free"]) or "none"))
    try:
        shot = api.post("/screenshot", json={}).json()
        rows = Path(shot["path"]).read_text(errors="replace").splitlines()
        body = [r for r in rows if not r.startswith(("===", "Size:", "Corruption:"))]
        txt = [r.replace("▒", " ").replace("░", " ").rstrip() for r in body[1:-1]]
        lines.append("screen text:")
        lines.extend(r for r in txt if r.strip())
        shot_ok = True
    except Exception as e:  # noqa: BLE001
        lines.append(f"screen text unavailable: {e}")
    return "\n".join(lines)[:max_chars], shot_ok


REQ_TYPES = WINDOW_TYPES + ["primer"]
REQ_SCHEMA = {
    "type": "object",
    "properties": {
        "counts": {"type": "array", "items": {
            "type": "object",
            "properties": {"type": {"type": "string", "enum": REQ_TYPES}, "min": {"type": "integer", "minimum": 1}},
            "required": ["type", "min"]}},
        "wants_text": {"type": "boolean"},
    },
    "required": ["counts", "wants_text"],
}
REQ_PROMPT = """You read a task given to an agent that drives a desktop of windows. Reply with JSON only:
{"counts": [{"type": T, "min": N}], "wants_text": B}.
counts: for each window type the task asks to be open at the end, the least number of windows of that type.
T is one of: """ + ", ".join(REQ_TYPES) + """. primer means an ASCII art picture from the primer library.
Include a type only when the task asks for new windows of it to be opened or added; leave counts empty for
tasks that only move, resize, tile, close or edit windows that already exist.
wants_text: true when the task asks for words to be written into a window (a poem, a list, a sentence,
a title, FIGlet letters); false otherwise. FIGlet letters are written into a text_editor.
Examples:
"Tile all the windows." -> {"counts": [], "wants_text": false}
"Open two editors and a cube." -> {"counts": [{"type": "text_editor", "min": 2}, {"type": "cube", "min": 1}], "wants_text": false}
"Write OK in big FIGlet letters." -> {"counts": [{"type": "text_editor", "min": 1}], "wants_text": true}"""


def validate_requirements(obj) -> dict | None:
    """Check a model's extraction: known types only, integer min >= 1, wants_text a bool. None if malformed."""
    if not isinstance(obj, dict) or not isinstance(obj.get("wants_text"), bool) or not isinstance(obj.get("counts"), list):
        return None
    counts: dict[str, int] = {}
    for c in obj["counts"]:
        if not isinstance(c, dict) or c.get("type") not in REQ_TYPES:
            return None
        n = c.get("min")
        if isinstance(n, bool) or not isinstance(n, int) or n < 1:
            return None
        counts[c["type"]] = max(counts.get(c["type"], 0), n)
    return {"counts": [{"type": t, "min": n} for t, n in counts.items()], "wants_text": obj["wants_text"]}


def extract_requirements(llm_url, goal: str) -> dict | None:
    """One model call that reads the goal as data and returns {"counts": [{"type", "min"}], "wants_text": bool}
    for the finish gate, validated in code. Returns None when the call fails or the reply is invalid:
    run_goal then applies no count gate and takes wants_text from whether the run called write_text."""
    llm = _client(llm_url, 120)
    payload = {
        "messages": [{"role": "system", "content": REQ_PROMPT},
                     {"role": "user", "content": json.dumps({"task": goal})}],
        "temperature": 0, "max_tokens": 200,
        "response_format": {"type": "json_schema", "json_schema": {"name": "requirements", "schema": REQ_SCHEMA}},
        "chat_template_kwargs": {"enable_thinking": False},
    }
    msg, _resp, err = _llm_turn(llm, payload)
    if err:
        return None
    try:
        return validate_requirements(json.loads((msg.get("content") or "").strip()))
    except (json.JSONDecodeError, TypeError):
        return None


def _is_primer(w: dict) -> bool:
    props = w.get("props") or {}
    return bool(props.get("path") or props.get("primer_path"))


def done_blockers(st: dict, owned: set[str], approved: Approvals | None = None,
                  require: dict | None = None) -> list[str]:
    """Reasons finish_task is refused, from the live state. require: {"counts": [{"type", "min"}], "wants_text": bool}
    (extract_requirements output, or an explicit require= from the caller)."""
    out = []
    approved = approved or {}
    require = require or {}
    raw = st["_raw"].get("windows", [])
    if st.get("off_screen"):
        out.append(f"windows off the desktop ({', '.join(map(str, st['off_screen']))}): move them inside")
    if require.get("wants_text"):
        for w in raw:
            if w.get("id") in owned and _is_empty(w):
                out.append(f"window {w['id']} is an empty text_editor: write its text or figlet, or close it")
    rects = {w.get("id"): (w.get("rect") or {}) for w in raw}
    bad = []
    for o in st["overlaps"]:
        a, b = o.split("/")
        if not ({a, b} & owned):
            continue
        ok = approved.get(frozenset((a, b)))
        if ok and all(rects.get(i) == r for i, r in ok.items()):
            continue
        bad.append(o)
    if bad:
        out.append(f"windows overlap ({', '.join(bad)}): use place_window or arrange_windows so they sit apart")
    for c in require.get("counts") or []:  # at least min open, pre-existing ones included
        t, n = c["type"], c["min"]
        have = sum(1 for w in raw if (_is_primer(w) if t == "primer" else w.get("type") == t))
        if have < n:
            out.append(f"the goal names {n} {t} window(s); {have} are open")
    return out


# ---------- calls ----------

def _res(ok: bool, **kw) -> tuple[bool, str]:
    return ok, json.dumps({"ok": ok, **kw}, separators=(",", ":"))


def say(character: str, line: str) -> None:
    subprocess.run(["say", "-v", SAY_VOICES[character], re.sub(r"\.\.\.[^ .]*\.\.\.", " ", line)], check=False)


REPO = Path(__file__).resolve().parents[2]


def primer_dims(q: dict) -> tuple[int, int]:
    """Outer window size of a primer from the /primers/list entry. The API measures the first frame and
    adds the frame (gallery._measure_primer), so search, open_primer and compose_primers all use this."""
    return int(q["width"]), int(q["height"])


def primer_catalogue(api: httpx.Client) -> dict[str, dict]:
    return {q["name"]: q for q in api.get("/primers/list").json().get("primers", [])}


def _window(api: httpx.Client, wid: str) -> dict | None:
    return next((w for w in api.get("/state").json().get("windows", []) if w.get("id") == wid), None)


def open_primer_window(api: httpx.Client, path: str, rect: dict) -> tuple[str | None, dict | None, str | None]:
    """Open one primer at an explicit outer rect through the registry command (want_id=1 returns the id).
    Returns (window_id, actual rect from /state, error)."""
    r = api.post("/menu/command", json={"command": "open_primer", "args": {
        "path": path, **{k: str(int(rect[k])) for k in "xywh"}, "want_id": "1"}})
    if not r.is_success:
        return None, None, f"{r.status_code} {r.text[:200]}"
    try:
        wid = json.loads(r.json().get("result") or "{}").get("id")
    except (ValueError, AttributeError):
        wid = None
    if not wid:
        return None, None, "the API returned no window id"
    w = _window(api, wid)
    return wid, (w or {}).get("rect"), None if w else "window id not in /state after open"


def move_rect(api: httpx.Client, wid: str, rect: dict) -> tuple[dict | None, str | None]:
    """POST /windows/{id}/move; returns (rect the API reports, error)."""
    r = api.post(f"/windows/{wid}/move", json=rect)
    if not r.is_success:
        return None, f"{r.status_code} {r.text[:200]}"
    try:
        return (r.json() or {}).get("rect"), None
    except ValueError:
        return None, "move returned no JSON"


def approve_overlaps(api: httpx.Client, ids: list[str], approved: Approvals) -> None:
    """Record every overlapping pair among ids at their current rects (see Approvals)."""
    rects = {w.get("id"): w.get("rect") for w in api.get("/state").json().get("windows", []) if w.get("id") in ids}
    for pair in overlaps([(i, r) for i, r in rects.items() if r]):
        a, b = pair.split("/")
        approved[frozenset((a, b))] = {a: rects[a], b: rects[b]}


STOP = set("the and with for that this from into onto over under some about them they their there have has was were are you your our like make show want please lots little big very one two three".split())
_TAGS: dict[str, list[str]] = {}


def primer_tags() -> dict[str, list[str]]:
    """Synonym tags per primer from every <module>/primer-tags.json (built once from the art)."""
    if not _TAGS:
        for f in list(REPO.glob("modules/*/primer-tags.json")) + list(REPO.glob("modules-private/*/primer-tags.json")):
            try:
                for k, v in json.loads(f.read_text()).items():
                    _TAGS[k] = v if isinstance(v, dict) else {"tags": v}
            except (OSError, ValueError):
                pass
    return _TAGS


def primer_desc(path: str) -> str:
    """Text of the '# ' / '## ' description lines at the top of a primer file."""
    try:
        lines = (REPO / path).read_text(errors="ignore").splitlines()[:12]
    except OSError:
        return ""
    return " ".join(l.lstrip("#").strip() for l in lines if l.startswith(("# ", "## ")))


def _fits(q: dict, W: int, H: int) -> bool:
    w, h = primer_dims(q)
    return w <= W and h <= H


def find_primers(api: httpx.Client, query: str, W: int, H: int, limit: int = 12) -> dict:
    """Rank primers for a query. A word scores 3 for an exact token in the name or curated tags, 1 in the
    description or alt text, 0.5 for a prefix match of 5+ letters. Each word that has fitting art gets its
    best primer into the result first; the rest are filled by rank. topics says, per word, whether art is
    shown, matched but cut by the limit, matched but larger than the desktop, or absent."""
    cat = primer_catalogue(api)
    joined = "-".join(re.findall(r"[a-z0-9]+", query.lower()))
    exact = [n for n in cat if re.search(rf"(^|-){re.escape(n)}(-|$)", joined)]
    if exact:  # the query names primers outright: return just those, so a count asks for repeats of them
        tags = primer_tags()
        return {"query": query, "desktop": f"{W}x{H}",
                "primers": [{"name": n, "w": primer_dims(cat[n])[0], "h": primer_dims(cat[n])[1],
                             "alt": tags.get(n, {}).get("alt", ""), "matches": "exact name"} for n in exact],
                "note": "exact primer name; for N of them, repeat this name N times in compose_primers names"}
    words = [w for w in re.findall(r"[a-z]+", query.lower()) if len(w) > 2 and w not in STOP]
    stems = {w: w[:-1] if w.endswith("s") and len(w) > 3 else w for w in words}
    tags = primer_tags()
    scored = []
    for x in primer_catalogue(api).values():
        info = tags.get(x["name"], {})
        strong = set(re.findall(r"[a-z]+", x["name"].lower())) | {str(t).lower() for t in info.get("tags", [])}
        weak = set(re.findall(r"[a-z]+", (primer_desc(x["path"]) + " " + info.get("alt", "")).lower()))
        score, hit = 0.0, set()
        for w, st in stems.items():
            forms = {w, st, st + "s", st + "es"}
            if forms & strong:
                score += 3; hit.add(w)
            elif forms & weak:
                score += 1; hit.add(w)
            elif len(st) >= 5 and any(t.startswith(st) for t in strong | weak):
                score += 0.5; hit.add(w)
        if hit:
            w_, h_ = primer_dims(x)
            scored.append((-score, -len(hit), w_ * h_, x, sorted(hit)))
    scored.sort(key=lambda r: r[:3])
    fit = [r for r in scored if _fits(r[3], W, H)]
    shown: list = []
    for w in words:  # one strong candidate per covered word first
        best = next((r for r in fit if w in r[4]), None)
        if best is not None and best not in shown:
            shown.append(best)
    shown += [r for r in fit if r not in shown][:max(0, limit - len(shown))]
    shown = shown[:limit]
    topics = {}
    for w in words:
        if any(w in r[4] for r in shown):
            topics[w] = "shown"
        elif any(w in r[4] for r in fit):
            topics[w] = "more matches than shown; search this word alone"
        elif any(w in r[4] for r in scored):
            topics[w] = "matching art is larger than the desktop"
        else:
            topics[w] = "no art"
    return {"query": query, "desktop": f"{W}x{H}",
            "primers": [{"name": x["name"], "w": primer_dims(x)[0], "h": primer_dims(x)[1],
                         "alt": tags.get(x["name"], {}).get("alt", ""), "matches": m} for *_, x, m in shown]
            or "none; try simpler or related words",
            "topics": topics}


def compose(api: httpx.Client, st: dict, args: dict, owned: set[str], approved: Approvals) -> tuple[bool, str]:
    """compose_primers: plan in the largest free rectangle, open each primer at its planned rect, report
    what the API actually did."""
    W, H = desktop_size(st)
    cat = primer_catalogue(api)
    req = [str(n) for n in (args.get("names") or [])]
    unknown = [n for n in req if n not in cat]
    try:
        gap = max(0, min(int(args.get("gap", 2) or 0), 6))
        pct = int(args.get("overlap", 0) or 0)
    except (TypeError, ValueError):
        return _res(False, error="gap and overlap must be integers")
    pct = pct if pct in (0, 5, 10, 15) else 0
    first = str(args.get("layout") or "grid")
    if first not in PRIMER_LAYOUTS:
        return _res(False, error=f"layout must be one of {PRIMER_LAYOUTS}")
    layered = first == "moodboard" or pct > 0
    order = [first] + [lay for lay in PRIMER_LAYOUTS if lay not in (first, "moodboard")]
    others = [w["rect"] for w in st.get("windows", []) if w.get("rect")]
    box = (free_rects(others, W, H, n=1, min_area=MIN_W * MIN_H) or [None])[0]
    if box is None:
        return _res(False, error="no free space on the desktop", unknown=unknown)
    known = [n for n in req if n in cat]
    too_large = [n for n in known if not _fits(cat[n], box["w"], box["h"])]
    names = [n for n in known if n not in too_large]
    if not names:
        return _res(False, error="no named primer fits the free area", unknown=unknown, too_large=too_large,
                    free=box)
    sizes = [primer_dims(cat[n]) for n in names]
    # overlap: a negative gap of pct% of the smallest window dimension, so no shared edge overlaps more than pct%
    g = -max(1, pct * min(min(w, h) for w, h in sizes) // 100) if pct else gap
    plan = None
    # fewest drops first, then layout preference; a moodboard asked for stays a moodboard, dropping
    # primers until it fits, before any other layout is tried
    passes = ([["moodboard"]] if first == "moodboard" else []) + [order]
    for k, lays in ((k, lays) for lays in passes for k in range(len(names), 0, -1)):
        for lay in lays:
            rects = arrange(sizes[:k], lay, g, "centre", box["w"], box["h"])
            if isinstance(rects, str):
                continue
            rects = [{**r, "x": r["x"] + box["x"], "y": r["y"] + box["y"]} for r in rects]
            if lay != "moodboard" and not pct and overlaps(list(enumerate(rects))):
                continue
            if lay == "moodboard" or pct:
                # every layered primer keeps at least half its cells uncovered; drop primers until it does
                z = rects[1:] + rects[:1] if lay == "moodboard" else rects
                if min(_shown(z, i) for i in range(len(z))) < 0.5:
                    continue
            plan = (k, lay, rects)
            break
        if plan:
            break
    if not plan:
        return _res(False, error="no layout fits the free area", unknown=unknown, too_large=too_large, free=box)
    k, lay, rects = plan
    placed, failed = {}, {}
    pairs = list(zip(names[:k], rects))
    if lay == "moodboard":
        pairs = pairs[1:] + pairs[:1]  # the centre window opens last, in front (see arrange)
    for n, r in pairs:
        wid, got, err = open_primer_window(api, cat[n]["path"], r)
        if not wid:
            failed[n] = err
            continue
        owned.add(wid)
        if got != r:
            got, merr = move_rect(api, wid, r)
            if merr:
                failed[n] = f"opened as {wid} but move failed: {merr}"
        placed[wid] = {"name": n, **(got or {})}
    if layered and placed:
        approve_overlaps(api, list(placed), approved)
    note = "fits" if lay == first else f"{first} did not fit; used {lay}"
    if not placed:
        return _res(False, error="no primer opened", failed=failed, unknown=unknown, too_large=too_large)
    return _res(True, layout=lay, window_ids=list(placed), windows=placed, dropped=names[k:],
                unknown=unknown, too_large=too_large, failed=failed, note=note)


def call_tool(api: httpx.Client, name: str, args: dict, owned: set[str],
              approved: Approvals | None = None) -> tuple[bool, str]:
    approved = {} if approved is None else approved
    st = api.get("/state").json()
    W, H = desktop_size(st)
    args = dict(args)
    if name == "place_window":
        slot = args.get("slot")
        if slot not in SLOTS:
            return _res(False, error=f"slot must be one of {SLOTS}")
        name, args = "move_window", {"window_id": args.get("window_id"), **slot_rect(slot, W, H)}
    if name == "arrange_windows":
        wins = {w.get("id"): w for w in st.get("windows", [])}
        req = args.get("window_ids") or []
        if not isinstance(req, list):
            return _res(False, error="window_ids must be a list of open window ids")
        unknown = [i for i in req if i not in wins]
        ids = [i for i in req if i in wins]
        if not ids:
            return _res(False, error="window_ids must list open window ids", unknown_ids=unknown)
        try:
            gap = max(0, min(int(args.get("gap", 2) or 0), 6))
        except (TypeError, ValueError):
            return _res(False, error="gap must be an integer")
        sizes = [((wins[i].get("rect") or {}).get("w", 20), (wins[i].get("rect") or {}).get("h", 8)) for i in ids]
        try:
            cols = max(0, min(int(args.get("columns") or 0), len(ids)))
        except (TypeError, ValueError):
            return _res(False, error="columns must be an integer")
        rects = arrange(sizes, str(args.get("layout")), gap, str(args.get("align") or "top"), W, H, cols)
        if isinstance(rects, str):
            return _res(False, error=rects, unknown_ids=unknown)
        placed, failed = {}, {}
        for i, r in zip(ids, rects):
            got, err = move_rect(api, i, r)
            if err:
                failed[i] = err
            else:
                placed[i] = got
        if not placed:
            return _res(False, error="no window moved", failed=failed, unknown_ids=unknown)
        if args.get("layout") == "cascade":
            for i in ids:
                if i in placed:
                    api.post(f"/windows/{i}/focus")
        if args.get("layout") in ("moodboard", "cascade"):
            approve_overlaps(api, list(placed), approved)
        return _res(True, layout=args.get("layout"), placed=placed, unknown_ids=unknown, failed=failed)
    if name == "compose_primers":
        return compose(api, st, args, owned, approved)
    if name == "find_primers":
        return _res(True, **find_primers(api, str(args.get("query") or args.get("word") or ""), W, H))
    if name == "open_primer":
        q = primer_catalogue(api).get(str(args.get("name", "")))
        if not q:
            return _res(False, error="unknown primer name; use a name from find_primers")
        pw, ph = primer_dims(q)
        if pw > W or ph > H:
            return _res(False, error=f"primer is {pw}x{ph}, larger than the {W}x{H} desktop")
        try:
            x = max(0, min(int(args.get("x", 0)), W - pw))
            y = max(0, min(int(args.get("y", 0)), H - ph))
        except (TypeError, ValueError):
            return _res(False, error="x and y must be integers")
        wid, rect, err = open_primer_window(api, q["path"], {"x": x, "y": y, "w": pw, "h": ph})
        if not wid:
            return _res(False, error=f"primer did not open: {err}")
        owned.add(wid)
        return _res(True, window_id=wid, **(rect or {}), **({"warning": err} if err else {}))
    method, path = ROUTES[name]
    wid = None
    if "{window_id}" in path:
        wid = args.pop("window_id", None) or args.pop("win_id", None)
        if not wid:
            return _res(False, error="window_id is required")
        if wid not in {w.get("id") for w in st.get("windows", [])}:
            return _res(False, error=f"no window {wid}; ids are in the current state")
        path = path.replace("{window_id}", str(wid))
    body: dict = {}
    if name == "open_window":
        body = {"type": args.get("type"), "title": args.get("title") or args.get("type")}
        if {"x", "y"} <= args.keys():
            body["rect"] = clamp_rect(args, W, H)
    elif name == "write_text":
        win = next(w for w in st["windows"] if w.get("id") == wid)
        if win.get("type") != "text_editor":
            return _res(False, error=f"{wid} is a {win.get('type')} window; write_text needs a text_editor")
        mode = args.get("mode") or "append"
        if mode not in ("append", "replace"):
            return _res(False, error="mode must be append or replace")
        old = str((win.get("props") or {}).get("content") or "")
        if isinstance(args.get("lines"), list):
            text = "\n".join(map(str, args["lines"]))
            if mode == "append" and old.strip() and not old.endswith("\n"):
                text = "\n" + text  # line-append: start on a new line
        elif isinstance(args.get("text") or args.get("content"), str):
            text = args.get("text") or args.get("content")
            if "\n" not in text:
                text = text.replace("\\n", "\n")  # a literal backslash-n with no real line break means a line break
        else:
            return _res(False, error="give lines (a list of strings) or text (a string)")
        body = {"content": text, "mode": mode}
        after = text if mode == "replace" else old + text
        line_count = sum(1 for ln in after.split("\n") if ln.strip())
    elif name == "write_figlet":
        body = {"text": str(args.get("text", "")), "font": str(args.get("font") or "standard")}
    elif name == "move_window":
        cur = next((w.get("rect") for w in st["windows"] if w.get("id") == wid), None) or {}
        body = clamp_rect({k: args.get(k, cur.get(k)) for k in "xywh"}, W, H)
    elif name == "set_theme":
        body = {"variant": args.get("variant")}
    elif name == "set_theme_mode":
        body = {"mode": args.get("mode")}
    r = api.request(method, path, json=body if method == "POST" else None)
    if not r.is_success:
        return _res(False, status=r.status_code, error=r.text[:300])
    try:
        data = r.json()
    except ValueError:
        data = {}
    if name == "open_window":
        new = data.get("id") or data.get("window_id") or (data.get("window") or {}).get("id")
        if new:
            owned.add(new)
            return _res(True, window_id=new, type=body["type"])
    if name == "move_window":
        got = data.get("rect") if isinstance(data, dict) else None
        return _res(True, window_id=wid, **(got or body), **({} if got else {"warning": "API returned no rect"}))
    if name == "write_text":
        return _res(True, window_id=wid, lines=line_count)
    if name == "write_figlet":
        return _res(True, window_id=wid, font=body["font"])
    return _res(True, **({"window_id": wid} if wid else {}))


def _client(x, timeout: float) -> httpx.Client:
    return x if isinstance(x, httpx.Client) else httpx.Client(base_url=x, timeout=timeout)


STALE = "(superseded; the latest # CURRENT STATE is below)"


def _compact_history(messages: list[dict], goal: str, upto: int) -> None:
    """Keep one copy of the desktop state: the goal message loses its first state block, earlier state-only
    user turns and earlier read_screen results are replaced by a short marker."""
    messages[1]["content"] = f"Goal: {goal}"
    for m in messages[2:upto]:
        c = m.get("content")
        if m["role"] == "user" and isinstance(c, str) and "# CURRENT STATE" in c:
            m["content"] = STALE
        elif m["role"] == "tool" and m.get("_screen"):
            m["content"] = "(earlier read_screen output) " + STALE


def _llm_turn(llm: httpx.Client, payload: dict) -> tuple[dict | None, dict, str | None]:
    """One chat completion. Returns (message, raw response, error)."""
    try:
        r = llm.post("/v1/chat/completions", json=payload)
        resp = r.json()
    except (httpx.HTTPError, ValueError) as e:
        return None, {}, f"{type(e).__name__}: {str(e)[:200]}"
    if not isinstance(resp, dict) or not resp.get("choices"):
        return None, resp if isinstance(resp, dict) else {}, f"no choices in reply: {str(resp)[:200]}"
    msg = (resp["choices"][0] or {}).get("message") or {}
    return msg, resp, None


def run_goal(goal: str, api, llm, steps: int = 16, think: bool = False, *, tools: list[str] | None = None,
             temperature: float = 0.3, speak: bool = False, voice: bool = False, log=None,
             verbose: bool = False, require: dict | None = None) -> dict:
    """Run one goal. api/llm are base URLs or httpx.Clients. Returns
    {"goal", "steps": [...], "summary": {...}, "final_state": {...}}. log: optional callable(dict).
    speak: offer the speak tool; voice: actually run macOS say for it.
    require: {"counts": [{"type", "min"}], "wants_text": bool} for the finish gate; when None, one
    extract_requirements call reads it from the goal. If that fails: no count gate, and wants_text turns on
    once the run calls write_text."""
    api, llm = _client(api, 30), _client(llm, 300)
    log = log or (lambda rec: None)
    trace = os.environ.get("LOCAL_AGENT_TRACE")  # append every record here too, for eval/watch.py
    if trace:
        _inner = log
        def log(rec: dict) -> None:  # noqa: E306
            _inner(rec)
            with open(trace, "a") as tf:
                tf.write(json.dumps(rec) + "\n")
    names = list(tools or DEFAULT_TOOLS)
    if speak and "speak" not in names:
        names.append("speak")
    owned: set[str] = set()
    approved: Approvals = {}
    req_fallback = False
    if require is not None:
        req = require
    else:
        req = extract_requirements(llm, goal)
        if req is None:
            req, req_fallback = {"counts": [], "wants_text": False}, True
            print("local_agent: requirement extraction failed; no count gate, wants_text follows write_text",
                  file=sys.stderr, flush=True)
    st = screen_state(api, owned)
    W, H = st["desktop"]["w"], st["desktop"]["h"]
    messages = [
        {"role": "system", "content": SYSTEM.format(w=W, h=H, speech=SPEECH if speak else "")},
        {"role": "user", "content": f"Goal: {goal}\n\n{state_block(st)}"},
    ]
    log({"event": "start", "goal": goal, "think": think, "tools": names, "require": req,
         "require_fallback": req_fallback})

    records, spoken = [], []
    calls_ok = calls_bad = refused_done = llm_errors = 0
    gen_tok = gen_ms = prompt_tok = prompt_ms = 0.0
    finished = False
    dirty = True  # no successful read_screen since the last desktop change (or since the start)
    step = 0
    bad_in_row = 0
    for step in range(1, steps + 1):
        t0 = time.time()
        mark = len(messages)  # messages before this turn; older screens and states get compacted
        msg, resp, err = _llm_turn(llm, {
            "messages": [{k: v for k, v in m.items() if not k.startswith("_")} for m in messages],
            "tools": tool_specs(names, [w["id"] for w in st["windows"]], W, H),
            "tool_choice": "auto", "temperature": temperature, "max_tokens": 1024 if not think else 4096,
            "chat_template_kwargs": {"enable_thinking": think},
        })
        wall = time.time() - t0
        if err:
            llm_errors += 1; bad_in_row += 1
            log({"event": "llm_error", "step": step, "error": err, "resp": resp})
            if verbose:
                print(f"[{step}] LLM error: {err}", flush=True)
            if bad_in_row >= 3:
                break
            continue
        tm = resp.get("timings", {})
        gen_tok += tm.get("predicted_n", 0); gen_ms += tm.get("predicted_ms", 0)
        prompt_tok += tm.get("prompt_n", 0); prompt_ms += tm.get("prompt_ms", 0)
        tcs = [tc for tc in (msg.get("tool_calls") or []) if isinstance(tc, dict) and isinstance(tc.get("function"), dict)]
        if not tcs and not (msg.get("content") or "").strip():
            llm_errors += 1; bad_in_row += 1
            log({"event": "llm_empty", "step": step, "resp": resp})
            if bad_in_row >= 3:
                break
        else:
            bad_in_row = 0
        messages.append({"role": "assistant", **{k: v for k, v in msg.items() if k in ("content", "tool_calls") and v}})
        results = []
        for tc in tcs:
            name = str(tc["function"].get("name") or "")
            raw = tc["function"].get("arguments") or "{}"
            screen = False
            if finished:  # finish_task already succeeded in this reply: nothing more is dispatched
                ok, out, args = *_res(False, error="not run: finish_task already succeeded"), None
                results.append({"name": name, "args": raw, "ok": ok, "result": out, "skipped": True})
                messages.append({"role": "tool", "tool_call_id": tc.get("id", name), "content": out})
                continue
            try:
                args = json.loads(raw) if isinstance(raw, str) else raw
            except json.JSONDecodeError:
                args = None
                ok, out = _res(False, error=f"arguments are not valid JSON: {str(raw)[:200]}")
            else:
                if not isinstance(args, dict):
                    ok, out = _res(False, error=f"arguments must be a JSON object, got {type(args).__name__}")
                elif name not in names:
                    ok, out = _res(False, error=f"unknown tool {name}")
                elif name == "finish_task":
                    cur = screen_state(api, owned)
                    bl = done_blockers(cur, owned, approved, req)
                    if dirty:
                        # Read the screen for the model instead of only refusing: a 4B model told
                        # "call read_screen" repeats finish_task until it runs out of steps.
                        shot, shot_ok = look_text(api, owned)
                        dirty = not shot_ok
                        screen = screen or shot_ok
                        nxt = ("still to fix: " + "; ".join(bl)) if bl else \
                            "no blockers. If this screen meets the goal, call finish_task again; otherwise make the missing change."
                        ok, out = False, json.dumps({"ok": False, "refused": ["you had not read the screen since your last change"]},
                                                    separators=(",", ":")) + "\nSCREEN (read for you):\n" + shot + "\nNEXT: " + nxt
                        refused_done += 1
                    elif bl:
                        ok, out = _res(False, refused=bl)
                        refused_done += 1
                    else:
                        ok, out, finished = *_res(True), True
                elif name == "read_screen":
                    out, shot_ok = look_text(api, owned)
                    ok, screen = True, True
                    dirty = dirty and not shot_ok
                    bl = done_blockers(screen_state(api, owned), owned, approved, req)
                    if not shot_ok:
                        bl = ["the screenshot failed; call read_screen again"] + bl
                    # tell the model what to do next: without this Bolt can loop on read_screen until it runs out of steps
                    out += ("\nNEXT: still to fix: " + "; ".join(bl)) if bl else \
                        "\nNEXT: no blockers. If the goal is met, call finish_task now; otherwise make the missing change."
                elif name == "list_windows":
                    ok, out = True, state_block(screen_state(api, owned))
                elif name == "speak":
                    ch, line = args.get("character"), str(args.get("line") or "").strip()
                    n = len(line.split())
                    if ch not in SAY_VOICES or not line:
                        ok, out = _res(False, error="character must be wib, wob or scramble and line non-empty")
                    elif n > SPEAK_MAX_WORDS:
                        ok, out = _res(False, error=f"line has {n} words; the limit is {SPEAK_MAX_WORDS}")
                    else:
                        if voice:
                            say(ch, line)
                        spoken.append({"step": step, "character": ch, "line": line})
                        ok, out = _res(True, spoken=ch)
                else:
                    try:
                        ok, out = call_tool(api, name, args, owned, approved)
                    except Exception as e:  # noqa: BLE001
                        ok, out = _res(False, error=str(e)[:300])
                    dirty = dirty or (ok and name not in NO_CHANGE)
                    if req_fallback and name == "write_text":
                        req["wants_text"] = True
            calls_ok += ok; calls_bad += not ok
            results.append({"name": name, "args": args, "ok": ok, "result": out[:600]})
            messages.append({"role": "tool", "tool_call_id": tc.get("id", name), "content": out,
                             **({"_screen": True} if screen else {})})
            if verbose:
                print(f"[{step}] {'ok ' if ok else 'ERR'} {name} {json.dumps(args)[:120]} -> {out[:100]!r}", flush=True)
        if not tcs and verbose:
            print(f"[{step}] text: {(msg.get('content') or '')[:200]}", flush=True)
        rec = {"event": "step", "step": step, "wall_s": round(wall, 2), "content": msg.get("content"),
               "reasoning": msg.get("reasoning_content"), "tool_calls": results, "timings": tm,
               "usage": resp.get("usage")}
        records.append(rec)
        log(rec)
        if finished:
            break
        st = screen_state(api, owned)
        _compact_history(messages, goal, mark)
        nudge = "Call a tool. When the goal is complete, call read_screen, then finish_task.\n\n" if not tcs else ""
        messages.append({"role": "user", "content": nudge + state_block(st)})

    final = screen_state(api, owned)
    total = calls_ok + calls_bad
    summary = {
        "event": "end", "goal": goal, "steps": step, "finished": finished,
        "tool_calls": total, "tool_calls_ok": calls_ok, "done_refused": refused_done, "llm_errors": llm_errors,
        "success_rate": round(calls_ok / total, 3) if total else None,
        "gen_tok_per_s": round(gen_tok / (gen_ms / 1000), 1) if gen_ms else None,
        "prompt_tok_per_s": round(prompt_tok / (prompt_ms / 1000), 1) if prompt_ms else None,
        "spoken": spoken, "final_screen": state_block(final),
    }
    log(summary)
    final.pop("_raw", None)
    return {"goal": goal, "steps": records, "summary": summary, "final_state": final}


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--goal", required=True)
    ap.add_argument("--api", default="http://127.0.0.1:8089")
    ap.add_argument("--llm", default="http://127.0.0.1:8080")
    ap.add_argument("--steps", type=int, default=16)
    ap.add_argument("--think", action="store_true", help="turn model thinking on (off by default)")
    ap.add_argument("--tools", default=",".join(DEFAULT_TOOLS), help="comma list of tool names to expose")
    ap.add_argument("--speak", action="store_true", help="offer the speak tool and run macOS say")
    ap.add_argument("--temperature", type=float, default=0.3)
    ap.add_argument("--log", default=None)
    a = ap.parse_args()

    log_path = Path(a.log or f"logs/local_agent/{time.strftime('%Y%m%d-%H%M%S')}.jsonl")
    log_path.parent.mkdir(parents=True, exist_ok=True)
    with log_path.open("a") as logf:
        def log(rec: dict) -> None:
            logf.write(json.dumps(rec) + "\n")
            logf.flush()
        out = run_goal(a.goal, a.api, a.llm, a.steps, a.think, tools=a.tools.split(","),
                       temperature=a.temperature, speak=a.speak, voice=a.speak, log=log, verbose=True)
    s = {k: v for k, v in out["summary"].items() if k != "final_screen"}
    print(json.dumps(s, indent=1))
    print("log:", log_path)


if __name__ == "__main__":
    main()
