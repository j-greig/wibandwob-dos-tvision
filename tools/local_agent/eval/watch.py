# /// script
# requires-python = ">=3.11"
# ///
"""Live eval page: every goal in a results .jsonl with pass/fail, reason and each tool call.
Refreshes every 5 s. Newest results file by default.

    uv run tools/local_agent/eval/watch.py [results.jsonl] [--port 8790]
"""
import html
import json
import sys
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

RES = Path(__file__).resolve().parent / "results"
args = [a for a in sys.argv[1:] if not a.startswith("--")]
PORT = int(sys.argv[sys.argv.index("--port") + 1]) if "--port" in sys.argv else 8790


TRACE = "/tmp/local-agent-trace.jsonl"


def trace_html() -> list[str]:
    """Live steps from LOCAL_AGENT_TRACE, newest goal first."""
    try:
        recs = [json.loads(l) for l in open(TRACE) if l.strip()]
    except OSError:
        return []
    goals, cur = [], None
    for r in recs:
        if r.get("event") == "start":
            cur = {"goal": r["goal"], "steps": [], "end": None}; goals.append(cur)
        elif cur and r.get("event") == "step":
            cur["steps"].append(r)
        elif cur and r.get("event") == "end":
            cur["end"] = r
    out = ["<h2>live steps</h2>"]
    for g in reversed(goals[-6:]):
        e = g["end"]
        tag = "running" if not e else ("finished" if e["finished"] else "out of steps") + f", refused {e['done_refused']}"
        out.append(f"<details open><summary><b>{html.escape(g['goal'])}</b> <i>({tag})</i></summary><ol>")
        for s in g["steps"]:
            for c in s.get("tool_calls", []):
                cls = "PASS" if c["ok"] else "FAIL"
                out.append(f"<li><code class={cls}>{html.escape(c['name'])}</code> <code>{html.escape(json.dumps(c.get('args'))[:300])}</code>"
                           f"<br>→ {html.escape(str(c.get('result'))[:300])}</li>")
            if not s.get("tool_calls"):
                out.append(f"<li>text: {html.escape(str(s.get('content'))[:300])}</li>")
        out.append("</ol></details>")
    return out


def page() -> str:
    f = Path(args[0]) if args else max(RES.glob("*.jsonl"), key=lambda p: p.stat().st_mtime)
    rows = [json.loads(l) for l in f.read_text().splitlines() if l.strip()]
    ok = sum(r.get("passed", False) for r in rows)
    out = trace_html() + [f"<h1>{html.escape(f.name)}: {ok}/{len(rows)} passed</h1>"]
    for r in reversed(rows):
        mark = "PASS" if r.get("passed") else "FAIL"
        out.append(f"<details {'open' if not r.get('passed') else ''}><summary><b class={mark}>{mark}</b> "
                   f"{html.escape(r.get('id', ''))} {r.get('seconds', 0):.0f}s · {html.escape(r.get('goal', ''))}"
                   f"<br><i>{html.escape(str(r.get('reason', '')))}</i></summary><ol>")
        info = r.get("run") or r.get("info") or r
        for s in (info.get("steps") if isinstance(info, dict) and isinstance(info.get("steps"), list) else []):
            for c in s.get("tool_calls", []):
                out.append(f"<li><code>{html.escape(c['name'])} {html.escape(json.dumps(c.get('args'))[:300])}</code>"
                           f"<br>→ {html.escape(str(c.get('result'))[:300])}</li>")
            if not s.get("tool_calls") and s.get("content"):
                out.append(f"<li>text: {html.escape(s['content'][:300])}</li>")
        out.append("</ol></details>")
    return ("<!doctype html><meta charset=utf-8><meta http-equiv=refresh content=5><title>eval</title>"
            "<style>body{font:14px monospace;margin:2em;background:#111;color:#ddd}.PASS{color:#6c6}.FAIL{color:#e66}"
            "summary{cursor:pointer;margin:.6em 0}code{color:#9cf}li{margin:.3em 0}</style>" + "".join(out))


class H(BaseHTTPRequestHandler):
    def do_GET(self):
        b = page().encode()
        self.send_response(200); self.send_header("Content-Type", "text/html"); self.end_headers(); self.wfile.write(b)

    def log_message(self, *a):
        pass


print(f"http://localhost:{PORT}/")
HTTPServer(("127.0.0.1", PORT), H).serve_forever()
