# /// script
# requires-python = ">=3.11"
# dependencies = ["httpx"]
# ///
"""Run the local-agent eval: each goal in goals.jsonl is given to loop.run_goal, then the final
GET /state is judged by the goal's check (checks.py). No model judging.

    uv run tools/local_agent/eval/run_eval.py --llm http://127.0.0.1:8180 --api http://127.0.0.1:8191 \
        [--limit N] [--out results.jsonl] [--steps 12] [--think] [--only cat,cat] [--stub]

Per goal: close all windows, run the goal's `setup` ops, call loop.run_goal(goal_text, api, llm,
steps, think, require=goal["require"] if present), read /state, run the check. results.jsonl gets one line per goal (id, category,
goal, passed, reason, seconds, run_goal's return value if it is a dict). Prints the pass rate
overall and per category. --stub skips the model: it runs the goal's `oracle` ops instead, which
tests the harness without a model.
"""
from __future__ import annotations

import argparse
import importlib.util
import json
import sys
import time
from collections import defaultdict
from pathlib import Path

import httpx

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from checks import run_check  # noqa: E402
from ops import run_ops  # noqa: E402


def load_run_goal():
    spec = importlib.util.spec_from_file_location("local_agent_loop", HERE.parent / "loop.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    if not hasattr(mod, "run_goal"):
        raise SystemExit("loop.py has no run_goal(goal, api, llm, steps, think) yet; use --stub to test the harness")
    return mod.run_goal


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--llm", default="http://127.0.0.1:8180")
    ap.add_argument("--api", default="http://127.0.0.1:8191")
    ap.add_argument("--limit", type=int, default=None)
    ap.add_argument("--out", default=None)
    ap.add_argument("--steps", type=int, default=12)
    ap.add_argument("--think", action="store_true")
    ap.add_argument("--only", default=None, help="comma list of categories or goal ids")
    ap.add_argument("--goals", default=str(HERE / "goals.jsonl"))
    ap.add_argument("--stub", action="store_true", help="replay each goal's oracle instead of calling a model")
    a = ap.parse_args()

    goals = [json.loads(ln) for ln in Path(a.goals).read_text().splitlines() if ln.strip()]
    if a.only:
        keep = set(a.only.split(","))
        goals = [g for g in goals if g["category"] in keep or g["id"] in keep]
    if a.limit:
        goals = goals[: a.limit]

    api = httpx.Client(base_url=a.api, timeout=30)
    llm = None if a.stub else httpx.Client(base_url=a.llm, timeout=300)
    run_goal = None if a.stub else load_run_goal()
    out = open(a.out, "w") if a.out else None

    run_id = time.strftime("%Y%m%d-%H%M%S")  # groups the records of one eval run
    tally: dict[str, list[int]] = defaultdict(lambda: [0, 0])
    for g in goals:
        api.post("/windows/close_all", json={})
        ids = run_ops(api, g.get("setup", []))
        t0 = time.time()
        info, err = None, None
        try:
            if a.stub:
                run_ops(api, g.get("oracle", []), ids)
            else:
                info = run_goal(g["goal"], api, llm, a.steps, a.think, require=g.get("require"))
        except Exception as e:  # noqa: BLE001
            err = f"{type(e).__name__}: {e}"
        secs = round(time.time() - t0, 1)
        state = api.get("/state").json()
        ok, why = run_check(g["check"], state, g.get("args"))
        if err:
            why = f"run_goal raised {err}; state check: {why}"
        tally[g["category"]][0] += ok
        tally[g["category"]][1] += 1
        print(f"{'PASS' if ok else 'FAIL'} {g['id']:<12} {secs:>6}s  {why[:110]}")
        if out:
            rec = {"id": g["id"], "category": g["category"], "goal": g["goal"], "passed": ok,
                   "reason": why, "seconds": secs, "run": info.get("summary") if isinstance(info, dict) else None,
                   "finished": (info or {}).get("summary", {}).get("finished") if isinstance(info, dict) else None,
                   "steps": (info or {}).get("summary", {}).get("steps") if isinstance(info, dict) else None,
                   "run_id": run_id, "stub": a.stub, "think": a.think}
            out.write(json.dumps(rec, default=str) + "\n")
            out.flush()

    tp = sum(v[0] for v in tally.values())
    tn = sum(v[1] for v in tally.values())
    print(f"\noverall {tp}/{tn} = {100 * tp / max(tn, 1):.0f}%")
    for c, (p, n) in tally.items():
        print(f"  {c:<8} {p}/{n} = {100 * p / n:.0f}%")
    api.post("/windows/close_all", json={})


if __name__ == "__main__":
    main()
