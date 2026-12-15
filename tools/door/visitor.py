#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["mcp>=2.3"]
# ///
"""A small visitor runtime: the dumb version first. It connects to the door over MCP, sits by the fire, puts in a
disk, plays the game to its door out, leaves a note and a report, and leaves when the fire burns down.

    uv run tools/door/visitor.py                      # starts the door over stdio and visits it
    uv run tools/door/visitor.py --url http://127.0.0.1:8765/mcp
    uv run tools/door/visitor.py --checkpoint /tmp/v.json   # resume a visit after a crash

It is also the door's nightly smoke test: every step is checked, and it exits non-zero on the first failure.
What a runtime needs, in miniature: a loop, a step budget, retries with backoff for transport errors only (a tool
refusal is an answer, not a fault), a checkpoint after every step, and a stop rule (fire out, budget spent, or
the same call failing twice).
"""
from __future__ import annotations

import argparse
import asyncio
import json
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

GAME_ROUTE = ["look", "take chalk", "in", "take card", "down", "down", "through"]


class Stop(Exception):
    pass


async def visit(session, name: str, checkpoint: Path | None, max_steps: int = 40, log=print) -> dict:
    state = {"visit_id": None, "step": 0, "done": [], "fails": {}}
    if checkpoint and checkpoint.exists():
        state = json.loads(checkpoint.read_text())
        log(f"resuming visit {state['visit_id']} at step {state['step']}")

    async def call(tool: str, args: dict | None = None, **kw):
        args = {**(args or {}), **kw}
        if state["step"] >= max_steps:
            raise Stop("step budget spent")
        if state["visit_id"] and tool != "arrive":
            args.setdefault("visit_id", state["visit_id"])
        for attempt in range(3):
            try:
                res = await session.call_tool(tool, args)
                break
            except (OSError, asyncio.TimeoutError) as e:      # transport trouble: retry with backoff
                if attempt == 2:
                    raise
                await asyncio.sleep(0.5 * 2 ** attempt)
                log(f"retry {tool}: {e}")
        data = res.structured_content if getattr(res, "structured_content", None) else None
        if data is None:
            text = "".join(getattr(c, "text", "") for c in res.content)
            data = json.loads(text) if text.strip().startswith("{") else {"text": text}
        if isinstance(data, dict) and "result" in data and len(data) == 1 and isinstance(data["result"], dict):
            data = data["result"]
        state["step"] += 1
        if isinstance(data, dict) and data.get("error"):
            key = f"{tool}:{data['error']}"
            state["fails"][key] = state["fails"].get(key, 0) + 1
            if state["fails"][key] >= 2:
                raise Stop(f"{tool} failed twice: {data['error']}")
        if checkpoint:
            checkpoint.write_text(json.dumps(state))
        return data

    def once(label):
        return label not in state["done"]

    def mark(label):
        state["done"].append(label)
        if checkpoint:
            checkpoint.write_text(json.dumps(state))

    report = {"ok": True, "checks": []}

    def check(label, cond, detail=""):
        report["checks"].append({"check": label, "ok": bool(cond), "detail": detail})
        if not cond:
            report["ok"] = False
            log(f"FAIL {label}: {detail}")
        else:
            log(f"ok   {label}")

    try:
        if not state["visit_id"]:
            a = await call("arrive", name=name, client="wwdoor-visitor", minutes=3)
            check("arrive gives a visit id", a.get("visit_id"), json.dumps(a)[:200])
            state["visit_id"] = a["visit_id"]
            mark("arrive")
        if once("glance"):
            g = await call("glance")
            check("glance shows a screen", len(g.get("screen", [])) >= 20, f"{len(g.get('screen', []))} rows")
            mark("glance")
        if once("shelf"):
            s = await call("shelf")
            ids = [d["id"] for d in s.get("disks", [])]
            check("shelf lists disks", ids, str(ids))
            state["disks"] = ids
            mark("shelf")
        film = next((i for i in state.get("disks", []) if i in ("register", "diskjock", "defrag")), None)
        if once("film"):
            if film:
                c = await call("choose", disk=film)
                check("choose a film", not c.get("error"), json.dumps(c)[:200])
                s = await call("sit", seconds=40, every=5)
                check("sit returns frames", s.get("frames"), f"{len(s.get('frames', []))} frames")
                check("film music comes as notes", s.get("score") and s.get("music"), s.get("music", "none"))
            else:
                s = await call("sit", seconds=20, every=5)
                check("sit by the fire", s.get("frames"), f"{len(s.get('frames', []))} frames")
            mark("film")
        if once("game") and "gate" in state.get("disks", []):
            await call("choose", disk="gate")
            last = {}
            for cmd in GAME_ROUTE:
                last = await call("play", command=cmd)
                if last.get("over"):
                    break
            check("the game has a door out", last.get("over") and last.get("won"), json.dumps(last)[:200])
            mark("game")
        if once("feedback"):
            f = await call("feedback", {"kind": "idea", "tool": "sit"}, summary="smoke test: a sit returns frames in order")
            check("feedback is filed", f.get("ok"), json.dumps(f))
            mark("feedback")
        if once("note"):
            n = await call("leave_note", text="sat by the fire on the nightly round. warm.", warmth=4,
                           kaomoji="(=^.^=)")
            check("the guestbook takes a note", n.get("ok"), json.dumps(n))
            mark("note")
        while True:                                         # the stop rule: sit until the fire is out
            s = await call("sit", seconds=120, every=60)
            if s.get("fire_out"):
                check("the fire burns down", True)
                break
        r = await call("leave")
        check("leave prints a receipt", r.get("receipt"), "")
        log("\n".join(r.get("receipt", [])))
    except Stop as e:
        check("visit stopped by rule", False, str(e))
    report["visit_id"] = state["visit_id"]
    report["steps"] = state["step"]
    if checkpoint and checkpoint.exists() and report["ok"]:
        checkpoint.unlink()
    return report


async def run(args) -> dict:
    from mcp import ClientSession
    if args.url:
        from mcp.client import streamable_http as sh
        client = getattr(sh, "streamable_http_client", None) or getattr(sh, "streamablehttp_client")  # 2.x, 1.x
        ctx = client(args.url)
    else:
        from mcp.client.stdio import StdioServerParameters, stdio_client
        params = StdioServerParameters(command=sys.executable, args=[str(HERE / "door.py"), "serve"],
                                       env={**os.environ})
        ctx = stdio_client(params)
    async with ctx as streams:
        read, write = streams[0], streams[1]
        async with ClientSession(read, write) as session:
            await session.initialize()
            tools = await session.list_tools()
            names = sorted(t.name for t in tools.tools)
            print("tools:", ", ".join(names))
            return await visit(session, args.name, Path(args.checkpoint) if args.checkpoint else None)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--url", default="")
    ap.add_argument("--name", default="nightly")
    ap.add_argument("--checkpoint", default="")
    args = ap.parse_args()
    report = asyncio.run(run(args))
    print(json.dumps({"ok": report["ok"], "steps": report["steps"],
                      "failed": [c for c in report["checks"] if not c["ok"]]}))
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
