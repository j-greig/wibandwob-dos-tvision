# /// script
# requires-python = ">=3.11"
# dependencies = ["httpx"]
# ///
"""Generate verified layout trajectories on a dedicated WibWob-DOS desktop."""

import argparse
import importlib.util
import json
import json as _json
import os
from pathlib import Path
import random
import subprocess
import sys
import time
import uuid

import httpx

AGENT_DIR = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(AGENT_DIR))
import loop

LAYOUTS = {
    "row": (3, 1, "in a single horizontal row, in that order"),
    "column": (1, 3, "in a single vertical column, in that order"),
    "grid": (2, 2, "in a two-by-two grid, reading left to right then top to bottom"),
    "split": (2, 1, "side by side, with the first on the left"),
}
REPLY = {
    "type": "object",
    "properties": {"name": {"type": "string"}, "arguments_json": {"type": "string"}},
    "required": ["name", "arguments_json"],
    "additionalProperties": False,
}


def tasks(count, seed):
    rng = random.Random(seed)
    used = set()
    for _ in range(count):
        family = list(LAYOUTS)[len(used) % len(LAYOUTS)]
        cols, rows, description = LAYOUTS[family]
        while True:
            types = tuple(rng.sample(loop.WINDOW_TYPES, cols * rows))
            if (family, types) not in used:
                break
        used.add((family, types))
        template = rng.choice([
            "Open new windows of these types: {types}. Arrange them {layout}, without overlap.",
            "Set up these new windows {layout}: {types}. Keep them from overlapping.",
            "Make a layout with new windows {layout}. Use {types}, with no overlap.",
        ])
        yield {"goal": template.format(types=", ".join(types), layout=description),
               "group": family, "types": types, "cols": cols, "rows": rows}


def ask_teacher(messages, tools, timeout):
    env = os.environ.copy()
    for key in ("ANTHROPIC_API_KEY", "ANTHROPIC_AUTH_TOKEN", "ANTHROPIC_BASE_URL",
                "CLAUDE_CODE_USE_BEDROCK", "CLAUDE_CODE_USE_VERTEX", "CLAUDE_CODE_USE_FOUNDRY",
                "CLAUDE_CODE_SIMPLE"):
        env.pop(key, None)
    prompt = {
        "instructions": "Follow the system message. Choose exactly one listed function. "
                        "Return its name and a JSON object encoded in arguments_json. "
                        "Call look immediately before done.",
        "messages": messages[1:],
        "tools": tools,
    }
    process = subprocess.run(
        ["claude", "-p", "--model", "sonnet", "--output-format", "json",
         "--json-schema", json.dumps(REPLY), "--system-prompt", messages[0]["content"],
         "--safe-mode", "--tools", "", "--strict-mcp-config", "--no-session-persistence"],
        input=json.dumps(prompt), text=True, capture_output=True, timeout=timeout, env=env,
        check=True,
    )
    reply = json.loads(process.stdout)
    if reply.get("is_error") or not isinstance(reply.get("structured_output"), dict):
        raise ValueError("Claude did not return a structured tool call")
    call = reply["structured_output"]
    args = json.loads(call["arguments_json"])
    if not isinstance(args, dict):
        raise ValueError("Claude tool arguments must be a JSON object")
    return call["name"], args


def state(api):
    response = api.get("/state")
    response.raise_for_status()
    return response.json()


def layout_passes(task, before, after):
    width, height = after["canvas"]["width"], after["canvas"]["height"] - 1
    old_ids = {window["id"] for window in before["windows"]}
    new_windows = [window for window in after["windows"] if window["id"] not in old_ids]
    if len(new_windows) != len(task["types"]):
        return False
    if not all(0 <= r["x"] < r["x"] + r["w"] <= width
               and 0 <= r["y"] < r["y"] + r["h"] <= height
               for r in (window["rect"] for window in after["windows"])):
        return False
    by_type = {window["type"]: window["rect"] for window in new_windows}
    if by_type.keys() != set(task["types"]):
        return False
    rects = [by_type[kind] for kind in task["types"]]
    cols = task["cols"]
    rows = [rects[i:i + cols] for i in range(0, len(rects), cols)]
    for row in rows:
        if max(r["y"] for r in row) >= min(r["y"] + r["h"] for r in row):
            return False
        if any(a["x"] + a["w"] > b["x"] for a, b in zip(row, row[1:])):
            return False
    if any(max(r["y"] + r["h"] for r in upper) > min(r["y"] for r in lower)
           for upper, lower in zip(rows, rows[1:])):
        return False
    return all(max(r["x"] for r in column) < min(r["x"] + r["w"] for r in column)
               for column in zip(*rows))


def load_check(path):
    if not path.is_file():
        return None
    spec = importlib.util.spec_from_file_location("local_agent_eval_checks", path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    sys.path.insert(0, str(path.parent))
    spec.loader.exec_module(module)
    if not callable(getattr(module, "run_check", None)):
        raise ValueError(f"{path} must export run_check(name, state, args) -> (ok, reason)")
    return module.run_check


class TeacherLLM(httpx.Client):
    """Stands in for the student's llama-server: loop.run_goal posts each turn here with the current
    SYSTEM prompt, history and tool_specs, and gets back the teacher's single tool call. The payloads
    are kept so the record holds exactly what the student sees. It subclasses httpx.Client because
    run_goal only accepts a URL or a Client."""

    def __init__(self, teacher, timeout):
        super().__init__(base_url="http://teacher.invalid")  # never contacted: post is overridden
        self.teacher, self.timeout = teacher, timeout
        self.turns = []  # (messages, tools, assistant message)

    def post(self, path, json=None):
        name, args = self.teacher(json["messages"], json["tools"], self.timeout)
        call = {"id": f"call_{len(self.turns) + 1}", "type": "function",
                "function": {"name": name, "arguments": _json.dumps(args)}}
        msg = {"role": "assistant", "content": "", "tool_calls": [call]}
        self.turns.append((json["messages"], json["tools"], msg))
        return _Reply({"choices": [{"message": msg}]})


class _Reply:
    def __init__(self, data):
        self.data = data

    def json(self):
        return self.data


def run(api, task, steps, timeout, check, teacher=None):
    """Run one goal through loop.run_goal with the teacher as the model, then verify the final state."""
    llm = TeacherLLM(teacher or ask_teacher, timeout)
    before = state(api)
    # run_goal would ask the model for the finish-gate requirements; the teacher only answers tool turns,
    # so pass them: no count gate, and text is wanted when the goal's check reads text or figlet
    checks = _json.dumps(task.get("eval", {}))
    wants_text = '"check": "text"' in checks or '"check": "figlet"' in checks
    out = loop.run_goal(task["goal"], api, llm, steps, require={"counts": [], "wants_text": wants_text})
    after = state(api)
    if not out["summary"]["finished"]:
        raise ValueError(f"finish_task not accepted after {out['summary']['steps']} steps")
    bad = [c for s in out["steps"] for c in s["tool_calls"] if not c["ok"]]
    last_messages, _, last_msg = llm.turns[-1]
    # the last payload ends before the final call; add that call and its result (finish_task succeeded)
    messages = last_messages + [last_msg, {"role": "tool", "tool_call_id": last_msg["tool_calls"][0]["id"],
                                           "content": _json.dumps({"ok": True}, separators=(",", ":"))}]
    tools_by_turn = [t for _, t, _ in llm.turns]
    record = {"event": "end", "goal": task["goal"], "group": task["group"], "task": task,
              "tools": tools_by_turn[-1], "tools_by_turn": tools_by_turn, "messages": messages, "steps": out["steps"],
              "failed_calls": len(bad), "initial_state": before, "final_state": after, "finished": True}
    if "eval" in task:
        if check is None:
            raise ValueError("goal-file tasks need eval/checks.py")
        passed, reason = check(task["eval"]["check"], after, task["eval"].get("args"))
        if passed is not True:
            raise ValueError(f"eval/checks.py rejected the trajectory: {reason}")
        return {**record, "verified": True, "check_reason": reason}
    if not layout_passes(task, before, after):
        raise ValueError("layout verifier failed")
    return {**record, "verified": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--api", default="http://127.0.0.1:8089")
    parser.add_argument("--count", type=int, default=4)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--steps", type=int, default=16)
    parser.add_argument("--timeout", type=int, default=120, help="seconds per Claude turn")
    parser.add_argument("--out", type=Path)
    parser.add_argument("--dedicated-desktop", action="store_true",
                        help="allow closing all desktop windows before each goal")
    parser.add_argument("--checks", type=Path, help="override verifier module path")
    parser.add_argument("--goals", type=Path, help="eval-format goals jsonl (setup, check, args) instead of generated layouts")
    parser.add_argument("--skip", type=int, default=30, help="with --goals: skip the first N lines (the test set)")
    parser.add_argument("--teacher", choices=["sonnet", "agentrun"], default="sonnet")
    args = parser.parse_args()
    if not 1 <= args.count <= 200 or args.steps < 2 or args.timeout < 1:
        parser.error("count must be 1–200, steps at least 2, and timeout positive")
    if args.goals:
        rows = [json.loads(line) for line in args.goals.read_text().splitlines() if line.strip()]
        goals = [{"goal": g["goal"], "group": g["category"], "id": g["id"], "eval": g}
                 for g in rows[args.skip:args.skip + args.count]]
    else:
        goals = list(tasks(args.count, args.seed))
    if args.out is None:
        for goal in goals:
            print(json.dumps(goal))
        return
    if not args.dedicated_desktop:
        parser.error("--out requires --dedicated-desktop")
    repo_checks = AGENT_DIR.parents[1] / "eval" / "checks.py"
    local_checks = AGENT_DIR / "eval" / "checks.py"
    checks_path = args.checks or (local_checks if local_checks.is_file() else repo_checks)
    if args.checks and not checks_path.is_file():
        parser.error(f"Verifier not found: {checks_path}")
    try:
        check = load_check(checks_path)
    except ValueError as exc:
        parser.error(str(exc))
    accepted = 0
    teacher = None
    if args.teacher == "agentrun":
        from agentrun_teacher import AgentRunTeacher
        args.out.mkdir(parents=True, exist_ok=True)
        teacher = AgentRunTeacher(log_path=args.out / "agentrun_runs.jsonl")
    sys.path.insert(0, str(AGENT_DIR / "eval"))
    from ops import run_ops
    t_start = time.time()
    with httpx.Client(base_url=args.api, timeout=30) as api:
        for goal in goals:
            try:
                ok, result = loop.call_tool(api, "close_all_windows", {}, set())
                if not ok:
                    raise ValueError(f"reset failed: {result}")
                n_runs = len(teacher.runs) if teacher is not None else 0
                if teacher is not None:
                    teacher.reset()
                    teacher.goal_id = goal.get("id")
                if "eval" in goal:
                    run_ops(api, goal["eval"].get("setup", []))
                t0 = time.time()
                record = run(api, goal, args.steps, args.timeout, check, teacher)
                record["seconds"] = round(time.time() - t0, 1)
                record["teacher"] = args.teacher
                if teacher is not None:
                    record["agentrun_runs"] = teacher.runs[n_runs:]
            except (ValueError, KeyError, IndexError, TypeError, OSError, httpx.HTTPError, subprocess.SubprocessError) as exc:
                print(f"Rejected {goal.get('id', '')} {goal['goal']} ({exc})", file=sys.stderr, flush=True)
                continue
            args.out.mkdir(parents=True, exist_ok=True)
            with (args.out / f"{uuid.uuid4().hex}.jsonl").open("x", encoding="utf-8") as output:
                output.write(json.dumps(record, ensure_ascii=False) + "\n")
            accepted += 1
            print(f"Verified {goal.get('id', '')} {goal['goal']} ({record['seconds']} s)", flush=True)
    print(f"{accepted}/{len(goals)} trajectories verified in {(time.time() - t_start) / 60:.1f} min")
    return 0 if accepted else 1


if __name__ == "__main__":
    sys.exit(main())
