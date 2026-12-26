# /// script
# requires-python = ">=3.10"
# dependencies = ["playwright==1.49.1"]
# ///
"""Wib and Wob's voices in the browser build (docs/voices.md).

usage: uv run tests/web/speak.py [PAGE.html]     (default: dist-web/wwdos.html)
Uses the installed Google Chrome; SPEAK_BROWSER names another Chromium to run. Headless, and nothing leaves the
machine: the page's call to Base is answered here from voice/wibwob-voice.bin (node tools/voice/fetch_voice.mjs),
wrapped as the token page is. Needs the page (kernel/build-web.sh) and that file. About 15 s.

Checks: the page asks nobody for the voice until somebody speaks; a wrong voice is refused; before a click the words
wait; after it Wib and Wob are heard, one after the other, on the page's audio; a page with the voice built in
(WWDOS_VOICE_FILE) is told apart and must make no request at all.
"""
import base64, json, os, pathlib, sys, time
from playwright.sync_api import sync_playwright

ROOT = pathlib.Path(__file__).resolve().parents[2]
VOICE = ROOT / "voice" / "wibwob-voice.bin"
passed = failed = 0


def check(cond, msg):
    global passed, failed
    print(("  PASS: " if cond else "  FAIL: ") + msg)
    passed, failed = passed + bool(cond), failed + (not cond)


def wait(fn, timeout=15.0):
    end = time.time() + timeout
    while True:
        v = fn()
        if v or time.time() > end:
            return v
        time.sleep(0.05)


def token(packed: bytes) -> str:
    """The voice as eth_call tokenURI(1) answers it."""
    b64 = lambda b: base64.b64encode(b).decode()
    page = f'<script>const B64="{b64(packed)}";</script>'.encode()
    uri = b"data:application/json;base64," + b64(json.dumps({"animation_url": "data:text/html;base64," + b64(page)}).encode()).encode()
    return "0x" + (32).to_bytes(32, "big").hex() + len(uri).to_bytes(32, "big").hex() + uri.hex()


def main():
    path = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / "dist-web" / "wwdos.html").resolve()
    good = VOICE.read_bytes()
    asked, answer = [], {"voice": good[:-1] + b"\0"}
    with sync_playwright() as p:
        exe = os.environ.get("SPEAK_BROWSER")
        browser = p.chromium.launch(headless=True, **({"executable_path": exe} if exe else {"channel": "chrome"}))
        page = browser.new_page(viewport={"width": 1400, "height": 900})
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))

        def route(r):
            if r.request.url == path.as_uri():
                r.continue_()
            else:
                asked.append(r.request.url)
                r.fulfill(status=200, headers={"access-control-allow-origin": "*", "access-control-allow-headers": "*"},
                          content_type="application/json", body=json.dumps({"jsonrpc": "2.0", "id": 1, "result": token(answer["voice"])}))
        page.route("**/*", route)
        page.goto(path.as_uri())
        wait(lambda: page.evaluate("() => !!(window.wwdosModule && window.wwdosModule.wwAudio)"))
        page.evaluate("""() => { const M = window.wwdosModule; window.got = [];
            M.wwdosCommands = M.wwdosCommands || []; M.wwdosAnswer = (n, t) => window.got.push(t); }""")

        def send(name, **kv):
            n = page.evaluate("([n, k]) => { const c = window.got.length; window.wwdosModule.wwdosCommands.push([n, k]); return c; }", [name, kv])
            return wait(lambda: page.evaluate("n => window.got[n]", n), 5)

        def state():
            return json.loads(send("say", action="state"))

        s = state()
        check(s["engine"] == "small" and not asked, f"the small voice, and nobody asked for it yet: {asked}")
        window = json.loads(send("open_door", x="70", y="10"))["id"]
        send("say", text="Hello.")
        embedded = page.evaluate("() => window.wwdosModule.wwVoice.from") == "page"
        if not embedded:
            t = wait(lambda: (lambda v: v if v["trouble"] else None)(state()))
            check(t and "not the one we know" in t["trouble"] and not t["talking"], f"a wrong voice is refused: {t and t['trouble']}")
            answer["voice"] = good
            page.evaluate("() => { window.wwdosModule.wwVoice.at = 0; }")   # as if ten seconds had gone by
        send("say", action="stop")
        send("say", text="Wib: Hello from inside a web page.\nWob: So this is what a tab sounds like.", id=window)
        s = wait(lambda: (lambda v: v if "click" in v["waiting_for"] else None)(state()))
        time.sleep(0.5)
        check(s and s["waiting"] == 2 and state()["said"] == 0, f"before a gesture it waits for {s and s['waiting_for']}")
        page.mouse.click(700, 890)
        s = wait(lambda: (lambda v: v if v.get("now") else None)(state()))
        check(s and s["now"]["who"] == "wib", f"a click, and Wib speaks: {s and s.get('now')}")
        time.sleep(0.6)
        a = page.evaluate("() => ({state: wwdosModule.wwAudio.ctx.state, peak: wwdosModule.wwAudio.peak})")
        check(a["state"] == "running" and a["peak"] > 0.1, f"it reaches the page's audio: {a}")
        if os.environ.get("SPEAK_SHOT"):
            page.screenshot(path=os.environ["SPEAK_SHOT"])
        s = wait(lambda: (lambda v: v if not v["talking"] else None)(state()))
        h = [x for x in json.loads(send("hear", seconds="30", of="voice"))["heard"]]
        check(s and [x["who"] for x in h] == ["wib", "wob"] and h[1]["at_ms"] >= h[0]["at_ms"] + h[0]["dur_ms"] and all(x["dur_ms"] > 1000 for x in h),
              f"then Wob, after Wib: {[(x['who'], x['dur_ms']) for x in h]}")
        send("synth", action="open")
        r = send("synth", action="sing", words="ma ri a", notes="C-4 E-4 G-4", who="wob")
        check('"ok":true' in (r or ""), "it sings on the synth")
        check(not asked if embedded else len(asked) >= 2 and all(u.startswith("https://") for u in asked),
              "the voice is in the page and nothing was asked for" if embedded else f"read from Base: {sorted(set(asked))}")
        check(not errors, f"no page errors {errors}")
        browser.close()
    print(f"\n{passed} passed, {failed} failed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
