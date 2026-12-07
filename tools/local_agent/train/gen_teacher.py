# /// script
# requires-python = ">=3.11"
# dependencies = ["httpx"]
# ///
"""Generate verified layout trajectories on a dedicated WibWob-DOS desktop."""

import argparse
import importlib.util
import json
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


def run(api, task, base_tools, steps, timeout, check, teacher=None):
    teacher = teacher or ask_teacher
    before = state(api)
    screen = loop.screen_state(api)
    messages = [
        {"role": "system", "content": loop.SYSTEM.format(**screen["desktop"])},
        {"role": "user", "content": f"Goal: {task['goal']}\nCurrent screen: {loop.state_text(screen)}"},
    ]
    events, tools_by_turn = [], []
    previous = None
    for step in range(1, steps + 1):
        tools = loop.live_tools(base_tools, screen)
        tools_by_turn.append(tools)
        name, args = teacher(messages, tools, timeout)
        if name not in {tool["function"]["name"] for tool in tools}:
            raise ValueError(f"unlisted tool {name}")
        call_id = f"call_{step}"
        messages.append({"role": "assistant", "content": "", "tool_calls": [
            {"id": call_id, "type": "function",
             "function": {"name": name, "arguments": json.dumps(args)}},
        ]})
        initial = state(api)
        if name == "done":
            if previous != "look":
                raise ValueError("done must immediately follow look")
            ok, result = True, "ok"
        elif name == "look":
            if args:
                raise ValueError("look takes no arguments")
            ok, result = True, loop.look_text(api)
        elif name == "get_state":
            ok, result = True, loop.state_text(screen)
        else:
            ok, result = loop.call_tool(api, name, args)
        if not ok or (result.startswith("HTTP ") and not result.startswith("HTTP 200:")):
            raise ValueError(f"{name} failed: {result}")
        after = state(api)
        messages.append({"role": "tool", "tool_call_id": call_id, "content": result})
        events.append({"name": name, "args": args, "result": result,
                       "state_before": initial, "state_after": after})
        if name == "done":
            record = {"event": "end", "goal": task["goal"], "group": task["group"],
                      "task": task, "tools": tools, "tools_by_turn": tools_by_turn,
                      "messages": messages, "steps": events,
                      "initial_state": before, "final_state": after, "finished": True}
            if "eval" in task:
                if check is None:
                    raise ValueError("goal-file tasks need eval/checks.py")
                passed, reason = check(task["eval"]["check"], after, task["eval"].get("args"))
                if passed is not True:
                    raise ValueError(f"eval/checks.py rejected the trajectory: {reason}")
                return {**record, "verified": True}
            if not layout_passes(task, before, after):
                raise ValueError("layout verifier failed")
            if check is not None:
                layout = "row" if task["group"] == "split" else task["group"]
                layout_args = ({"rows": task["rows"], "cols": task["cols"]}
                               if layout == "grid" else {"n": len(task["types"])})
                predicates = [
                    {"check": "types", "args": {"types": list(task["types"]), "no_overlap": True}},
                    {"check": layout, "args": layout_args},
                ]
                passed, reason = check("all", after, {"parts": predicates})
                if passed is not True:
                    raise ValueError(f"eval/checks.py rejected the trajectory: {reason}")
            return {**record, "verified": True}
        previous = name
        screen = loop.screen_state(api)
        messages.append({"role": "user", "content": f"Current screen: {loop.state_text(screen)}"})
    raise ValueError("step limit reached")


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
        openapi = api.get("/openapi.json")
        openapi.raise_for_status()
        base_tools = loop.build_base_tools(openapi.json(), loop.DEFAULT_TOOLS)
        for goal in goals:
            try:
                ok, result = loop.call_tool(api, "close_all", {})
                if not ok:
                    raise ValueError(f"reset failed: {result}")
                n_runs = len(teacher.runs) if teacher is not None else 0
                if teacher is not None:
                    teacher.reset()
                    teacher.goal_id = goal.get("id")
                if "eval" in goal:
                    run_ops(api, goal["eval"].get("setup", []))
                t0 = time.time()
                record = run(api, goal, base_tools, args.steps, args.timeout, check, teacher)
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
