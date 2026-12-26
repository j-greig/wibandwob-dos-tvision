# /// script
# requires-python = ">=3.11"
# dependencies = ["httpx"]
# ///
"""Prove the checks against a live API (default http://127.0.0.1:8191, instance localagent-eval).

1. Every goal: setup + oracle must PASS its check.
2. Every goal: setup alone (the agent did nothing) must FAIL, and so must oracle then close_all.
3. WRONG: hand-scripted wrong end states, each must FAIL the named goal's check.

    uv run tools/local_agent/eval/test_checks.py [--api URL]
"""
import argparse
import json
import sys
from pathlib import Path

import httpx

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from checks import run_check  # noqa: E402
from ops import run_ops  # noqa: E402


def O(a, t="text_editor", title=None, rect=None):
    b = {"type": t, **({"title": title} if title else {}), **({"rect": dict(zip("xywh", rect))} if rect else {})}
    return {"op": "open", "as": a, "body": b}


# goal id -> wrong ops run after that goal's setup. Each must fail the goal's check.
def P(a, name, x=0, y=0):
    return {"op": "primer", "as": a, "name": name, "x": x, "y": y}


WRONG = {
    "open-01": [O("a", "life")],                                           # wrong type
    "open-13": [O("a", rect=(10, 5, 50, 14))],                             # height off by one
    "text-03": [O("a"), {"op": "text", "win": "a", "content": "milk\neggs"}],       # bread missing
    "text-04": [O("a", title="Todo")],                                     # window but no text
    "figlet-01": [O("a"), {"op": "text", "win": "a", "content": "HELLO"}],          # plain text, no figlet
    "layout-01": [O("a", rect=(0, 2, 90, 20)), O("b", rect=(60, 2, 90, 20))],       # row but overlapping
    "layout-07": [O(c, "test_pattern", rect=(40 * i, 0, 38, 20)) for i, c in enumerate("abcd")],  # 1x4, not 2x2
    "layout-09": [O("a", rect=(80, 0, 78, 46)), O("b", "life", rect=(0, 0, 78, 46))],  # sides swapped
    "layout-14": [O("a", "life"), O("b", "life"), O("c", "life")],        # three windows, not cascaded
    "resize-02": [{"op": "move", "win": "s", "w": 60, "h": 19}],           # one short
    "multi-03": [O("a", "life", rect=(0, 0, 78, 22)), O("b", "cube", rect=(80, 0, 78, 22)),
                 O("c", "orbit", rect=(0, 24, 78, 22)), O("d", "life", rect=(80, 24, 78, 22))],  # wrong type
    "cleanup-03": [{"op": "close", "win": "a"}, {"op": "close", "win": "b"}],  # closed the one to keep
    "layout-13": [O("a", rect=(0, 0, 100, 30)), O("b", rect=(100, 40, 80, 20))],  # overlap-free but off the desktop
    "focus-01": [{"op": "focus", "win": "c"}],                             # wrong window in front
    "primer-01": [P("a", "cat-classic-small", 2, 2), P("b", "being-wibbler", 22, 2),
                  P("c", "being-wobbler", 40, 2)],                          # wobbler instead of the flag tower
    "primer-02": [P("a", "cat-classic-small", 2, 2), P("b", "being-wibbler", 22, 2),
                  P("c", "cat-mjau-long-cat-asleep", 40, 2)],               # a wibbler is not a cat
    "primer-03": [P("b", "being-wibbler", 10, 5), P("c", "being-wibbler", 90, 2)],  # covers the Keep window
    "primer-04": [P(c, n, 4 + 45 * i, 2) for i, (c, n) in enumerate(
        [("a", "place-castle-tower-www-flag"), ("b", "place-castle-tower-in-a-cube"),
         ("c", "place-castle-tower-walking-anim")])],                       # three, and none overlap
    "primer-05": [P("a", "place-island-ground", 0, 0), P("b", "place-island-ground", 0, 10)],  # overlapping
}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--api", default="http://127.0.0.1:8191")
    ap.add_argument("--only", default="", help="comma-separated goal id prefixes (e.g. hard- to check new goals)")
    a = ap.parse_args()
    api = httpx.Client(base_url=a.api, timeout=30)
    goals = {g["id"]: g for g in (json.loads(l) for l in (HERE / "goals.jsonl").read_text().splitlines() if l.strip())}
    if a.only:
        goals = {k: v for k, v in goals.items() if k.startswith(tuple(a.only.split(",")))}
    bad = 0

    def end_state(g, extra=None, oracle=False, close_after=False):
        api.post("/windows/close_all", json={})
        ids = run_ops(api, g.get("setup", []))
        if oracle:
            run_ops(api, g["oracle"], ids)
        if extra:
            run_ops(api, extra, ids)
        if close_after:
            api.post("/windows/close_all", json={})
        return api.get("/state").json()

    for gid, g in goals.items():
        ok, why = run_check(g["check"], end_state(g, oracle=True), g["args"])
        if not ok:
            bad += 1; print(f"BAD  oracle should pass: {gid}: {why}")
        ok, why = run_check(g["check"], end_state(g), g["args"])
        if ok:
            bad += 1; print(f"BAD  no-op should fail: {gid}: {why}")
        ok, why = run_check(g["check"], end_state(g, oracle=True, close_after=True), g["args"])
        if ok and g["check"] != "empty":
            bad += 1; print(f"BAD  closed-all should fail: {gid}: {why}")
    print(f"{len(goals)} goals: oracle pass / no-op fail / closed-all fail checked, {bad} problems so far")

    for gid, ops in WRONG.items():
        if gid not in goals:
            continue
        g = goals[gid]
        ok, why = run_check(g["check"], end_state(g, extra=ops), g["args"])
        print(f"{'BAD ' if ok else 'ok  '} wrong state fails {gid}: {why[:100]}")
        bad += ok
    api.post("/windows/close_all", json={})
    print("RESULT", "all good" if bad == 0 else f"{bad} problems")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
