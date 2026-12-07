"""Smoke test for loop.py with no desktop and no model: a fake WibWob-DOS API (httpx.MockTransport) and a
scripted LLM. Checks that run_goal dispatches tools, gates finish_task on read_screen, forwards the
figlet font, rejects non-object arguments, survives an LLM error, and that compose_primers reports
API-returned ids and ok:false when nothing opens.

    uv run --with httpx tools/local_agent/eval/test_smoke.py
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

import httpx

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import loop  # noqa: E402


class FakeDesk:
    def __init__(self, primer_fail: bool = False):
        self.wins: dict[str, dict] = {}
        self.n = 0
        self.primer_fail = primer_fail
        self.figlet_bodies: list[dict] = []

    def _new(self, typ: str, rect: dict, props: dict | None = None) -> dict:
        self.n += 1
        wid = f"w{100 + self.n}"
        self.wins[wid] = {"id": wid, "type": typ, "title": typ, "rect": rect, "z": -self.n, "props": props or {}}
        return self.wins[wid]

    def handle(self, req: httpx.Request) -> httpx.Response:
        p, body = req.url.path, json.loads(req.content or b"{}")
        if p == "/state":
            return httpx.Response(200, json={"windows": list(self.wins.values()), "canvas": {"width": 160, "height": 49}})
        if p == "/primers/list":
            return httpx.Response(200, json={"primers": [
                {"name": "cat-a", "path": "modules/x/primers/cat-a.txt", "width": 16, "height": 11},
                {"name": "cat-b", "path": "modules/x/primers/cat-b.txt", "width": 12, "height": 6}]})
        if p == "/windows" and req.method == "POST":
            r = {"x": body.get("x", 0), "y": body.get("y", 0), "w": body.get("w", 40), "h": body.get("h", 12)}
            return httpx.Response(200, json=self._new(body.get("type", "text_editor"), r))
        if p == "/menu/command" and body.get("command") == "open_primer":
            if self.primer_fail:
                return httpx.Response(400, json={"detail": "primer not found"})
            a = body["args"]
            w = self._new("frame_player", {k: int(a[k]) for k in "xywh"}, {"path": a["path"]})
            return httpx.Response(200, json={"result": json.dumps({"ok": True, "id": w["id"]})})
        if p.endswith("/move"):
            w = self.wins[p.split("/")[2]]
            w["rect"] = {**w["rect"], **{k: body[k] for k in "xywh" if k in body}}
            return httpx.Response(200, json=w)
        if p.endswith("/send_figlet"):
            self.figlet_bodies.append(body)
            self.wins[p.split("/")[2]]["props"]["content"] = f"<{body.get('text')} in figlet>"
            return httpx.Response(200, json={"ok": True})
        if p.startswith("/windows/") and req.method == "GET":
            return httpx.Response(200, json=self.wins[p.split("/")[2]])
        if p == "/screenshot":
            return httpx.Response(200, json={"text": "screen"})
        return httpx.Response(200, json={"ok": True})


def scripted_llm(turns: list, extraction=None):
    """Each turn is a list of (tool name, arguments) or the string 'error' for an HTTP 500. extraction answers
    the extract_requirements call (the request with response_format): a dict is sent as JSON, a str as is."""
    it = iter(turns)
    ext = {"counts": [], "wants_text": False} if extraction is None else extraction

    def handle(req: httpx.Request) -> httpx.Response:
        if "response_format" in json.loads(req.content or b"{}"):
            content = ext if isinstance(ext, str) else json.dumps(ext)
            return httpx.Response(200, json={"choices": [{"message": {"content": content}}]})
        t = next(it, [("finish_task", {"summary": "done"})])
        if t == "error":
            return httpx.Response(500, text="boom")
        calls = [{"id": f"c{i}", "type": "function",
                  "function": {"name": n, "arguments": a if isinstance(a, str) else json.dumps(a)}}
                 for i, (n, a) in enumerate(t)]
        return httpx.Response(200, json={"choices": [{"message": {"content": "", "tool_calls": calls}}]})
    return httpx.Client(transport=httpx.MockTransport(handle), base_url="http://llm")


def client(desk: FakeDesk) -> httpx.Client:
    return httpx.Client(transport=httpx.MockTransport(desk.handle), base_url="http://api")


def main() -> int:
    fails = []

    def check(cond: bool, what: str) -> None:
        print(("ok   " if cond else "FAIL ") + what)
        if not cond:
            fails.append(what)

    loop.look_text = lambda api, owned: ("screen text", True)  # no screenshot endpoint in the fake

    desk = FakeDesk()
    res = loop.run_goal("Open a text editor and write HI in big FIGlet letters in the slant font.",
                        client(desk), scripted_llm([
                            "error",
                            [("open_window", "[1, 2]")],
                            [("open_window", {"type": "text_editor"})],
                            [("write_figlet", {"window_id": "w101", "text": "HI", "font": "slant"})],
                            [("finish_task", {"summary": "early"})],
                            [("read_screen", {}), ("finish_task", {"summary": "done"}), ("open_window", {"type": "life"})],
                        ], extraction={"counts": [{"type": "text_editor", "min": 1}], "wants_text": True}), steps=10)
    s = res["summary"]
    calls = [c for r in res["steps"] for c in r["tool_calls"]]
    check(s["finished"] is True, "run finishes")
    check(s["llm_errors"] == 1, "LLM HTTP error counted, run continues")
    check(any("must be a JSON object" in c["result"] for c in calls), "non-object arguments rejected")
    check(desk.figlet_bodies and desk.figlet_bodies[0].get("font") == "slant", "figlet font forwarded")
    check(any(c["name"] == "finish_task" and not c["ok"] for c in calls), "finish refused before read_screen")
    check(calls[-1].get("skipped") and len([w for w in desk.wins.values() if w["type"] == "life"]) == 0,
          "no dispatch after finish_task succeeds")

    desk = FakeDesk()
    res = loop.run_goal("Open two text editors.", client(desk), scripted_llm([
        [("open_window", {"type": "text_editor"})],
        [("read_screen", {}), ("finish_task", {"summary": "one"})],
        [("open_window", {"type": "text_editor"})], [("place_window", {"window_id": "w102", "slot": "right"})],
        [("read_screen", {}), ("finish_task", {"summary": "two"})],
    ], extraction={"counts": [{"type": "text_editor", "min": 2}], "wants_text": False}), steps=8)
    fin = [c for r in res["steps"] for c in r["tool_calls"] if c["name"] == "finish_task"]
    check(len(fin) == 2 and not fin[0]["ok"] and "2 text_editor" in fin[0]["result"] and fin[1]["ok"],
          "extracted count gates finish_task until two editors are open")

    check(loop.validate_requirements({"counts": [{"type": "sofa", "min": 1}], "wants_text": False}) is None
          and loop.validate_requirements({"counts": [{"type": "life", "min": 0}], "wants_text": False}) is None,
          "validation rejects unknown types and min < 1")

    desk = FakeDesk()
    res = loop.run_goal("Open two text editors.", client(desk), scripted_llm([
        [("open_window", {"type": "text_editor"})],
        [("read_screen", {}), ("finish_task", {"summary": "one"})],
    ], extraction="not json"), steps=4)
    s = res["summary"]
    check(s["finished"] is True, "invalid extraction: no count gate, empty editor allowed without write_text")

    desk = FakeDesk()
    res = loop.run_goal("Explicit.", client(desk), scripted_llm([
        [("open_window", {"type": "life"})], [("read_screen", {}), ("finish_task", {"summary": "x"})],
        [("open_window", {"type": "life"})], [("place_window", {"window_id": "w102", "slot": "right"})], [("read_screen", {}), ("finish_task", {"summary": "y"})],
    ], extraction={"counts": [], "wants_text": False}), steps=8,
        require={"counts": [{"type": "life", "min": 2}], "wants_text": False})
    fin = [c for r in res["steps"] for c in r["tool_calls"] if c["name"] == "finish_task"]
    check(len(fin) == 2 and not fin[0]["ok"] and fin[1]["ok"], "explicit require= wins over extraction")

    desk = FakeDesk()
    ok, out = loop.call_tool(client(desk), "compose_primers", {"names": ["cat-a", "cat-b", "nope"]}, set())
    r = json.loads(out)
    check(ok and sorted(r["window_ids"]) == sorted(desk.wins), "compose returns the API's window ids")
    check(r["unknown"] == ["nope"], "compose reports unknown names")

    desk = FakeDesk(primer_fail=True)
    ok, out = loop.call_tool(client(desk), "compose_primers", {"names": ["cat-a"]}, set())
    check(not ok and "cat-a" in json.loads(out).get("failed", {}), "compose is ok:false when nothing opens")

    print("RESULT", "all good" if not fails else f"{len(fails)} failed")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
