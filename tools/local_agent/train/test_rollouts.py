# /// script
# requires-python = ">=3.11"
# dependencies = ["httpx"]
# ///
"""Test rollouts.py with no desktop and no model: the fake desk from eval/test_smoke.py and a scripted model
that solves the goal on even runs and opens the wrong window on odd runs.

    uv run tools/local_agent/train/test_rollouts.py
"""
from __future__ import annotations

import json
import sys
import tempfile
from pathlib import Path

import httpx

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "eval"))
sys.path.insert(0, str(HERE))
import rollouts  # noqa: E402
from test_smoke import FakeDesk  # noqa: E402


class ClearingDesk(FakeDesk):
    def handle(self, req):
        if req.url.path == "/windows/close_all":
            self.wins.clear()
        return super().handle(req)


def scripted(runs: list[list[list[tuple]]]):
    """runs[i] is the list of turns for run i; each turn a list of (tool, args)."""
    state = {"run": -1, "turn": 0}

    def handle(req: httpx.Request) -> httpx.Response:
        body = json.loads(req.content or b"{}")
        if "response_format" in body:
            return httpx.Response(200, json={"choices": [{"message": {"content": json.dumps({"counts": [], "wants_text": False})}}]})
        if len(body["messages"]) == 2:  # system + goal: a new run starts
            state["run"] += 1
            state["turn"] = 0
        turns = runs[state["run"] % len(runs)]
        t = turns[min(state["turn"], len(turns) - 1)]
        state["turn"] += 1
        calls = [{"id": f"c{state['turn']}_{i}", "type": "function", "function": {"name": n, "arguments": json.dumps(a)}}
                 for i, (n, a) in enumerate(t)]
        return httpx.Response(200, json={"choices": [{"message": {"content": "", "tool_calls": calls}}]})
    return httpx.MockTransport(handle)


def main() -> int:
    fails = []

    def check(cond, what):
        print(("ok   " if cond else "FAIL ") + what)
        if not cond:
            fails.append(what)

    rollouts.CALL_BUDGET = 15
    check(rollouts.reward(True, True, 3) == 1.08, "passing run with 3 calls earns 1 + 0.1 * (1 - 3/15)")
    check(rollouts.reward(True, False, 3) == 0.0 and rollouts.reward(False, True, 1) == 0.0,
          "no reward without both a pass and an accepted finish_task")
    check(rollouts.reward(True, True, 40) == 1.0, "bonus is clipped at 0")

    good = [[("open_window", {"type": "life"})], [("read_screen", {})], [("finish_task", {"summary": "ok"})]]
    bad = [[("open_window", {"type": "text_editor"})], [("read_screen", {})], [("finish_task", {"summary": "ok"})]]
    long_good = [[("open_window", {"type": "life"})], [("list_windows", {})], [("read_screen", {})],
                 [("finish_task", {"summary": "ok"})]]
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        goals = tmp / "goals.jsonl"
        goals.write_text("\n".join(json.dumps(g) for g in [
            {"id": "life-1", "category": "open", "goal": "Open a Game of Life window.", "check": "count",
             "args": {"n": 1, "sel": {"type": "life"}}, "setup": []},
            {"id": "life-2", "category": "open", "goal": "Open one life window please.", "check": "count",
             "args": {"n": 1, "sel": {"type": "life"}}, "setup": []},
        ]) + "\n")
        desk = ClearingDesk()
        api = httpx.Client(transport=httpx.MockTransport(desk.handle), base_url="http://api")
        llm = rollouts.RecordingLLM("http://llm", transport=scripted([good, bad, long_good, bad]))
        loop = rollouts._load("local_agent_loop", rollouts.AGENT / "loop.py")
        sys.modules["local_agent_loop"] = loop
        orig_load = rollouts._load
        loop.look_text = lambda api, owned: ("screen text", True)
        rollouts._load = lambda name, path: loop if name == "local_agent_loop" else orig_load(name, path)
        out = tmp / "r"
        rc = rollouts.main(["sample", "--goals", str(goals), "--k", "4", "--out", str(out)], api=api, llm=llm)
        rollouts._load = orig_load
        rows = [json.loads(ln) for ln in (out / "rollouts.jsonl").read_text().splitlines()]
        check(rc == 0 and len(rows) == 8, "sample writes one record per run (2 goals x 4)")
        check([r["verified"] for r in rows[:4]] == [True, False, True, False], "runs alternate pass and fail")
        check(rows[0]["reward"] > rows[2]["reward"] > 1.0 and rows[1]["reward"] == 0.0,
              "the shorter passing run earns more")
        check(len(rows[0]["turns"]) == 3 and rows[0]["turns"][0]["messages"][0]["role"] == "system",
              "every turn's exact request is recorded")
        t1 = rows[0]["turns"][1]["messages"]
        check(t1[1]["content"].startswith("Goal:") and "# CURRENT STATE" not in t1[1]["content"],
              "recorded turn 2 prefix shows loop.py's compaction (goal message lost its state block)")
        prof = [json.loads(ln) for ln in (out / "profile.jsonl").read_text().splitlines()]
        check(all(p["band"] == "mixed" and p["passes"] == 2 for p in prof), "profile marks both goals mixed, 2/4")

        holdout = tmp / "holdout.txt"
        holdout.write_text("life-2  # eval only\n")
        sft = tmp / "sft"
        rc = rollouts.main(["select", str(out / "rollouts.jsonl"), "--out", str(sft), "--per-goal", "1",
                            "--holdout", str(holdout)])
        lines = [json.loads(ln) for name in ("train", "valid") for ln in (sft / f"{name}.jsonl").read_text().splitlines()]
        check(rc == 0 and len(lines) == 3, "select keeps one run (the shortest pass, 3 turns) of the one non-held-out goal")
        check(all("life-2" not in json.dumps(s) or "Open one life" not in json.dumps(s) for s in lines),
              "held-out goal never appears")
        last = lines[-1]["messages"][-1]
        check(last["role"] == "assistant" and isinstance(last["tool_calls"][0]["function"]["arguments"], dict),
              "rows end in the assistant turn with object arguments (chat-template safe)")
        check(lines[0]["messages"][-1]["tool_calls"][0]["function"]["name"] == "open_window"
              and lines[0]["tools"], "first row targets the first action with that turn's tool schemas")

        to_mlx = rollouts._load("to_mlx", HERE / "to_mlx.py")
        ok = sum(1 for r in rows if r["verified"] and to_mlx.examples(r))
        check(ok == 4, "to_mlx.py also accepts the verified rollout records")

    print("RESULT", "all good" if not fails else f"{len(fails)} failed")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
