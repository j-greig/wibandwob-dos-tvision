# /// script
# requires-python = ">=3.10"
# dependencies = ["playwright==1.49.1"]
# ///
"""Load the demo page headless (installed Chrome), type requests into its panel, print the panel log, screenshot.

    uv run try_demo.py [--page dist-web/nano-desk.html] [--model 1] [--shot out.png] "request" ["request" ...]
"""
import pathlib, sys
from playwright.sync_api import sync_playwright

ROOT = pathlib.Path(__file__).resolve().parents[4]
args = sys.argv[1:]
def opt(name, default):
    if name in args:
        i = args.index(name); v = args[i + 1]; del args[i:i + 2]; return v
    return default
page_path = pathlib.Path(opt("--page", str(ROOT / "dist-web/nano-desk.html"))).resolve()
model = opt("--model", "")
shot = opt("--shot", "/tmp/nano-desk.png")

with sync_playwright() as p:
    b = p.chromium.launch(channel="chrome")
    pg = b.new_page(viewport={"width": 1500, "height": 820})
    pg.on("pageerror", lambda e: print("PAGEERROR", e))
    pg.on("console", lambda m: m.type == "error" and print("CONSOLE", m.text))
    pg.goto(page_path.as_uri())
    pg.wait_for_function("() => window.wwdosTerm && window.wwdosTerm.buffer.active.getLine(0).translateToString().length > 0",
                         timeout=30000)
    pg.wait_for_timeout(1500)
    if model:
        pg.select_option("#dmodel", index=int(model))
    for r in args:
        if r.startswith("block:"):   # block:<number|latest> plays an Ethereum block in the block tab
            pg.click("#tab2"); n = r[6:]
            pg.fill("#dnum", "" if n == "latest" else n); pg.click("#dblock")
            pg.wait_for_function("() => [...document.querySelectorAll('#dlog .blk')].length > 0", timeout=30000)
            pg.wait_for_timeout(1000)
            pg.wait_for_function("() => !document.getElementById('dgo').disabled", timeout=60000)
            pg.wait_for_timeout(1500)
            continue
        pg.fill("#din", r)
        pg.click("#dgo")
        pg.wait_for_function("() => !document.getElementById('dgo').disabled", timeout=60000)
        pg.wait_for_timeout(500)
    print(pg.eval_on_selector("#dlog", "d => d.innerText"))
    pg.screenshot(path=shot)
    b.close()
