#!/usr/bin/env python3
"""A page to open on a phone: kernel/pages/<name>-page.html in front of the built desktop.

usage: make_page.py wild|when|sun|carry|dive|still|downstairs [dist-web/wwdos-webgl.html] [dist-web/<name>.html]      run kernel/build-web.sh first
"""
import pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]


def main() -> int:
    if len(sys.argv) < 2 or sys.argv[1] in ("-h", "--help"):
        print(__doc__)
        return 0
    name = sys.argv.pop(1)
    src = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "dist-web/wwdos-webgl.html"
    out = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / f"dist-web/{name}.html"
    front = (ROOT / f"kernel/pages/{name}-page.html").read_text().split("\n", 1)[1]
    title, style, body = re.match(r"(.*?)(<style>.*?</style>\n)(.*)", front, re.S).groups()
    page = src.read_text()
    old = "<title>WIBWOB-DOS</title>\n"
    if old not in page or "</style>\n" not in page:
        print(f"{src}: not the page kernel/build-web.sh makes", file=sys.stderr)
        return 1
    page = page.replace(old, title, 1).replace("</style>\n", "</style>\n" + style + body, 1)
    out.write_text(page)
    print(f"{out}: {out.stat().st_size:,} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
