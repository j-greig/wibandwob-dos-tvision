# /// script
# requires-python = ">=3.10"
# dependencies = ["playwright>=1.55"]
# ///
"""Exercise a standalone machine with the network disabled. Requires Chrome."""
import argparse
import json
from pathlib import Path
import time
from urllib.parse import quote

from playwright.sync_api import sync_playwright


def command(page, name, **args):
    fields = [f"{k}={quote(str(v), safe='')}" for k, v in args.items()]
    reply = page.evaluate("line => window.wwdos(line)", " ".join(["cmd:" + name, *fields]))
    if reply.startswith("err"):
        raise RuntimeError(f"{name}: {reply}")
    return reply


def exercise(page, output):
    page.wait_for_function("window.wwdosReady && window.bootMs", timeout=15000)
    page.wait_for_function("term.buffer.active.getLine(0)?.translateToString(true).includes('File')")
    assert page.evaluate('document.fonts.check(\'16px "WibWob Cell"\')')
    size = json.loads(command(page, "get_canvas_size"))
    scene = page.evaluate("window.wwdosScene")
    state = json.loads(command(page, "get_state"))
    if scene:
        assert state["windows"]
        for win in state["windows"]:
            assert win["type"] == "frame_player"
            assert 0 <= win["x"] <= size["width"] - win["w"]
            assert 0 <= win["y"] <= size["height"] - 1 - win["h"]
        page.wait_for_function("() => new Promise(resolve => term.write('', () => resolve(true)))")
        if output:
            page.screenshot(path=output)
    command(page, "open_primer", path="/wwdos/modules/example-primers/primers/wibwob-faces.txt",
            title="Symbients", x=1, y=1, w=34, h=20)
    page.wait_for_function("""() => Array.from({length: term.rows}, (_, i) =>
        term.buffer.active.getLine(i)?.translateToString()).join('').includes('THE SYMBIENTS')""")
    tid = json.loads(command(page, "open_terminal", title="Guest", x=2, y=2, w=40, h=12))["id"]
    command(page, "terminal_write", window_id=tid, text="uname -m\n")
    deadline = time.monotonic() + 6
    while "aarch64" not in command(page, "terminal_read", window_id=tid):
        if time.monotonic() > deadline:
            raise TimeoutError("No aarch64 shell in the desktop")
        page.wait_for_timeout(100)
    return dict(canvas=size, scene=scene, firstOutputMs=page.evaluate("window.bootMs"), pty="aarch64")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("html", type=Path, nargs="?", default=Path(__file__).resolve().parents[1] /
                        "build-unkernel/wwdos.html")
    parser.add_argument("--png", type=Path)
    args = parser.parse_args()
    requests, errors = [], []
    with sync_playwright() as pw:
        browser = pw.chromium.launch(channel="chrome")
        page = browser.new_page(viewport={"width": 960, "height": 576}, offline=True)
        page.on("pageerror", lambda error: errors.append(str(error)))
        page.on("request", lambda r: requests.append(r.url[:120]) if r.url.startswith(("http:", "https:")) else None)
        page.goto(args.html.resolve().as_uri())
        report = [exercise(page, args.png)]
        page.set_viewport_size({"width": 368, "height": 480})
        page.reload()
        report.append(exercise(page, args.png.with_suffix(".phone.png") if args.png else None))
        browser.close()
    assert not errors and not requests, (errors, requests)
    print(json.dumps({"bytes": args.html.stat().st_size, "boots": report, "network": requests}))


if __name__ == "__main__":
    main()
