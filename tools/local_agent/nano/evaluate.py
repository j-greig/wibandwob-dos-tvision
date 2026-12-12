"""Run the nano model end to end on a live desk: request -> program -> executor -> checks.py.

    python3 tools/local_agent/nano/evaluate.py --model /tmp/nano/nano.pt [--set eval|para|both] [--api URL]
--model takes a torch checkpoint (.pt) or the int8 file (.bin, run by runtime.py with numpy only).
"""
from __future__ import annotations

import argparse
import json
import sys
import time
from collections import defaultdict
from pathlib import Path

import httpx

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "eval")]
from checks import run_check  # noqa: E402
from dsl import run_program  # noqa: E402
from ops import run_ops  # noqa: E402
from tok import tokenize  # noqa: E402


def load_predictor(path: str):
    if path.endswith(".bin"):
        from runtime import NanoRuntime
        rt = NanoRuntime(path)
        return rt.program
    from model import generate, load
    from train import DSL_SET
    m, vin, vout = load(path)
    return lambda text: " ".join(generate(m, vin, vout, tokenize(text), dsl=DSL_SET))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", required=True)
    ap.add_argument("--api", default="http://127.0.0.1:8191")
    ap.add_argument("--set", default="both", choices=["eval", "para", "both"])
    ap.add_argument("--para", default=str(HERE / "paraphrases.jsonl"), help="JSONL of {base, goal} rewordings")
    ap.add_argument("--skip", default="", help="comma-separated id prefixes to leave out (e.g. hard-)")
    ap.add_argument("--out", default="")
    ap.add_argument("-v", action="store_true")
    a = ap.parse_args()
    predict = load_predictor(a.model)
    api = httpx.Client(base_url=a.api, timeout=30)
    goals = {g["id"]: g for g in (json.loads(l) for l in (HERE.parent / "eval/goals.jsonl").read_text().splitlines() if l.strip())}
    items = []
    if a.set in ("eval", "both"):
        items += [("eval", g["id"], g["goal"], g) for g in goals.values() if g["category"] != "primer"]
    if a.set in ("para", "both"):
        for l in Path(a.para).read_text().splitlines():
            if l.strip():
                p = json.loads(l)
                if p["base"] in goals and goals[p["base"]]["category"] != "primer":
                    items.append(("para", p["base"], p["goal"], goals[p["base"]]))
    if a.skip:
        items = [it for it in items if not it[1].startswith(tuple(a.skip.split(",")))]
    stats = defaultdict(lambda: [0, 0])
    rows = []
    t_model = 0.0
    for kind, gid, text, g in items:
        api.post("/windows/close_all", json={})
        run_ops(api, g.get("setup", []))
        t0 = time.time()
        prog = predict(text)
        t_model += time.time() - t0
        ok, why = run_program(api, prog)
        if ok:
            ok, why = run_check(g["check"], api.get("/state").json(), g["args"])
        cat = g["category"]
        stats[(kind, cat)][0] += ok
        stats[(kind, cat)][1] += 1
        rows.append({"set": kind, "id": gid, "goal": text, "program": prog, "passed": ok, "reason": why})
        if a.v and not ok:
            print(f"FAIL [{kind}] {gid}: {text}\n     {prog}\n     {why}")
    api.post("/windows/close_all", json={})
    for kind in ("eval", "para"):
        ks = {c: v for (k, c), v in stats.items() if k == kind}
        if not ks:
            continue
        tot = [sum(v[0] for v in ks.values()), sum(v[1] for v in ks.values())]
        print(f"{kind}: {tot[0]}/{tot[1]} = {tot[0] / tot[1]:.0%}  " +
              "  ".join(f"{c} {v[0]}/{v[1]}" for c, v in sorted(ks.items())))
    print(f"model time {t_model / len(items) * 1000:.0f} ms per request")
    if a.out:
        Path(a.out).write_text("".join(json.dumps(r) + "\n" for r in rows))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
