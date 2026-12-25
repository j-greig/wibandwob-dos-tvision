#!/usr/bin/env python3
"""The chat's model paths, with stand-ins for the programs they start (no model, no network).

    WWDOS_BIN=<binary> python3 tests/resident/test_chat_models.py

A private folder on PATH holds a `claude` (auth status, and Scramble's `claude -p`), a `node` that speaks the
chat bridge's line protocol, a `curl` that answers as the Messages API or OpenRouter does, and a `say` that
writes down what it is told to speak. Each desk starts in a folder of its own, with its own llm_config.json.
"""
import json
import os
import shutil
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import resident_lib
from resident_lib import Desk

NAME = os.environ.get("CHAT_TEST_NAME", "chattest")
FAKE = f"/tmp/wibwob_{NAME}.fake"
desks = 0   # each desk has its own name: one closing late would unlink the next one's socket
passed = failed = 0


def check(name, ok, seen=""):
    global passed, failed
    passed, failed = passed + bool(ok), failed + (not ok)
    print(("ok    " if ok else "FAIL  ") + name + ("" if ok else f"   saw: {str(seen)[:600]}"), flush=True)


PROGRAMS = {
    "claude": r'''
import json, os, sys
d = os.path.dirname(os.path.abspath(__file__))
if sys.argv[1:3] == ["auth", "status"]:
    print(json.dumps({"loggedIn": True, "authMethod": "stand-in", "email": "nobody@example.invalid"}, indent=2))
    sys.exit(0)
json.dump({"argv": sys.argv[1:], "cwd": os.getcwd()}, open(d + "/claude.json", "w"))
if "please fail" in sys.argv[-1]: sys.exit(7)
print("Hello, I SAID \"hi\" $HOME `x`\n")
''',
    "node": r'''
import json, os, sys, time
d = os.path.dirname(os.path.abspath(__file__))
def say(type, **data):
    sys.stdout.write(json.dumps({"type": type, "data": data, "timestamp": 1}, separators=(",", ":"), ensure_ascii=False) + "\n")
    sys.stdout.flush()
say("BRIDGE_READY", version="1.0.0")
for line in sys.stdin:
    open(d + "/node.log", "a").write(line)
    m = json.loads(line)
    if m["type"] == "START_SESSION":
        time.sleep(0.2)
        say("SESSION_STARTED", sessionId="s1", systemPrompt=m["data"]["customSystemPrompt"] + " an ERROR here " * 600)
    elif m["type"] == "SEND_QUERY":
        q = m["data"]["query"]
        say("QUERY_STARTED", sessionId="s1", query=q)
        parts = ["Wib: he said \"hi\"\n", "Wob: back\\slash\ttab \u00e9"]
        if "long" in q: parts = ["word%d " % i for i in range(12)] + ["x" * 9000]
        if "slow" in q: time.sleep(2.0)
        if "die" in q: sys.exit(3)
        if "fail" in q:
            say("ERROR", errorType="SDK_ERROR", message="it \"broke\"")
            continue
        for p in parts: say("CONTENT_DELTA", sessionId="s1", content=p, isPartial=True)
        say("MESSAGE_COMPLETE", sessionId="s1", fullResponse="".join(parts), finishReason="unknown")
''',
    "curl": r'''
import json, os, sys
d = os.path.dirname(os.path.abspath(__file__))
a = sys.argv[1:]
body = a[a.index("-d") + 1] if "-d" in a else open(a[a.index("--data") + 1][1:]).read()
try: payload = json.loads(body)
except ValueError as e: payload = "not JSON: %s" % e
json.dump({"argv": a, "payload": payload}, open(d + "/curl.json", "w"))
if "please fail" in body: sys.exit(22)
if "browser/fetch_ext" in " ".join(a):
    print(json.dumps({"title": "A \"page\"", "tui_text": None, "markdown": "# caf\u00e9 \U0001f408\nline \"two\"\n",
                      "assets": [{"source_url": "http://x/1.png"}]}, separators=(",", ":")))
elif "openrouter.ai" in " ".join(a):
    print(json.dumps({"id": "x", "choices": [{"message": {"role": "assistant", "content": "From \"THE\" router\nline two"}}]}))
else:
    print(json.dumps({"model": "m", "id": "x", "type": "message", "content": [{"type": "text", "text": "From \"THE\" api\nline two"}]}))
''',
    "say": r'''
import json, os, sys
open(os.path.dirname(os.path.abspath(__file__)) + "/say.log", "a").write(json.dumps(sys.argv[1:]) + "\n")
''',
}


def make_fakes(programs):
    shutil.rmtree(FAKE, ignore_errors=True)
    os.makedirs(FAKE)
    for name in programs:
        with open(f"{FAKE}/{name}", "w") as f:
            f.write("#!/usr/bin/python3\n" + PROGRAMS[name].lstrip())
        os.chmod(f"{FAKE}/{name}", 0o755)


def make_root(api_enabled=False):
    """The folder the desk starts in: a chat bridge that looks installed, and an llm_config.json."""
    root = f"{FAKE}/root"
    sdk = f"{root}/app/llm/sdk_bridge/node_modules/@anthropic-ai/claude-agent-sdk"
    os.makedirs(sdk)
    os.makedirs(f"{root}/app/llm/config")
    open(f"{sdk}/package.json", "w").write("{}")
    open(f"{root}/app/llm/sdk_bridge/claude_sdk_bridge.js", "w").write("// the stand-in node reads nothing\n")
    real = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../app/llm/config/llm_config.json")
    cfg = json.load(open(real))
    cfg["providers"]["anthropic_api"]["enabled"] = api_enabled
    json.dump(cfg, open(f"{root}/app/llm/config/llm_config.json", "w"), indent=2)
    return root


def wait(cond, timeout=12.0):
    t0 = time.time()
    while time.time() - t0 < timeout:
        got = cond()
        if got:
            return got
        time.sleep(0.1)
    return None


def desk(programs, env=None, api_enabled=False, panel=""):
    make_fakes(programs)
    resident_lib.REPO = make_root(api_enabled)
    base = {"PATH": f"{FAKE}:/usr/bin:/bin:/usr/sbin:/sbin", "ANTHROPIC_API_KEY": "", "OPENROUTER_API_KEY": "",
            "WIBWOB_TTS": "0", "WWDOS_MIND": "0", "WWDOS_PROMPT": f"{FAKE}/prompt.md"}
    open(f"{FAKE}/prompt.md", "w").write("A \"quoted\" prompt\nwith\ttabs \\ and more.\n")
    global desks
    desks += 1
    d = Desk(f"{NAME}{desks}", env={**base, **(env or {})})
    shutil.rmtree(d.home, ignore_errors=True)
    if panel:
        os.makedirs(d.home)
        open(f"{d.home}/PANEL.INI", "w").write(panel)
    return d.start()


def history(d):
    return [(m["role"], m["content"]) for m in d.j("get_chat_history")["messages"]]


def lines(d, wid):
    return d.j("window_text", id=wid)["lines"]


def fake_json(name):
    try:
        return json.load(open(f"{FAKE}/{name}"))
    except (OSError, ValueError):
        return None


def chat(d):
    wid = d.j("create_window", type="wibwob", x=2, y=1, w=70, h=24)["id"]
    time.sleep(0.3)
    return wid


def ask(d, text):
    n = len(history(d))
    d.ipc("wibwob_ask", text=text)
    return n


REPLY = "Wib: he said \"hi\"\nWob: back\\slash\ttab \u00e9"


def bridge_desk():
    print("--- Wib&Wob through the Node bridge")
    d = desk(["claude", "node", "say"], {"WIBWOB_TTS": "1"})
    try:
        w = chat(d)
        ask(d, "hello \"there\"\nsecond\tline")
        check("the first question waits for the session, then streams its reply",
              wait(lambda: history(d)[-1:] == [("assistant", REPLY)]), history(d))
        check("the history has the greeting, the question and the reply",
              [r for r, _ in history(d)] == ["system", "user", "assistant"], history(d))
        sent = [json.loads(l) for l in open(f"{FAKE}/node.log")]
        check("one session with the prompt file's text, then the question",
              [m["type"] for m in sent] == ["START_SESSION", "SEND_QUERY"] and
              sent[0]["data"]["customSystemPrompt"] == open(f"{FAKE}/prompt.md").read(), sent)
        check("the session's settings", {k: sent[0]["data"][k] for k in ("maxTurns", "allowedTools", "model")} ==
              {"maxTurns": 50, "allowedTools": ["Read", "Write", "Grep", "WebSearch", "WebFetch"], "model": "claude-sonnet-4-6"}, sent[0])
        check("the question carries who is speaking and keeps its own text",
              sent[1]["data"]["query"].endswith("hello \"there\"\nsecond\tline") and len(sent[1]["data"]["query"]) > 30, sent[1])
        spoken = wait(lambda: (lambda s: s if sum("--" in a for a in s) >= 3 else None)(
            [json.loads(l) for l in open(f"{FAKE}/say.log")] if os.path.exists(f"{FAKE}/say.log") else []))
        said = [a for a in spoken or [] if "--" in a]
        check("the ask is spoken as the person, the reply as Wib and as Wob",
              ["-v", "Daniel", "-r", "190", "--", "hello \"there\"\nsecond\tline\n"] in said and
              ["-v", "Sandy", "-r", "205", "--", "he said \"hi\""] in said and
              any(a[1].startswith("Grandpa") and a[-1] == "back\\slash\ttab \u00e9" for a in said), said)
        check("describe tells the same", "3 messages; the last from Wib&Wob" in json.dumps(d.j("describe", id=w)), d.j("describe", id=w))

        ask(d, "a long one")
        want = "".join("word%d " % i for i in range(12)) + "x" * 9000
        check("a reply line longer than 4096 bytes arrives whole", wait(lambda: history(d)[-1][1] == want), history(d)[-1][1][-80:])
        time.sleep(0.3)

        ask(d, "please fail ERROR")
        check("an error from the bridge is a system line", wait(lambda: history(d)[-1] == ("system", "Error: it \"broke\"")), history(d)[-2:])

        ask(d, "a slow one")
        time.sleep(0.4)
        d.ipc("wibwob_ask", text="queued one")
        d.ipc("wibwob_ask", text="queued two")
        time.sleep(0.2)
        text = lines(d, w)
        check("lines asked while a reply streams wait", "waiting: queued one" in text and "waiting: queued two" in text, text[-4:])
        ok = wait(lambda: len([1 for r, c in history(d) if r == "user" and c.startswith("queued")]) == 2 and
                  history(d)[-1] == ("assistant", REPLY))
        check("and are sent in order when it ends", ok, history(d)[-6:])
        tail = history(d)[-6:]
        check("each reply stands after its own question", tail == [
            ("user", "a slow one"), ("assistant", REPLY), ("user", "queued one"), ("assistant", REPLY),
            ("user", "queued two"), ("assistant", REPLY)], tail)

        ask(d, "a slow one again")
        time.sleep(0.4)
        d.person_keys("Escape")
        check("Esc cancels the reply in progress",
              wait(lambda: history(d)[-1] == ("system", "Error: Request cancelled by user"), 3), history(d)[-2:])
        time.sleep(2.5)

        for cmd, want in (("/model", "Provider: claude_code_sdk\nModel: sonnet"), ("/help", "Available commands:")):
            ask(d, cmd)
            check(f"{cmd} answers without the model", wait(lambda: history(d)[-1][1].startswith(want), 3), history(d)[-1])
        ask(d, "/export out.txt")
        got = wait(lambda: os.path.exists(f"{FAKE}/root/out.txt") and open(f"{FAKE}/root/out.txt").read(), 3) or ""
        check("/export writes the messages with their continuation lines indented",
              got.startswith("=== Wib&Wob Chat Export ===\nExported: ") and " User: hello \"there\"\n    second\tline\n\n" in got, got[:300])
        ask(d, "/clear")
        check("/clear leaves one line", wait(lambda: history(d) == [("system", "Chat cleared")], 3), history(d))

        ask(d, "now die")
        acts = lambda: [a["what"] for a in d.j("acts", limit=50)["acts"]]
        check("a bridge that ends is a line in the act log", wait(lambda: any("bridge process ended (exit 3)" in a for a in acts())), acts()[-5:])
        check("and in the chat, which is free again", wait(lambda: history(d)[-1] ==
              ("system", "Error: The chat's bridge process ended (exit 3)"), 3), history(d)[-1])
        ask(d, "hello again")
        check("the next question starts a new bridge", wait(lambda: history(d)[-1] == ("assistant", REPLY)), history(d)[-2:])
        check("the desk goes on", d.alive() and d.ipc("get_canvas_size"))
    finally:
        d.stop()


def api_desk():
    print("--- Wib&Wob and Scramble with an API key")
    d = desk(["curl"], {"ANTHROPIC_API_KEY": "sk-ant-stand-in"}, api_enabled=True)
    try:
        chat(d)
        ask(d, "say \"it\"\nplease")
        check("the reply is read whole, quotes and lines", wait(lambda: history(d)[-1] == ("assistant", "From \"THE\" api\nline two")), history(d)[-1])
        r = fake_json("curl.json")
        check("the request: endpoint, key, version", "https://api.anthropic.com/v1/messages" in r["argv"] and
              "x-api-key: sk-ant-stand-in" in r["argv"] and "anthropic-version: 2023-06-01" in r["argv"], r["argv"])
        p = r["payload"]
        check("the payload: model, limit, prompt, question", isinstance(p, dict) and p["model"] == "claude-sonnet-4-6" and
              p["max_tokens"] == 4096 and p["system"] == open(f"{FAKE}/prompt.md").read() and
              p["messages"][-1]["content"].endswith("say \"it\"\nplease"), p)
        ask(d, "and again")
        wait(lambda: len(history(d)) >= 5 and history(d)[-1][0] == "assistant")
        p = fake_json("curl.json")["payload"]
        check("the next request carries the conversation", isinstance(p, dict) and
              [m["role"] for m in p["messages"]] == ["user", "assistant", "user"] and
              p["messages"][1]["content"] == "From \"THE\" api\nline two", p)
        ask(d, "please fail")
        check("a failed request is an error line",
              wait(lambda: "Curl failed or empty response. Exit code: " in history(d)[-1][1] and history(d)[-1][0] == "system"), history(d)[-1])
        ask(d, "/model")
        check("/model names it", wait(lambda: history(d)[-1][1] == "Provider: anthropic_api\nModel: claude-sonnet-4-6", 3), history(d)[-1])
        scramble(d, "from \"the\" api\nline two")
        r = fake_json("curl.json")
        p = r["payload"]
        check("Scramble's payload", isinstance(p, dict) and p["model"] == "claude-haiku-4-5-20251001" and p["max_tokens"] == 200 and
              p["system"].startswith("you are scramble, a cat") and "THE DESKTOP" in p["messages"][0]["content"] and
              "x-api-key: sk-ant-stand-in" in r["argv"], p)
    finally:
        d.stop()


def scramble(d, want):
    """Ask Scramble; her reply is want in lower case with one of her faces after it."""
    d.ipc("open_scramble")
    time.sleep(0.4)
    d.ipc("scramble_expand")
    time.sleep(0.3)
    sid = [w["id"] for w in d.state()["windows"] if w["type"] == "scramble"][0]
    r = d.ipc("scramble_say", text="what is \"this\" $x `y`")
    check("Scramble thinks while her model runs", "*thinking*" in r, r)
    got = wait(lambda: (lambda t: t if want in t else None)("\n".join(lines(d, sid))))
    check("Scramble's reply, in her voice", got and ("(=^" in got.split(want)[1] or "ᐟ" in got.split(want)[1]), "\n".join(lines(d, sid)))
    time.sleep(1.2)
    return sid


def cli_scramble_desk():
    print("--- Scramble through the claude CLI")
    d = desk(["claude"])
    try:
        sid = scramble(d, "hello, i said \"hi\" $home `x`")
        r = fake_json("claude.json")
        a = r["argv"]
        check("her call: haiku, no tools, no settings, from /tmp", a[:3] == ["-p", "--model", "haiku"] and r["cwd"] == "/tmp" and
              a[a.index("--tools") + 1] == "" and a[a.index("--setting-sources") + 1] == "" and "--strict-mcp-config" in a, a[:12])
        check("the question reaches her unexpanded", a[-1].endswith("what is \"this\" $x `y`"), a[-1][-80:])
        d.ipc("scramble_say", text="please fail")
        check("a call that fails says so", wait(lambda: "scramble: (no response from model — try again)" in lines(d, sid)), lines(d, sid)[-3:])
        d.ipc("scramble_say", text="/who")
        check("/who needs no model", wait(lambda: any("recursive cat" in l for l in lines(d, sid)), 3), lines(d, sid)[-3:])
        chat(d)
        ask(d, "hello")
        check("without node the chat says why it cannot answer",
              wait(lambda: history(d)[-1] == ("system", "The chat needs Node.js (node on PATH)."), 3), history(d))
    finally:
        d.stop()


def router_desk():
    print("--- Scramble through OpenRouter")
    d = desk(["curl"], {"OPENROUTER_API_KEY": "or-stand-in"})
    try:
        scramble(d, "from \"the\" router\nline two")
        r = fake_json("curl.json")
        p = r["payload"]
        check("the request", "Authorization: Bearer or-stand-in" in r["argv"] and isinstance(p, dict) and p["model"] == "openrouter/free" and
              [m["role"] for m in p["messages"]] == ["system", "user"], r)
    finally:
        d.stop()


def safe_desk():
    print("--- safe mode, on since the last boot")
    d = desk(["claude", "node"], panel="[panel]\nsafe=1\n")
    try:
        chat(d)
        ask(d, "hello")
        check("the chat says safe mode", wait(lambda: history(d)[-1][1].startswith("Safe mode: the operator has stopped model calls."), 3), history(d))
        d.ipc("open_scramble")
        time.sleep(0.4)
        r = d.ipc("scramble_say", text="hello")
        check("Scramble calls no model", "no LLM configured" in r and fake_json("claude.json") is None, r)
    finally:
        d.stop()


def key_desk():
    print("--- a key given in Tools > API Key")
    d = desk(["curl"])
    try:
        d.ipc("inject_command", command=171, cmd_id=171)
        time.sleep(0.5)
        d.person_keys("Tab")   # the dialog opens on Cancel
        for c in "sk-ant-given":   # one at a time: three in one read are a paste
            d.person_keys(c)
            time.sleep(0.05)
        d.person_keys("Enter")
        time.sleep(0.5)
        d.person_keys("Enter")   # the box that says so
        time.sleep(0.5)
        chat(d)
        ask(d, "hello")
        check("a chat opened after it uses it", wait(lambda: history(d)[-1] == ("assistant", "From \"THE\" api\nline two")), history(d))
        check("and sends that key", "x-api-key: sk-ant-given" in (fake_json("curl.json") or {}).get("argv", []), fake_json("curl.json"))
        scramble(d, "from \"the\" api\nline two")
    finally:
        d.stop()


def browser_desk():
    print("--- the browser window's answer")
    d = desk(["curl"])
    try:
        d.ipc("open_browser")
        time.sleep(0.4)
        b = [w["id"] for w in d.state()["windows"] if w["type"] == "browser"][0]
        d.ipc("browser_fetch", url="http://x.invalid/it's?a=\"b\"")
        check("the page's text, unescaped", wait(lambda: lines(d, b)[:2] == ["# caf\u00e9 \U0001f408", "line \"two\""]), lines(d, b))
        p = fake_json("curl.json")["payload"]
        check("the request names the page and the width", isinstance(p, dict) and p["url"] == "http://x.invalid/it's?a=\"b\"" and
              p["images"] == "all-inline" and p["width"] >= 20, p)
        check("describe names it", 'A \\"page\\"' in json.dumps(d.j("describe", id=b)), d.j("describe", id=b))
        d.ipc("browser_fetch", url="http://x.invalid/2")
        time.sleep(0.8)
        d.person_keys("b")
        check("b goes back", wait(lambda: "http://x.invalid/it's" in d.j("describe", id=b)["state"], 3), d.j("describe", id=b))
    finally:
        d.stop()


def typing_desk():
    print("--- the input lines, with no model")
    d = desk([])
    try:
        w = chat(d)
        d.person_keys("a", "b", "x", "BSpace", "c", "Enter")
        time.sleep(0.4)
        check("no auth is said plainly", any("No LLM auth." in c for _, c in history(d)), history(d))
        d.ipc("close_window", id=w)
        r = d.j("create_window", type="room_chat", x=2, y=1, w=90, h=20)["id"]
        time.sleep(0.3)
        for k in "hi": d.person_keys(k)
        d.person_keys("x", "BSpace", "Enter")
        time.sleep(0.4)
        check("the room chat takes typed lines", "me: hi" in lines(d, r), lines(d, r))
        for c in "/name": d.person_keys(c)
        d.person_keys("Enter")
        time.sleep(0.4)
        check("and its slash commands", "system: Using default name (assigned by room)" in lines(d, r), lines(d, r))
        d.person_keys("a pasted line\n")
        time.sleep(0.5)
        check("and a paste", "me: a pasted line" in lines(d, r), lines(d, r))
    finally:
        d.stop()


for part in (bridge_desk, api_desk, cli_scramble_desk, router_desk, safe_desk, key_desk, browser_desk, typing_desk):
    if len(sys.argv) < 2 or part.__name__ in sys.argv[1:]:
        part()
shutil.rmtree(FAKE, ignore_errors=True) if not failed else None
print(f"{passed} passed, {failed} failed")
sys.exit(1 if failed else 0)
