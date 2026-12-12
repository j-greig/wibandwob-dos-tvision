"""Assemble the browser demo into one folder: python3 tools/local_agent/nano/web/build.py OUT_DIR [MODEL] [--canvas] [--public] [--blocks=N]

OUT_DIR gets index.html, the scripts, weights.js (the model, base64), fonts.js (figlet fonts from pyfiglet, if
installed or on PYTHONPATH) and film.html: a copy of tfilm/base/film.html (the on-chain film engine) with an
empty desk and the postMessage bridge. Open OUT_DIR/index.html over http (python3 -m http.server).
With --canvas there is no film.html: screen.js draws a stand-in desk from the same commands (a page that
cannot ship the engine).
For the claude.ai artifact "WibWob-DOS nano": uv run --with pyfiglet build.py --public --canvas OUT_DIR (no film.html
there; without pyfiglet fonts.js is empty and big letters fall back to plain text).
"""
from __future__ import annotations

import base64
import json
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[3]

WELCOME = """ type a request in the box below:
   open a cube window and a life window side by side
   write HELLO in big letters in a text editor

 or press Block to turn an Ethereum block into a desk.
"""


def fonts_js() -> str:
    try:
        from pyfiglet import FigletFont
    except ImportError:
        return "window.FIGFONTS = null;\n"
    names = ["standard", "slant", "small", "big", "banner", "block", "bubble", "digital", "lean", "mini", "script",
             "shadow", "smslant", "doom", "larry3d", "starwars"]
    out = {}
    for f in names:
        ff = FigletFont(f)
        out[f] = {"h": ff.height, "c": {chr(c): [r.replace(ff.hardBlank, " ") for r in ff.chars[c]]
                                        for c in range(32, 127) if c in ff.chars}}
    return "window.FIGFONTS = " + json.dumps(out, separators=(",", ":")) + ";\n"


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    canvas = "--canvas" in sys.argv
    out = Path(args[0]); out.mkdir(parents=True, exist_ok=True)
    model = Path(args[1]) if len(args) > 1 else HERE.parent / "nano.bin"
    (out / "config.js").write_text(f"window.NANO_ENGINE = '{'canvas' if canvas else 'film'}';\n")
    for f in ["index.html", "nano.js", "desk.js", "screen.js", "blocks.js", "lenses.js", "pictures.js", "live.js", "timeline.js", "evvvoice.js", "voice.js"]:
        shutil.copy(HERE / f, out / f)
    # --evv=DIR: OpenEVV's threaded build (evv.js, evv.wasm) for the voices, served as evv/; it needs the page
    # cross-origin isolated, which --headers asks of Cloudflare Pages. Without them the browser's own voices speak.
    evv = next((a.split("=", 1)[1] for a in sys.argv[1:] if a.startswith("--evv=")), None)
    if evv:
        (out / "evv").mkdir(exist_ok=True)
        shutil.copy(Path(evv) / "evv.wasm", out / "evv" / "evv.wasm")
        (out / "evv" / "evvworker.js").write_text((Path(evv) / "evv.js").read_text() + "\n" + (HERE / "evvworker-tail.js").read_text())
    if "--headers" in sys.argv:
        (out / "_headers").write_text("/*\n  Cross-Origin-Opener-Policy: same-origin\n  Cross-Origin-Embedder-Policy: require-corp\n")
    rich = (HERE / "rich.js").read_text()
    keep = next((int(a.split("=")[1]) for a in sys.argv if a.startswith("--blocks=")), 0)
    if keep:   # only the newest N recorded blocks: Follow replays them when it cannot reach the node
        head, data = rich.split("window.RICH = ", 1)
        rich = head + "window.RICH = " + json.dumps(json.loads(data.strip().rstrip(";"))[-keep:], separators=(",", ":")) + ";\n"
    (out / "rich.js").write_text(rich)
    (out / "weights.js").write_text("window.NANO_B64 = '" + base64.b64encode(model.read_bytes()).decode() + "';\n")
    (out / "fonts.js").write_text(fonts_js())
    sys.path.insert(0, str(HERE.parent))
    import art  # Wib&Wob primers + jgs pieces for `picture`/`primer`
    if "--public" in sys.argv:   # leave out the house larder primers (internal); app primers + jgs only
        art.LARDER = Path("/nonexistent")
    art.write_js(out / "art.js")
    if canvas:
        (out / "film.html").unlink(missing_ok=True)
        print("\n".join(f"{p.name} {p.stat().st_size}" for p in sorted(out.iterdir())))
        return
    film = (REPO / "tfilm/base/film.html").read_text()
    scene = {"files": {"hello.txt": WELCOME}, "scene": "2 1 62 10 /boot/hello.txt|welcome\n"}
    head = "<script>window.wwdosScene = " + json.dumps(scene) + ";</script>\n"
    i = film.index("<canvas")
    film = film[:i] + head + film[i:]
    j = film.rindex("</body>") if "</body>" in film else len(film)
    film = film[:j] + "<script>\n" + (HERE / "bridge.js").read_text() + "</script>\n" + film[j:]
    (out / "film.html").write_text(film)
    print("\n".join(f"{p.name} {p.stat().st_size}" for p in sorted(out.iterdir())))


if __name__ == "__main__":
    main()
