# /// script
# requires-python = ">=3.11"
# dependencies = ["httpx"]
# ///
"""Sample the local model K times per goal in the real harness, score every run with eval/checks.py,
and keep exactly what the model saw at each turn.

This is the cheap half of the Hugging Face harness-adapter recipe, run on a Mac with llama-server:
- a recording client sits between loop.run_goal and llama-server, as the recipe's proxy sits between the
  harness and vLLM, and stores each turn's request (messages + tool schemas) and reply unchanged. loop.py
  compacts old state blocks between turns, so turn N's prompt is not turn N-1's prompt plus one message:
  only the recorded request is the true training prefix;
- the reward is the verifier's pass/fail, with the recipe's efficiency bonus on passing runs:
  1 + 0.1 * clip(1 - tool_calls / budget, 0, 1), and 0 when the check fails or finish_task was never
  accepted;
- the per-goal pass rate is the recipe's difficulty profile: goals passed every time or never give GRPO
  no signal; goals passed some of the time ("mixed") are the ones to train on.

    # sample: 8 runs per goal at temperature 1.0 on a dedicated desktop
    uv run tools/local_agent/train/rollouts.py sample --llm http://127.0.0.1:8180 \\
        --api http://127.0.0.1:8195 --k 8 --out /tmp/wwdos-rollouts [--only text,layout] [--limit N]

    # select: rejection-sampled SFT rows (the passing runs, fewest tool calls first) for mlx_lm.lora
    uv run tools/local_agent/train/rollouts.py select /tmp/wwdos-rollouts/rollouts.jsonl \\
        --out /tmp/wwdos-rft --per-goal 2 --holdout tools/local_agent/eval/holdout.txt

    # profile: print the difficulty table again from a finished sample
    uv run tools/local_agent/train/rollouts.py profile /tmp/wwdos-rollouts/rollouts.jsonl

select writes train.jsonl and valid.jsonl (split by goal, never by turn) in the {"messages", "tools"}
shape that train_lora.sh reads; with --mask-prompt only the last assistant turn of each row is trained.
Rollout records also carry messages/tools/tools_by_turn/verified, so to_mlx.py reads them as well.
"""
from __future__ import annotations

import argparse
import copy
import hashlib
import importlib.util
import json
import sys
import time
from collections import defaultdict
from pathlib import Path

import httpx

AGENT = Path(__file__).resolve().parents[1]
EVAL = AGENT / "eval"
sys.path.insert(0, str(AGENT))
sys.path.insert(0, str(EVAL))
sys.path.insert(0, str(Path(__file__).resolve().parent))

CALL_BUDGET = 15  # tool calls at which the efficiency bonus reaches 0 (the recipe used 15 and 30)
BONUS = 0.1


def reward(passed: bool, finished: bool, tool_calls: int, budget: int = CALL_BUDGET) -> float:
    """Verifier pass plus a small bonus for fewer tool calls; the bonus never rescues a failed run."""
    if not (passed and finished):
        return 0.0
    return round(1.0 + BONUS * min(max(1.0 - tool_calls / budget, 0.0), 1.0), 4)


class RecordingLLM(httpx.Client):
    """An httpx.Client for llama-server that keeps every tool turn: (request messages, tool schemas, reply
    message). Requests without tools (extract_requirements) pass through unrecorded. run_goal accepts a
    Client, so it uses this one unchanged. Pass transport= in tests."""

    def __init__(self, base_url: str, timeout: float = 300, model: str | None = None, **kw):
        super().__init__(base_url=base_url, timeout=timeout, **kw)
        self.turns: list[dict] = []
        self.model = model  # sent as "model" on every request (vLLM picks the served model or adapter by it)

    def reset(self) -> None:
        self.turns = []

    def post(self, url, *a, json=None, **kw):  # noqa: A002 - httpx's own keyword
        if self.model and isinstance(json, dict):
            json = {**json, "model": self.model}
        r = super().post(url, *a, json=json, **kw)
        if isinstance(json, dict) and json.get("tools"):
            try:
                msg = (r.json().get("choices") or [{}])[0].get("message") or {}
            except ValueError:
                msg = {}
            self.turns.append({"messages": copy.deepcopy(json["messages"]), "tools": copy.deepcopy(json["tools"]),
                               "reply": {k: v for k, v in msg.items() if k in ("content", "tool_calls") and v},
                               "status": r.status_code})
        return r


def _load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def _final_messages(turns: list[dict], steps: list[dict]) -> list[dict]:
    """to_mlx.py shape: the last request, its reply and that reply's tool results."""
    last = turns[-1]
    msgs = copy.deepcopy(last["messages"]) + [{"role": "assistant", **copy.deepcopy(last["reply"])}]
    results = steps[-1]["tool_calls"] if steps else []
    for i, tc in enumerate(last["reply"].get("tool_calls") or []):
        out = results[i]["result"] if i < len(results) else ""
        msgs.append({"role": "tool", "tool_call_id": tc.get("id"), "content": out})
    return msgs


def sample(a: argparse.Namespace) -> int:
    """K runs per goal. With several --api URLs (one per desk), one worker thread drives each desk and they
    share one llm server and one output file; that is how a GPU job fills the server's batch."""
    import queue
    import threading

    loop = _load("local_agent_loop", AGENT / "loop.py")
    from checks import run_check  # noqa: E402
    from ops import run_ops  # noqa: E402

    goals = [json.loads(ln) for ln in Path(a.goals).read_text().splitlines() if ln.strip()]
    keep = set(a.only.split(",")) if a.only else set()
    if a.only_file:
        keep |= {ln.split("#")[0].strip() for ln in Path(a.only_file).read_text().splitlines()} - {""}
    if keep:
        goals = [g for g in goals if g["category"] in keep or g["id"] in keep]
    if a.limit:
        goals = goals[: a.limit]
    out_dir = Path(a.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    path = out_dir / "rollouts.jsonl"
    run_id = time.strftime("%Y%m%d-%H%M%S")
    done = defaultdict(int)  # a rerun into the same --out continues where the last one stopped
    if path.exists():
        for r in _rows(path):
            done[r["id"]] += 1
    units: queue.Queue = queue.Queue()
    for g in goals:
        for k in range(done[g["id"]], a.k):
            units.put((g, k))
    if a.api_client is not None:
        desks = [(a.api_client, a.llm_client)]
    else:
        desks = [(httpx.Client(base_url=u.strip(), timeout=30), RecordingLLM(a.llm, timeout=a.llm_timeout, model=a.llm_model))
                 for u in a.api.split(",") if u.strip()]
    lock = threading.Lock()
    out = path.open("a", encoding="utf-8")

    def one(api, llm, g, k) -> None:
        try:
            api.post("/windows/close_all", json={})
            run_ops(api, g.get("setup", []))
        except httpx.HTTPError as e:  # desk or API down: skip this run, the rerun fills it
            print(f"skip {g['id']} k={k}: setup {type(e).__name__}: {e}", flush=True)
            time.sleep(10)
            return
        llm.reset()
        t0 = time.time()
        info, err = None, None
        try:
            info = loop.run_goal(g["goal"], api, llm, a.steps, a.think, temperature=a.temperature,
                                 require=g.get("require"))
        except Exception as e:  # noqa: BLE001
            err = f"{type(e).__name__}: {e}"
        try:
            state = api.get("/state").json()
        except (httpx.HTTPError, ValueError) as e:
            print(f"skip {g['id']} k={k}: /state {type(e).__name__}: {e}", flush=True)
            time.sleep(10)
            return
        passed, why = run_check(g["check"], state, g.get("args"))
        s = (info or {}).get("summary", {})
        steps = (info or {}).get("steps", [])
        finished = bool(s.get("finished"))
        n_calls = int(s.get("tool_calls") or 0)
        rec = {
            "event": "end", "run_id": run_id, "id": g["id"], "category": g["category"], "group": g["id"],
            "k": k, "goal": g["goal"], "passed": bool(passed), "finished": finished,
            "reward": reward(bool(passed), finished, n_calls, a.budget), "reason": why if not err else f"{err}; {why}",
            "tool_calls": n_calls, "failed_calls": n_calls - int(s.get("tool_calls_ok") or 0),
            "done_refused": s.get("done_refused"), "steps": s.get("steps"), "seconds": round(time.time() - t0, 1),
            "temperature": a.temperature, "think": a.think, "model": a.model_tag,
            "verified": bool(passed and finished and llm.turns),
            "turns": llm.turns,
        }
        if llm.turns:
            rec["messages"] = _final_messages(llm.turns, steps)
            rec["tools_by_turn"] = [t["tools"] for t in llm.turns]
            rec["tools"] = rec["tools_by_turn"][-1]
        line = json.dumps(rec, ensure_ascii=False, default=str) + "\n"
        with lock:
            out.write(line)
            out.flush()
            print(f"{'PASS' if rec['verified'] else 'fail'} {g['id']:<12} k={k} r={rec['reward']:<6} "
                  f"calls={n_calls:<3} {rec['seconds']:>6}s  {str(why)[:80]}", flush=True)

    def worker(api, llm) -> None:
        while True:
            try:
                g, k = units.get_nowait()
            except queue.Empty:
                return
            one(api, llm, g, k)

    print(f"{units.qsize()} runs on {len(desks)} desk(s)", flush=True)
    threads = [threading.Thread(target=worker, args=d, daemon=True) for d in desks]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    out.close()
    for api, _ in desks:
        try:
            api.post("/windows/close_all", json={})
        except httpx.HTTPError:
            pass
    _write_profile(path, out_dir / "profile.jsonl")
    return 0


def _rows(path: Path) -> list[dict]:
    return [json.loads(ln) for ln in path.read_text(encoding="utf-8").splitlines() if ln.strip()]


def profile_rows(rows: list[dict]) -> list[dict]:
    by = defaultdict(list)
    for r in rows:
        by[r["id"]].append(r)
    prof = []
    for gid, rs in by.items():
        n, p = len(rs), sum(r["verified"] for r in rs)
        band = "solved" if p == n else "never" if p == 0 else "mixed"
        prof.append({"id": gid, "category": rs[0].get("category"), "n": n, "passes": p,
                     "pass_rate": round(p / n, 3), "mean_reward": round(sum(r["reward"] for r in rs) / n, 4),
                     "mean_calls": round(sum(r["tool_calls"] for r in rs) / n, 2), "band": band})
    return sorted(prof, key=lambda x: (x["pass_rate"], x["id"]))


def _write_profile(src: Path, dst: Path) -> None:
    prof = profile_rows(_rows(src))
    dst.write_text("".join(json.dumps(p) + "\n" for p in prof), encoding="utf-8")
    _print_profile(prof)


def _print_profile(prof: list[dict]) -> None:
    bands = defaultdict(int)
    for p in prof:
        bands[p["band"]] += 1
        print(f"{p['id']:<14} {p['category'] or '':<9} {p['passes']}/{p['n']}  reward {p['mean_reward']:<6} "
              f"calls {p['mean_calls']:<5} {p['band']}")
    total_n = sum(p["n"] for p in prof)
    total_p = sum(p["passes"] for p in prof)
    print(f"\n{len(prof)} goals, pass@1 {total_p}/{total_n} = {100 * total_p / max(total_n, 1):.0f}%  "
          f"solved {bands['solved']}  mixed {bands['mixed']} (GRPO signal)  never {bands['never']}")


def profile(a: argparse.Namespace) -> int:
    _print_profile(profile_rows(_rows(Path(a.rollouts))))
    return 0


def turn_samples(rec: dict, to_mlx) -> list[dict]:
    """One SFT row per assistant turn, from the exact request the model saw at that turn."""
    out = []
    for t in rec["turns"]:
        reply = t["reply"]
        if not reply:
            continue
        msgs = copy.deepcopy(t["messages"]) + [{"role": "assistant", **copy.deepcopy(reply)}]
        msgs += [{"role": "tool", "tool_call_id": tc.get("id"), "content": ""} for tc in reply.get("tool_calls") or []]
        try:
            out.append(to_mlx.examples({"verified": True, "messages": msgs, "tools": t["tools"]})[-1])
        except (ValueError, KeyError, TypeError) as e:
            raise ValueError(f"{rec['id']} k={rec.get('k')}: {e}") from e
    return out


def select(a: argparse.Namespace) -> int:
    to_mlx = _load("to_mlx", Path(__file__).resolve().parent / "to_mlx.py")
    holdout = set()
    if a.holdout:
        holdout = {ln.split("#")[0].strip() for ln in Path(a.holdout).read_text().splitlines()} - {""}
    rows = [r for path in a.rollouts for r in _rows(Path(path))]
    by = defaultdict(list)
    for r in rows:
        if r.get("verified") and r["id"] not in holdout:
            by[r["id"]].append(r)
    groups, skipped = {}, 0
    for gid, rs in by.items():
        rs.sort(key=lambda r: (r["tool_calls"], r["failed_calls"], r.get("seconds", 0)))
        seen, keep = set(), []
        for r in rs:
            sig = json.dumps([t["reply"] for t in r["turns"]], sort_keys=True)
            if sig in seen:
                continue
            try:
                keep.append(turn_samples(r, to_mlx))
            except ValueError as e:
                print(f"skip {e}", file=sys.stderr)
                skipped += 1
                continue
            seen.add(sig)
            if len(keep) >= a.per_goal:
                break
        if keep:
            groups[gid] = [s for run in keep for s in run]
    if not groups:
        print("no verified rollouts outside the holdout; nothing written", file=sys.stderr)
        return 1
    ordered = sorted(groups, key=lambda g: hashlib.sha256(f"{a.seed}:{g}".encode()).digest())
    n_valid = max(1, round(len(ordered) * a.valid)) if len(ordered) > 1 else 0
    splits = {"train": ordered[n_valid:], "valid": ordered[:n_valid]}
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    for name, keys in splits.items():
        with (out / f"{name}.jsonl").open("w", encoding="utf-8") as f:
            for gid in keys:
                for s in groups[gid]:
                    f.write(json.dumps(s, ensure_ascii=False) + "\n")
        print(f"{name}: {len(keys)} goals, {sum(len(groups[g]) for g in keys)} turns")
    # mlx_lm.lora --test needs a test split; the real test is run_eval on held-out goals
    (out / "test.jsonl").write_text((out / "valid.jsonl").read_text(encoding="utf-8"), encoding="utf-8")
    print(f"{len(holdout)} held-out goal ids excluded; {skipped} runs skipped")
    return 0


def main(argv: list[str] | None = None, **clients) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("sample")
    s.add_argument("--llm", default="http://127.0.0.1:8180")
    s.add_argument("--api", default="http://127.0.0.1:8195",
                   help="desk API URL; a comma list runs one worker per desk in parallel")
    s.add_argument("--only-file", default=None, help="file of goal ids or categories to run (one per line)")
    s.add_argument("--llm-timeout", type=float, default=300)
    s.add_argument("--llm-model", default=None, help="model name sent with each request (vLLM served name)")
    s.add_argument("--model-tag", default=None, help="recorded on every run, e.g. qwen3.5-4b-bf16-vllm")
    s.add_argument("--goals", default=str(EVAL / "goals.jsonl"))
    s.add_argument("--only", default=None, help="comma list of categories or goal ids")
    s.add_argument("--limit", type=int, default=None)
    s.add_argument("--k", type=int, default=8, help="runs per goal (the recipe used 8)")
    s.add_argument("--temperature", type=float, default=1.0, help="sampling temperature; 1.0 gives the spread GRPO needs")
    s.add_argument("--steps", type=int, default=12)
    s.add_argument("--think", action="store_true")
    s.add_argument("--budget", type=int, default=CALL_BUDGET)
    s.add_argument("--out", required=True)
    p = sub.add_parser("profile")
    p.add_argument("rollouts")
    c = sub.add_parser("select")
    c.add_argument("rollouts", nargs="+")
    c.add_argument("--out", required=True)
    c.add_argument("--per-goal", type=int, default=2, help="passing runs kept per goal, fewest tool calls first")
    c.add_argument("--holdout", default=None, help="file of goal ids never used for training (one per line)")
    c.add_argument("--valid", type=float, default=0.1)
    c.add_argument("--seed", type=int, default=42)
    a = ap.parse_args(argv)
    a.api_client, a.llm_client = clients.get("api"), clients.get("llm")
    return {"sample": sample, "profile": profile, "select": select}[a.cmd](a)


if __name__ == "__main__":
    sys.exit(main())
