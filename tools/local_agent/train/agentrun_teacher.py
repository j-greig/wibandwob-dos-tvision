"""AgentRun Cloud teacher for gen_teacher.py.

The cloud agent cannot reach the local desktop, so it only plans. Each round is one AgentRun run:
the script sends the system prompt, the conversation so far (goal, tool results, screen states)
and the tool schemas as text; the model replies with a JSON batch of tool calls. The script
executes the calls one at a time against the local WibWob-DOS API. A string "$N" in an argument
stands for the window id returned by call N of the same batch, so one round can open windows and
place them. When the batch runs out before done, the next round starts a new run with the longer
conversation.

Key: AGENTRUN_API_KEY or ~/.config/agentrun/token. It is sent only in the Authorization header and
never printed or written. Limits: 5 runs per rolling 10 minutes (enforced here), max_cost_usd per
run from AGENTRUN_MAX_COST_USD (default 1.50, AgentRun minimum 1.00). AGENTRUN_MAX_RUNS caps the
number of runs one process starts, for a fixed budget.
"""

import json
import os
from pathlib import Path
import re
import time

import httpx

BASE = os.environ.get("AGENTRUN_BASE_URL", "https://api.agentrun.ai").rstrip("/").removesuffix("/v2") + "/v2"
AGENT_DEF_ID = os.environ.get("AGENTRUN_AGENT_ID", "wwdos-teacher-luna")
HARNESS = "codex"
MODEL = "openai/gpt-5.6-luna"
CAP_USD = max(1.0, float(os.environ.get("AGENTRUN_MAX_COST_USD", "1.50")))
DONE = {"completed", "failed", "cancelled", "canceled", "input_required", "succeeded"}
WINDOW, LIMIT = 600.0, 5
MAX_RUNS = int(os.environ.get("AGENTRUN_MAX_RUNS", "0"))  # 0: no cap; otherwise stop starting runs after this many
INSTRUCTIONS = ("You plan tool calls for a text-mode desktop that you cannot reach. Never run commands "
                "or edit files. Reply with only one JSON object and nothing else.")


def _key():
    path = Path.home() / ".config/agentrun/token"
    key = os.environ.get("AGENTRUN_API_KEY") or (path.read_text().strip() if path.is_file() else "")
    if not key:
        raise ValueError("no AgentRun key: set AGENTRUN_API_KEY or write ~/.config/agentrun/token")
    return key


class AgentRunTeacher:
    def __init__(self, log_path=None):
        self.http = httpx.Client(base_url=BASE, timeout=60,
                                 headers={"authorization": "Bearer " + _key()})
        self.starts = []
        self.queue = []
        self.batch_start = 0
        self.runs = []  # one dict per run: run_id, status, cost, seconds
        self.log_path = log_path
        self.agent_id = self._ensure_agent()

    def _api(self, method, path, body=None):
        r = self.http.request(method, path, json=body)
        try:
            data = r.json()
        except ValueError:
            data = {"raw": r.text[:400]}
        if r.status_code >= 400:
            err = data.get("error", {}) if isinstance(data, dict) else {}
            raise ValueError(f"AgentRun {method} {path} -> {r.status_code} {err.get('code', '')} {err.get('message', '')}")
        return data

    def _ensure_agent(self):
        listing = self._api("GET", "/agents")
        for a in listing.get("agents", []):
            if (a.get("definition") or {}).get("id") == AGENT_DEF_ID or str(a.get("agent_id", "")).endswith(AGENT_DEF_ID):
                return a["agent_id"]
        made = self._api("POST", "/agents", {"definition": {
            "id": AGENT_DEF_ID, "name": "WibWob-DOS teacher planner", "instructions": INSTRUCTIONS,
            "model": MODEL, "harness": HARNESS, "max_cost_usd": CAP_USD, "approvals": "never",
            "tools": [], "skills": []}})
        return made.get("agent_id") or (made.get("agent") or {}).get("agent_id") or made["definition"]["id"]

    def _throttle(self):
        while True:
            now = time.time()
            self.starts = [t for t in self.starts if now - t < WINDOW]
            if len(self.starts) < LIMIT:
                self.starts.append(now)
                return
            time.sleep(min(60, WINDOW - (now - self.starts[0]) + 2))

    def reset(self):
        self.queue = []

    def _plan(self, messages, tools):
        prompt = "\n\n".join([
            INSTRUCTIONS,
            "SYSTEM PROMPT OF THE DESKTOP AGENT YOU PLAN FOR:\n" + messages[0]["content"],
            "TOOLS (OpenAI function schemas):\n" + json.dumps([t["function"] for t in tools]),
            "CONVERSATION SO FAR (assistant tool calls, tool results, screen states):\n" + json.dumps(messages[1:]),
            "Reply with {\"calls\": [{\"name\": \"<tool>\", \"arguments\": {...}}, ...]}: the next tool calls, "
            "in order, that finish the goal. Use only listed tools and arguments. A string \"$N\" as an "
            "argument value stands for the window id returned by call N (1-based) of this reply, so you can "
            "open windows and place them in one reply. Follow the system prompt's task rules. End with "
            "read_screen then finish_task when you are sure the calls finish the goal; otherwise stop at "
            "read_screen and you will see the result.",
        ])
        if MAX_RUNS and len(self.runs) >= MAX_RUNS:
            raise ValueError(f"AGENTRUN_MAX_RUNS={MAX_RUNS} reached; no more runs started")
        self._throttle()
        t0 = time.time()
        started = self._api("POST", f"/agents/{self.agent_id}/runs",
                            {"input": {"content": prompt}, "max_cost_usd": CAP_USD})
        run_id = started.get("run_id") or started.get("id") or (started.get("run") or {}).get("run_id")
        if not run_id:
            raise ValueError("AgentRun gave no run id")
        while True:
            run = self._api("GET", f"/runs/{run_id}")
            status = str(run.get("status") or run.get("state") or (run.get("run") or {}).get("status"))
            if status in DONE or run.get("pending"):
                break
            if time.time() - t0 > 300:
                raise ValueError(f"AgentRun run {run_id} still {status} after 300 s")
            time.sleep(3)
        info = {"goal": getattr(self, "goal_id", None), "run_id": run_id, "status": status, "cost": run.get("cost"),
                "model": run.get("model"), "seconds": round(time.time() - t0, 1)}
        self.runs.append(info)
        if self.log_path:
            with open(self.log_path, "a", encoding="utf-8") as f:
                f.write(json.dumps(info) + "\n")
        calls = _parse_calls(run.get("result") if run.get("result") is not None else run.get("output", run))
        if not calls:
            raise ValueError(f"AgentRun run {run_id} ({status}) returned no calls")
        return calls

    def __call__(self, messages, tools, timeout=None):
        results = [m["content"] for m in messages[self.batch_start:] if m["role"] == "tool"]
        if self.queue and results and '"ok":false' in results[-1].replace(" ", ""):
            self.queue = []  # a call in this batch failed: plan again from the error
        if not self.queue:
            self.queue = self._plan(messages, tools)
            self.batch_start = len(messages)
            results = []
        call = self.queue.pop(0)

        def sub(v):
            if isinstance(v, str) and re.fullmatch(r"\$\d+", v):
                n = int(v[1:]) - 1
                if n >= len(results):
                    raise ValueError(f"placeholder {v} refers to a call not yet run")
                m = re.search(r'"window_ids?"\s*:\s*\[?\s*"([^"]+)"', results[n])
                if not m:
                    raise ValueError(f"placeholder {v}: call {n + 1} returned no id")
                return m.group(1)
            if isinstance(v, dict):
                return {k: sub(x) for k, x in v.items()}
            if isinstance(v, list):
                return [sub(x) for x in v]
            return v

        args = call.get("arguments") or {}
        if isinstance(args, str):
            args = json.loads(args)
        return call["name"], sub(args)


def _strings(v, out):
    if isinstance(v, str):
        out.append(v)
    elif isinstance(v, dict):
        if "calls" in v:
            out.append(json.dumps(v))
        for x in v.values():
            _strings(x, out)
    elif isinstance(v, list):
        for x in v:
            _strings(x, out)
    return out


def _parse_calls(result):
    dec = json.JSONDecoder()
    found = None
    for s in _strings(result, []):
        for i, ch in enumerate(s):
            if ch != "{":
                continue
            try:
                obj, _ = dec.raw_decode(s, i)
            except ValueError:
                continue
            if isinstance(obj, dict) and isinstance(obj.get("calls"), list):
                found = obj["calls"]
    return [c for c in (found or []) if isinstance(c, dict) and "name" in c]
