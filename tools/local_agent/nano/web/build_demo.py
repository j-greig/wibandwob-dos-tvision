"""Build the one-page demo: the WebGL WibWob-DOS desk on the left, a request panel on the right.
The nano model turns each request into a program; demo.js runs it on the desk through Module.wwdosIpcIn.

    python3 build_demo.py [--big <nano-big.bin>] [--out <page.html>]

Needs build-web/wwdos.js from kernel/build-web.sh (built with the page IPC hooks in wwdos_app.cpp) and
fonts.json from make_fonts.py. The page is one file and works offline.
"""
import base64, pathlib, re, subprocess, sys, tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
PANEL_W = 400

PANEL = """
<style>
  #demo { position: absolute; right: 0; top: 0; bottom: 0; width: %dpx; box-sizing: border-box; padding: 14px;
          background: #0000a8; color: #fff; font: 13px Menlo, Consolas, monospace; display: flex; flex-direction: column;
          gap: 10px; border-left: 2px solid #55ffff; }
  #demo h1 { font-size: 15px; margin: 0; color: #ffff55; }
  #demo p { margin: 0; color: #aaa; }
  #demo form { display: flex; gap: 6px; }
  #din { flex: 1; background: #000; color: #55ff55; border: 1px solid #55ffff; font: inherit; padding: 6px; }
  #demo button, #demo select { background: #00a8a8; color: #000; border: 0; font: inherit; padding: 4px 8px; cursor: pointer; }
  #dex { display: flex; flex-direction: column; gap: 4px; }
  #dex button { text-align: left; background: #000080; color: #55ffff; border: 1px solid #0000ff; }
  #dex button:hover { background: #0000ff; }
  #dtabs { display: flex; gap: 4px; }
  #dtabs button { background: #000080; color: #55ffff; }
  #dtabs button.on { background: #00a8a8; color: #000; }
  #dchain { display: flex; flex-direction: column; gap: 6px; }
  #dchain[hidden], #dex[hidden] { display: none; }
  #dchain .row { display: flex; gap: 6px; }
  #dnum { flex: 1; background: #000; color: #55ff55; border: 1px solid #55ffff; font: inherit; padding: 6px; }
  #dlog .blk { color: #ffff55; margin-top: 8px; }
  #dlog { flex: 1; overflow-y: auto; background: #000; padding: 8px; white-space: pre-wrap; word-break: break-word; }
  #dlog .you { color: #fff; margin-top: 8px; }
  #dlog .prog { color: #55ff55; }
  #dlog .err { color: #ff5555; }
</style>
<div id="demo">
  <h1>wib&amp;wob nano desk</h1>
  <p>Type a request. A tiny model in this page writes a program; the program drives the desk on the left.
     No server: the model and the desk both run in your browser.</p>
  <label>model <select id="dmodel"></select></label>
  <form id="dform"><input id="din" autocomplete="off" placeholder="open a cube window on the left"><button id="dgo">go</button></form>
  <div id="dtabs"><button id="tab1" class="on">type</button><button id="tab2">ethereum block</button></div>
  <div id="dex"></div>
  <div id="dchain" hidden>
    <p>Reads an Ethereum block (public node, no key) and turns it into requests: how full the block is,
       the hash, the base fee, the most called method, words people wrote into their transactions.</p>
    <div class="row"><input id="dnum" placeholder="block number (blank = latest)"><button id="dblock">play block</button></div>
    <label><input type="checkbox" id="dfollow"> follow the chain (a new block every 12 s)</label>
  </div>
  <div id="dlog"></div>
</div>
""" % PANEL_W


def art_js() -> str:
    """window.NANO_ART: Wib&Wob primers and jgs pieces with their words (art.py), for `picture`/`primer`."""
    sys.path.insert(0, str(HERE.parent))
    import art
    with tempfile.NamedTemporaryFile("r", suffix=".js") as f:
        art.write_js(pathlib.Path(f.name))
        return pathlib.Path(f.name).read_text()


def main() -> int:
    args = sys.argv[1:]
    big = pathlib.Path(args[args.index("--big") + 1]) if "--big" in args else None
    out = pathlib.Path(args[args.index("--out") + 1]) if "--out" in args else ROOT / "dist-web" / "nano-desk.html"
    shell = (ROOT / "kernel/pages/shell-webgl.html").read_text()
    old = "var w = window.innerWidth, h = window.innerHeight;"
    assert old in shell, "shell-webgl.html measure() changed"
    shell = shell.replace(old, f"var w = window.innerWidth - {PANEL_W}, h = window.innerHeight;")
    # keys typed into the panel belong to the panel, not the desk
    key = "window.addEventListener('keydown', function (e) {"
    assert key in shell
    shell = shell.replace(key, key + "\n    if (e.target && e.target.closest && e.target.closest('#demo')) return;")
    paste = "window.addEventListener('paste', function (e) {"
    assert paste in shell
    shell = shell.replace(paste, paste + "\n    if (e.target && e.target.closest && e.target.closest('#demo')) return;")
    shell = shell.replace("<div id=\"boot\">", PANEL + "<div id=\"boot\">", 1)

    nano = re.sub(r"^export ", "", (HERE / "nano_esm.js").read_text(), flags=re.M)
    models = {"nano": HERE.parent / "nano.bin"}
    if big:
        models["nano-big"] = big
    js_models = "window.WWDEMO_MODELS = {" + ",".join(
        f'"{k}":"{base64.b64encode(p.read_bytes()).decode()}"' for k, p in models.items()) + "};"
    extra = "\n".join([
        "<script>window.WWDEMO_FONTS = " + (HERE / "fonts.json").read_text() + ";</script>",
        "<script>" + js_models + "</script>",
        "<script>\n" + nano + "\n</script>",
        "<script>\n" + art_js() + "\n" + (HERE / "pictures.js").read_text() + "\n</script>",
        "<script>\n" + (HERE / "demo.js").read_text() + "\n" + (HERE / "chain.js").read_text() + "\n</script>",
    ])
    shell = shell.replace("<!--INLINE_APP-->", "<!--INLINE_APP-->\n" + extra)
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as f:
        f.write(shell)
    subprocess.run([sys.executable, str(ROOT / "kernel/tools/bundle.py"), str(ROOT / "build-web/wwdos.js"), str(out),
                    "--shell", f.name], check=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
