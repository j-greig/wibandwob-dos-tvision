"""Assemble the Cabinet page: uv run --with pyfiglet tools/local_agent/nano/web/build_cabinet.py OUT_DIR [MODEL]

OUT_DIR gets index.html (cabinet.html), cabinet.js, panel.js, panel.css, the model (nano.js, weights.js), the public art catalogue (art.js:
Wib&Wob app primers and Joan G. Stark's pieces, no house larder primers), live.js and the newest recorded blocks
(rich.js), and fonts.js with the cabinet's figlet fonts. Open OUT_DIR/index.html over http, or publish OUT_DIR.

--evv=DIR copies DIR/evv.wasm and writes DIR/evv.js + evvworker-tail.js as evvworker.js (an OpenEVV WebAssembly build, see
evvvoice.js) into OUT_DIR/evv/.
That build carries IBM's language data: ship it with the page, never commit it. --headers writes a Cloudflare
Pages _headers file that makes the page cross-origin isolated, which a threaded build needs.
"""
from __future__ import annotations

import base64
import json
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FONTS = ["standard", "small", "isometric1", "isometric2", "isometric3", "isometric4", "larry3d", "3d_diagonal",
         "univers", "colossal", "impossible", "poison", "3-d", "henry_3d", "epic", "georgia11", "nancyj", "starwars"]


def fonts_js() -> str:
    from pyfiglet import FigletFont
    out = {}
    for f in FONTS:
        ff = FigletFont(f)
        out[f] = {"h": ff.height, "c": {chr(c): [r.replace(ff.hardBlank, " ") for r in ff.chars[c]]
                                        for c in range(32, 127) if c in ff.chars}}
    return "window.FIGFONTS = " + json.dumps(out, separators=(",", ":")) + ";\n"


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    out = Path(args[0]); out.mkdir(parents=True, exist_ok=True)
    model = Path(args[1]) if len(args) > 1 else HERE.parent / "nano.bin"
    shutil.copy(HERE / "cabinet.html", out / "index.html")
    for f in ["cabinet.js", "wall.js", "panel.js", "panel.css", "nano.js", "live.js", "evvvoice.js", "life.js", "playcore.js", "playcore-LICENSE.txt"]:
        shutil.copy(HERE / f, out / f)
    head, data = (HERE / "rich.js").read_text().split("window.RICH = ", 1)
    (out / "rich.js").write_text(head + "window.RICH = " + json.dumps(json.loads(data.strip().rstrip(";"))[-6:],
                                                                        separators=(",", ":")) + ";\n")
    (out / "weights.js").write_text("window.NANO_B64 = '" + base64.b64encode(model.read_bytes()).decode() + "';\n")
    (out / "fonts.js").write_text(fonts_js())
    evv = next((a.split("=", 1)[1] for a in sys.argv[1:] if a.startswith("--evv=")), None)
    if evv:
        (out / "evv").mkdir(exist_ok=True)
        shutil.copy(Path(evv) / "evv.wasm", out / "evv" / "evv.wasm")
        (out / "evv" / "evvworker.js").write_text((Path(evv) / "evv.js").read_text() + "\n" + (HERE / "evvworker-tail.js").read_text())
    if "--headers" in sys.argv:
        (out / "_headers").write_text("/*\n  Cross-Origin-Opener-Policy: same-origin\n  Cross-Origin-Embedder-Policy: require-corp\n")
    sys.path.insert(0, str(HERE.parent))
    import art
    art.LARDER = Path("/nonexistent")   # public set only: app primers + jgs
    art.write_js(out / "art.js")
    print("\n".join(f"{p.name} {p.stat().st_size}" for p in sorted(out.iterdir())))


if __name__ == "__main__":
    main()
