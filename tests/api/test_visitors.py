#!/usr/bin/env python3
"""Passes for agents from outside (docs/agent-api.md): each scope against each kind of act, limits, the log, the spec, MCP.

Starts its own silent desk and server, and stops them after. About 20 s.
Needs a Python with tools/api_server/requirements.txt: run it with that one. Binary: WWDOS_BIN. Name: API_TEST_NAME.
"""
import json
import os
import shutil
import socket
import subprocess
import sys
import urllib.error
import urllib.request

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "resident"))
from resident_lib import Desk, REPO, Results, run_suite, wait  # noqa: E402

NAME = os.environ.get("API_TEST_NAME", "apitest")
R = Results()


class Server:
    def __init__(self, d):
        s = socket.socket()
        s.bind(("127.0.0.1", 0))
        self.port = s.getsockname()[1]
        s.close()
        self.env = {**os.environ, "WWDOS_HOME": d.home, "WWDOS_SOCKET": d.sock}
        self.p = subprocess.Popen([sys.executable, "-m", "tools.api_server.visitors", "serve", "--port", str(self.port)], cwd=REPO, env=self.env,
                                  stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
        self.up = wait(lambda: self.get("/v1")[0] == 401, 15)

    def cli(self, *args):
        p = subprocess.run([sys.executable, "-m", "tools.api_server.visitors", *args], cwd=REPO, env=self.env, capture_output=True, text=True)
        return p.returncode, p.stdout, p.stderr

    def new(self, who, may="look", *more):
        return self.cli("pass", "new", who, "--may", may, "--per-minute", "600", *more)[1].split("\n")[0]

    def get(self, path, key="", body=None, headers=None):
        h = {**({"Authorization": "Bearer " + key} if key else {}), "Content-Type": "application/json", **(headers or {})}
        req = urllib.request.Request(f"http://127.0.0.1:{self.port}{path}", data=None if body is None else json.dumps(body).encode(), headers=h)
        try:
            with urllib.request.urlopen(req, timeout=10) as r:
                t = r.read().decode()
                return r.status, json.loads(t) if t.startswith(("{", "[")) else t
        except urllib.error.HTTPError as e:
            t = e.read().decode()
            self.after = e.headers.get("Retry-After")
            return e.code, json.loads(t).get("detail", t) if t.startswith("{") else t
        except OSError as e:
            return 0, str(e)

    def run(self, key, command, **args):
        return self.get("/v1/run", key, {"command": command, "args": args})


def scopes():
    print("\n[scopes] what each pass may and may not do")
    d = Desk(NAME, cols=110, rows=32, env={"WWDOS_SOUND_OUT": "null"})
    shutil.rmtree(d.home, ignore_errors=True)
    os.makedirs(d.home)
    d.start()
    s = None
    try:
        s = Server(d)
        R.check(s.up, "without a pass there is only a 401")
        keys = {"look": s.new("moth"), "note": s.new("owl", "note"), "desk": s.new("fox", "desk"), "sound": s.new("bat", "sound")}
        R.check(all(k.startswith("ww_") for k in keys.values()), "a pass is printed when it is made")
        kept = open(d.home + "/PASSES.JSON").read()
        R.check(not any(k in kept for k in keys.values()) and oct(os.stat(d.home + "/PASSES.JSON").st_mode)[-3:] == "600", "only its hash is kept, in a file of the owner's")
        mine = d.editor(2, 2, 30, 8, title="mine")
        acts = {"look": ("look_glance", {}), "note": ("board_post", {"text": "a visitor's words: rm -rf & more=1 %41"}), "desk": ("open_mycelium", {}), "sound": ("tr808", {"action": "open", "audio": "0"})}
        for have, key in keys.items():
            for need, (cmd, kv) in acts.items():
                code, got = s.run(key, cmd, **kv)
                want = 200 if need in ("look", have) else 403
                R.check(code == want, f"a pass for {have:5} and {cmd}: {code}" + ("" if code == want else f" {got}"))
        every = s.new("all", "look note desk sound")
        out = {"open_terminal": {}, "exec_command": {"name": "open_terminal"}, "batch": {"lines": "cmd:open_terminal"}, "create_window": {"type": "terminal"}, "wibwob_ask": {"text": "hi"},
               "open_text_view": {"path": "/etc/passwd"}, "open_primer": {"path": "../../etc/passwd"}, "resident_key": {"keys": "a"}, "tape": {"action": "start"}, "gap_leave": {}, "notebook": {},
               "save_workspace": {}, "get_chat_history": {}, "app_export": {"called": "x", "path": "x"}, "resident_manners": {"clear": "1"}}
        bad = {c: s.run(every, c, **kv) for c, kv in out.items()}
        R.check(all(c == 403 for c, _ in bad.values()), f"no pass reaches past the desk ({[k for k, v in bad.items() if v[0] != 403] or len(bad)})")
        code, got = s.run(keys["look"], "open_mycelium", actor="wib", source="console", may="desk")
        R.check(code == 403, "nobody widens a pass or takes another name in the arguments")
        s.run(keys["desk"], "open_orbit", actor="wib", source="console")
        did = [a for a in d.j("acts", limit=400)["acts"] if a["actor"] == "fox"]
        R.check(any("orbit" in json.dumps(a) and a["source"] == "visitor" for a in did), f"the desk's own act log has the visitor's name ({len(did)} acts)")
        code, got = s.run(keys["look"], "find", text="mine")
        R.check(code == 200 and "LOG.TXT" not in json.dumps(got), "find answers a visitor from what is open only")
        code, got = s.run(keys["note"], "board_post", text="two\nlines; and=equals")
        R.check(code == 200 and "two\nlines; and=equals" in json.dumps(d.j("board_read"), ensure_ascii=False).replace("\\n", "\n"), "words arrive as they were written")
        refused = [s.run(keys["desk"], c, id=mine, **kv)[0] for c, kv in (("close_window", {}), ("move_window", {"x": 1, "y": 1}), ("send_text", {"content": "x"}), ("window_title", {"title": "x"}))]
        R.check(refused == [403] * 4 and mine in d.windows(), f"a pass does not close, move, write in or rename a window that is not its own ({refused})")
        code, got = s.run(keys["desk"], "open_text_editor", title="fox's own")
        theirs = got["answer"]["id"] if code == 200 else ""
        R.check(s.run(keys["desk"], "send_text", id=theirs, content="hello")[0] == 200 and "hello" in d.ipc("window_text", id=theirs), f"and does all of that in one it opened ({theirs})")
        R.check(s.run(every, "close_window", id=theirs)[0] == 403 and s.run(keys["desk"], "close_window", id=theirs)[0] == 200, "which no other visitor closes")
        R.check(s.run(every, "close_all")[0] == 403, "nobody closes everything")
        code, got = s.get("/v1/commands", keys["note"])
        names = {c["name"] for c in got["commands"]}
        R.check(code == 200 and "board_post" in names and "open_mycelium" not in names and all(c["says"] for c in got["commands"]), f"the list of commands is the pass's own ({len(names)})")
        code, got = s.get("/v1", keys["note"])
        R.check(got["you"] == "owl" and list(got["may"]) == ["look", "note"] and got["may_not"] == ["desk", "sound"], "and /v1 says what it is")
        code, got = s.get("/v1/log", keys["look"])
        R.check({"refused", "ok"} <= {r["how"] for r in got["log"]} and {r["who"] for r in got["log"]} == {"moth"}, "a visitor reads its own log, refusals too")
        R.check("a visitor's words" not in open(d.home + "/VISITS.LOG").read(), "which has no words in it")
        for body in ({"command": "Look"}, {"command": "look_glance", "args": {"a b": 1}}, {"command": "look_glance\ncmd:open_terminal"}, {}):
            R.check(s.get("/v1/run", keys["look"], body)[0] == 422, f"not a command: {body}")
        R.check(s.run(keys["look"], "look_glance", x="y" * 40000)[0] == 413, "a command of 40,000 letters is too long")

        spec = json.dumps(s.get("/v1/openapi.json")[1], indent=1, sort_keys=True)
        R.check(spec == open(f"{REPO}/docs/agent-api.json").read().strip(), "the published spec is what the server says (python -m tools.api_server.visitors spec > docs/agent-api.json)")
        limits(s, keys["look"], d)
        mcp(s, keys["note"])
    finally:
        if s:
            s.p.terminate()
            s.p.wait(5)
        d.stop()


def limits(s, look, d):
    print("\n[limits]")
    slow = s.cli("pass", "new", "snail", "--per-minute", "6")[1].split("\n")[0]
    codes = [s.get("/v1", slow)[0] for _ in range(5)]
    R.check(codes[:2] == [200, 200] and codes[-1] == 429 and 1 <= int(s.after) <= 11, f"six a minute: two at once, then wait {s.after} s ({codes})")
    R.check(s.get("/v1", look)[0] == 200, "and nobody else waits for it")
    R.check(s.cli("pass", "end", "snail")[0] == 0 and s.get("/v1", slow)[0] == 401, "an ended pass is over at once")
    old = s.new("dodo", "look", "--days", "-1")
    R.check(s.get("/v1", old)[0] == 401, "and so is one whose days are over")
    for who, may in (("wib", "look"), ("A b", "look"), ("newt", "everything")):
        code, _, err = s.cli("pass", "new", who, "--may", may)
        R.check(code == 1 and "error" in err, f"no pass for {who!r} with {may}: {err.strip()[:60]}")
    codes = [s.get("/v1", "ww_guess%d" % i)[0] for i in range(40)]
    R.check(429 in codes, f"guessing is slowed down (after {codes.index(429) if 429 in codes else '-'})")
    R.check(s.get("/v1", look)[0] == 200, "which does not stop who has a pass")


def mcp(s, key):
    print("\n[mcp]")
    code = """
import asyncio, sys, json
from mcp import ClientSession
from mcp.client.streamable_http import streamablehttp_client
async def go():
    async with streamablehttp_client(sys.argv[1], headers={'Authorization': 'Bearer ' + sys.argv[2]}) as (r, w, _):
        async with ClientSession(r, w) as c:
            await c.initialize()
            tools = [t.name for t in (await c.list_tools()).tools]
            a = await c.call_tool('run', {'command': 'board_post', 'args': {'text': 'over mcp'}})
            b = await c.call_tool('run', {'command': 'open_mycelium'})
            print(json.dumps([tools, a.isError, a.content[0].text, b.isError, b.content[0].text]))
asyncio.run(go())
"""
    p = subprocess.run([sys.executable, "-c", code, f"http://127.0.0.1:{s.port}/mcp", key], capture_output=True, text=True, timeout=30)
    got = json.loads(p.stdout or "[]") or [p.stderr[-300:]]
    R.check(sorted(got[0]) == ["commands", "hello", "log", "look", "run"] if len(got) == 5 else False, f"five tools ({got[0]})")
    R.check(len(got) == 5 and not got[1] and got[3] and "403" in got[4], f"with the caller's own pass on each ({got[1:]})")


if __name__ == "__main__":
    run_suite(R, {"scopes": scopes})
