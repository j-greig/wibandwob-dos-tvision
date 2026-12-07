# /// script
# requires-python = ">=3.11"
# dependencies = ["httpx"]
# ///
"""Local-model agent loop for WibWob-DOS.

A model served by llama-server (OpenAI-compatible /v1/chat/completions, started
with --jinja) drives the running WibWob-DOS API through a short list of tools.
The tool schemas come from the API's own /openapi.json; TOOLS below only picks
which endpoints to expose and renames them. The harness adds three client-side
tools: `look` (screen state as text), `place` (window into a named slot) and `done`.

Harness guarantees:
- every state message carries the desktop size, each window's rect and the free space;
- every rect sent to the API is clamped so the window stays on the desktop;
- `done` is refused unless `look` was called after the last screen-changing call;
- tool schemas carry enums (window types, live window ids), min/max on x, y, w, h
  and required fields, rebuilt each turn from the live state.

    uv run tools/local_agent/loop.py --goal "open a window and write a haiku in it"

Importable: run_goal(goal, api, llm, steps, think) -> dict (steps + final state).

Flags: --api (default http://127.0.0.1:8089), --llm (default http://127.0.0.1:8080),
--steps N, --think, --log path.jsonl, --tools a,b,c.
"""
from __future__ import annotations

import argparse
import copy
import json
import time
from pathlib import Path

import httpx

# name -> (method, path, description)
TOOLS: dict[str, tuple[str, str, str]] = {
    "get_state": ("GET", "/state", "List open windows with id, type, title and rect, plus desktop size and free space."),
    "open_window": ("POST", "/windows", "Open a new window. Use type text_editor for writing text. rect is optional: {x,y,w,h} in cells. To position it, prefer place after opening."),
    "send_text": ("POST", "/windows/{win_id}/send_text", "Type text into a text_editor window. Use \\n for new lines."),
    "send_figlet": ("POST", "/windows/{win_id}/send_figlet", "Write big FIGlet letters into a text_editor window."),
    "move_window": ("POST", "/windows/{win_id}/move", "Move and resize a window to an exact rect: x, y, w, h in cells. Prefer place for standard layouts."),
    "focus_window": ("POST", "/windows/{win_id}/focus", "Bring a window to the front."),
    "close_window": ("POST", "/windows/{win_id}/close", "Close a window."),
    "tile_windows": ("POST", "/windows/tile", "Tile all windows as full-width rows. Undoes any placement; never use it when the goal names positions."),
    "cascade_windows": ("POST", "/windows/cascade", "Cascade all windows."),
    "close_all": ("POST", "/windows/close_all", "Close every window."),
    "set_theme": ("POST", "/theme/variant", "Change the colour theme of the whole desktop: monochrome, dark_pastel or ega."),
    "set_theme_mode": ("POST", "/theme/mode", "Switch the desktop between light and dark."),
}
# tile/cascade undo placements (the observed failure), so they are off unless --tools names them.
DEFAULT_TOOLS = ["get_state", "open_window", "send_text", "send_figlet", "move_window",
                 "focus_window", "close_window", "close_all", "set_theme", "set_theme_mode"]
READ_ONLY = {"get_state", "look", "done"}
# A 2B model does better with a short enum than with 34 window types.
WINDOW_TYPES = ["text_editor", "test_pattern", "gradient", "life", "orbit", "cube", "verse", "paint"]
DROP_FIELDS = {"actor", "cps", "ms", "ease", "props", "position"}
SLOTS = ["left", "right", "top", "bottom", "top-left", "top-right", "bottom-left", "bottom-right",
         "centre", "thirds-1", "thirds-2", "thirds-3", "full"]
MIN_W, MIN_H = 12, 5

SYSTEM = """You control WibWob-DOS, a Turbo Vision text-mode desktop, through tools.
The desktop is {w}x{h} cells; x runs 0..{w} left to right, y runs 0..{h} top to bottom.
Work step by step: call one tool, read the result, then call the next.
Window ids come from tool results and the screen state. Every screen state lists each window's rect and the free space.
To position a window use place(window_id, slot). Slots: left, right, top, bottom, top-left, top-right,
bottom-left, bottom-right, centre, thirds-1, thirds-2, thirds-3 (three columns, left to right), full.
Before done, call look and check the screen matches the goal. done is refused until you have looked.

Always act through tool calls, never by writing a call as text.

Worked example 1, goal "three windows in a row": first call the open_window tool with type gradient;
the result gives its id. Then call the place tool with that id and slot thirds-1. Open a life window
and place it in thirds-2, open an orbit window and place it in thirds-3. Call the look tool, see three
windows side by side with no overlap, then call the done tool.

Worked example 2, goal "title card HI with a cube on the right": call open_window with type text_editor
and title HI, call send_figlet on its id with text HI, call place with slot left. Open a cube window and
place it with slot right. Call look, see HI in big letters on the left and the cube on the right, call done."""

DONE_TOOL = {"type": "function", "function": {
    "name": "done", "description": "Call when the goal is complete. Refused unless look was called after the last change.",
    "parameters": {"type": "object", "properties": {"summary": {"type": "string"}}, "required": ["summary"]}}}
LOOK_TOOL = {"type": "function", "function": {
    "name": "look", "description": "Return the screen as text: desktop size, every window rect, free space, overlaps and visible text.",
    "parameters": {"type": "object", "properties": {}, "required": []}}}


def place_tool(ids: list[str]) -> dict:
    wid: dict = {"type": "string", "description": "window id"}
    if ids:
        wid["enum"] = ids
    return {"type": "function", "function": {
        "name": "place", "description": "Put a window into a named slot of the desktop. The harness works out the rect.",
        "parameters": {"type": "object", "properties": {"window_id": wid, "slot": {"type": "string", "enum": SLOTS}},
                       "required": ["window_id", "slot"]}}}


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

def screen_state(api: httpx.Client) -> dict:
    s = api.get("/state").json()
    W, H = desktop_size(s)
    wins = [{"id": w.get("id"), "type": w.get("type"), "title": w.get("title"), "rect": w.get("rect")}
            for w in s.get("windows", [])]
    rects = [w["rect"] for w in wins if w["rect"]]
    off = [w["id"] for w in wins if w["rect"] and (w["rect"]["x"] < 0 or w["rect"]["y"] < 0
           or w["rect"]["x"] + w["rect"]["w"] > W or w["rect"]["y"] + w["rect"]["h"] > H)]
    return {"desktop": {"w": W, "h": H}, "windows": wins, "free": free_rects(rects, W, H),
            "overlaps": overlaps([(w["id"], w["rect"]) for w in wins if w["rect"]]), "off_screen": off}


def state_text(st: dict) -> str:
    return json.dumps(st, separators=(",", ":"))


def look_text(api: httpx.Client, max_chars: int = 1800) -> str:
    st = screen_state(api)
    lines = [f"desktop {st['desktop']['w']}x{st['desktop']['h']}"]
    for w in st["windows"]:
        r = w["rect"]
        lines.append(f"window {w['id']} {w['type']} '{w['title']}' x={r['x']} y={r['y']} w={r['w']} h={r['h']}"
                     f" (right edge {r['x'] + r['w']}, bottom {r['y'] + r['h']})")
    if not st["windows"]:
        lines.append("no windows open")
    lines.append("overlaps: " + (", ".join(st["overlaps"]) or "none"))
    lines.append("off screen: " + (", ".join(st["off_screen"]) or "none"))
    lines.append("free: " + (", ".join(f"x={f['x']} y={f['y']} w={f['w']} h={f['h']}" for f in st["free"]) or "none"))
    if st["overlaps"]:
        lines.append(f"WARNING: windows overlap ({', '.join(st['overlaps'])}). If the goal wants them apart, use place before done.")
    try:
        shot = api.post("/screenshot", json={}).json()
        rows = Path(shot["path"]).read_text(errors="replace").splitlines()
        body = [r for r in rows if not r.startswith(("===", "Size:", "Corruption:"))]
        txt = []
        for r in body[1:-1]:  # drop menu bar and status line
            r = r.replace("▒", " ").replace("░", " ").rstrip()
            if r.strip():
                txt.append(r)
        lines.append("screen text:")
        lines.extend(txt)
    except Exception as e:  # noqa: BLE001
        lines.append(f"screen text unavailable: {e}")
    return "\n".join(lines)[:max_chars]


# ---------- schemas ----------

def resolve(schema: dict, comps: dict) -> dict:
    """Inline $refs and collapse pydantic's anyOf[X, null] into X."""
    if "$ref" in schema:
        return resolve(comps[schema["$ref"].split("/")[-1]], comps)
    if "anyOf" in schema:
        alts = [a for a in schema["anyOf"] if a.get("type") != "null"]
        if len(alts) == 1:
            out = resolve(alts[0], comps)
            if "description" in schema:
                out["description"] = schema["description"]
            return out
    out = {k: v for k, v in schema.items() if k not in ("title", "default", "additionalProperties")}
    if "properties" in out:
        out["properties"] = {k: resolve(v, comps) for k, v in out["properties"].items()}
    if "items" in out:
        out["items"] = resolve(out["items"], comps)
    return out


def bound_xywh(props: dict, W: int, H: int) -> None:
    lim = {"x": (0, W - MIN_W), "y": (0, H - MIN_H), "w": (MIN_W, W), "h": (MIN_H, H)}
    for k, v in props.items():
        if k in lim and v.get("type") == "integer":
            v["minimum"], v["maximum"] = lim[k]
        if v.get("type") == "object" and "properties" in v:
            bound_xywh(v["properties"], W, H)
            v["required"] = [k2 for k2 in ("x", "y", "w", "h") if k2 in v["properties"]] or v.get("required", [])


def build_base_tools(openapi: dict, names: list[str]) -> list[dict]:
    comps = openapi.get("components", {}).get("schemas", {})
    tools = []
    for name in names:
        method, path, desc = TOOLS[name]
        op = openapi["paths"][path][method.lower()]
        props: dict = {}
        required: list[str] = []
        for p in op.get("parameters", []):
            if p.get("in") == "path":
                props[p["name"]] = {"type": "string", "description": "window id"}
                required.append(p["name"])
        body = op.get("requestBody", {}).get("content", {}).get("application/json", {}).get("schema")
        if body:
            b = resolve(body, comps)
            for k, v in b.get("properties", {}).items():
                if k in DROP_FIELDS:
                    continue
                if k == "type":
                    v = {"type": "string", "enum": WINDOW_TYPES, "description": "window type"}
                if k == "mode" and name == "send_text":
                    # insert writes at the cursor and the API cannot read it back; offer only these two
                    v = {"type": "string", "enum": ["append", "replace"],
                         "description": "append adds after existing text (default); replace clears the window first"}
                props[k] = v
            required += [r for r in b.get("required", []) if r not in DROP_FIELDS]
        if name == "move_window":
            required += [k for k in ("x", "y", "w", "h") if k in props]
        tools.append({"type": "function", "function": {
            "name": name, "description": desc,
            "parameters": {"type": "object", "properties": props, "required": list(dict.fromkeys(required))}}})
    return tools


def live_tools(base: list[dict], st: dict) -> list[dict]:
    """Per-turn schemas: desktop bounds on x/y/w/h and the live window ids as an enum."""
    W, H = st["desktop"]["w"], st["desktop"]["h"]
    ids = [w["id"] for w in st["windows"]]
    tools = copy.deepcopy(base)
    for t in tools:
        props = t["function"]["parameters"]["properties"]
        bound_xywh(props, W, H)
        if "win_id" in props and ids:
            props["win_id"]["enum"] = ids
    return tools + [place_tool(ids), LOOK_TOOL, DONE_TOOL]


# ---------- calls ----------

def call_tool(api: httpx.Client, name: str, args: dict) -> tuple[bool, str]:
    st = api.get("/state").json()
    W, H = desktop_size(st)
    args = dict(args)
    if name == "place":
        wid, slot = args.get("window_id"), args.get("slot")
        if slot not in SLOTS:
            return False, f"error: slot must be one of {SLOTS}"
        if not wid:
            return False, "error: window_id is required"
        name, args = "move_window", {"win_id": wid, **slot_rect(slot, W, H)}
    method, path, _ = TOOLS[name]
    if "{win_id}" in path:
        wid = args.pop("win_id", None) or args.pop("window_id", None)
        if not wid:
            return False, "error: win_id is required"
        path = path.replace("{win_id}", str(wid))
    if name == "open_window":
        if "rect" not in args and {"x", "y"} <= args.keys():
            args["rect"] = {k: args.pop(k) for k in ("x", "y", "w", "h") if k in args}
        if isinstance(args.get("rect"), dict):
            args["rect"] = clamp_rect(args["rect"], W, H)
    if name == "move_window":
        cur = next((w.get("rect") for w in st.get("windows", []) if w.get("id") == path.split("/")[2]), None) or {}
        merged = {k: args.get(k, cur.get(k)) for k in ("x", "y", "w", "h")}
        args.update(clamp_rect(merged, W, H))
    r = api.request(method, path, json=args if method == "POST" else None)
    text = r.text[:800]
    clamped = ""
    if name in ("open_window", "move_window") and r.is_success:
        rr = args.get("rect", {k: args.get(k) for k in ("x", "y", "w", "h")})
        clamped = f" [rect sent: x={rr.get('x')} y={rr.get('y')} w={rr.get('w')} h={rr.get('h')}]"
    return r.is_success, f"HTTP {r.status_code}: {text}{clamped}"


def _client(x, timeout: float) -> httpx.Client:
    return x if isinstance(x, httpx.Client) else httpx.Client(base_url=x, timeout=timeout)


def run_goal(goal: str, api, llm, steps: int = 16, think: bool = False, *, tools: list[str] | None = None,
             temperature: float = 0.3, log=None, verbose: bool = False) -> dict:
    """Run one goal. api/llm are base URLs or httpx.Clients. Returns
    {"goal", "steps": [...], "summary": {...}, "final_state": {...}}. log: optional callable(dict)."""
    api, llm = _client(api, 30), _client(llm, 300)
    log = log or (lambda rec: None)
    base = build_base_tools(api.get("/openapi.json").json(), tools or DEFAULT_TOOLS)
    st = screen_state(api)
    messages = [
        {"role": "system", "content": SYSTEM.format(w=st["desktop"]["w"], h=st["desktop"]["h"])},
        {"role": "user", "content": f"Goal: {goal}\nCurrent screen: {state_text(st)}"},
    ]
    log({"event": "start", "goal": goal, "think": think,
         "tools": [t["function"]["name"] for t in live_tools(base, st)]})

    records = []
    calls_ok = calls_bad = refused_done = 0
    gen_tok = gen_ms = prompt_tok = prompt_ms = 0.0
    finished = False
    dirty = False  # a screen-changing call happened since the last look
    step = 0
    for step in range(1, steps + 1):
        t0 = time.time()
        resp = llm.post("/v1/chat/completions", json={
            "messages": messages, "tools": live_tools(base, st), "tool_choice": "auto",
            "temperature": temperature, "max_tokens": 1024 if not think else 4096,
            "chat_template_kwargs": {"enable_thinking": think},
        }).json()
        wall = time.time() - t0
        if "choices" not in resp:
            log({"event": "llm_error", "step": step, "resp": resp})
            break
        msg = resp["choices"][0]["message"]
        tm = resp.get("timings", {})
        gen_tok += tm.get("predicted_n", 0); gen_ms += tm.get("predicted_ms", 0)
        prompt_tok += tm.get("prompt_n", 0); prompt_ms += tm.get("prompt_ms", 0)
        tcs = msg.get("tool_calls") or []
        messages.append({k: v for k, v in msg.items() if k in ("role", "content", "tool_calls") and v})
        results = []
        for tc in tcs:
            name = tc["function"]["name"]
            raw = tc["function"].get("arguments") or "{}"
            try:
                args = json.loads(raw) if isinstance(raw, str) else raw
            except json.JSONDecodeError:
                ok, out, args = False, f"error: arguments are not valid JSON: {raw[:200]}", None
            else:
                if name == "done":
                    if dirty:
                        ok, out = False, "refused: call look first and check the screen matches the goal"
                        refused_done += 1
                    else:
                        ok, out, finished = True, "ok", True
                elif name == "look":
                    ok, out, dirty = True, look_text(api), False
                elif name == "get_state":
                    ok, out = True, state_text(screen_state(api))
                elif name != "place" and name not in TOOLS:
                    ok, out = False, f"error: unknown tool {name}"
                else:
                    try:
                        ok, out = call_tool(api, name, args)
                    except Exception as e:  # noqa: BLE001
                        ok, out = False, f"error: {e}"
                    dirty = True
            calls_ok += ok; calls_bad += not ok
            results.append({"name": name, "args": args, "ok": ok, "result": out[:600]})
            messages.append({"role": "tool", "tool_call_id": tc.get("id", name), "content": out})
            if verbose:
                print(f"[{step}] {'ok ' if ok else 'ERR'} {name} {json.dumps(args)[:120]} -> {out[:100]!r}")
        if not tcs and verbose:
            print(f"[{step}] text: {(msg.get('content') or '')[:200]}")
        rec = {"event": "step", "step": step, "wall_s": round(wall, 2), "content": msg.get("content"),
               "reasoning": msg.get("reasoning_content"), "tool_calls": results, "timings": tm,
               "usage": resp.get("usage")}
        records.append(rec)
        log(rec)
        if finished:
            break
        st = screen_state(api)
        if not tcs:
            messages.append({"role": "user", "content": "Use a tool. Call look, then done when the goal is complete."
                             f"\nCurrent screen: {state_text(st)}"})
        else:
            messages.append({"role": "user", "content": f"Current screen: {state_text(st)}"})

    final = screen_state(api)
    total = calls_ok + calls_bad
    summary = {
        "event": "end", "goal": goal, "steps": step, "finished": finished,
        "tool_calls": total, "tool_calls_ok": calls_ok, "done_refused": refused_done,
        "success_rate": round(calls_ok / total, 3) if total else None,
        "gen_tok_per_s": round(gen_tok / (gen_ms / 1000), 1) if gen_ms else None,
        "prompt_tok_per_s": round(prompt_tok / (prompt_ms / 1000), 1) if prompt_ms else None,
        "final_screen": state_text(final),
    }
    log(summary)
    return {"goal": goal, "steps": records, "summary": summary, "final_state": final}


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--goal", required=True)
    ap.add_argument("--api", default="http://127.0.0.1:8089")
    ap.add_argument("--llm", default="http://127.0.0.1:8080")
    ap.add_argument("--steps", type=int, default=16)
    ap.add_argument("--think", action="store_true", help="turn model thinking on (off by default)")
    ap.add_argument("--tools", default=",".join(DEFAULT_TOOLS), help="comma list of API tool names to expose")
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
                       temperature=a.temperature, log=log, verbose=True)
    print(json.dumps(out["summary"], indent=1))
    print("log:", log_path)


if __name__ == "__main__":
    main()
