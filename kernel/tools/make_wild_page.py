#!/usr/bin/env python3
"""The wild as a page to open on a phone (docs/wild.md): kernel/pages/wild-page.html in front of the built desktop.

usage: make_wild_page.py [dist-web/wwdos-webgl.html] [dist-web/wild.html]      run kernel/build-web.sh first
"""
import pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]


def main() -> int:
    if "-h" in sys.argv[1:] or "--help" in sys.argv[1:]:
        print(__doc__)
        return 0
    src = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "dist-web/wwdos-webgl.html"
    out = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "dist-web/wild.html"
    front = (ROOT / "kernel/pages/wild-page.html").read_text().split("\n", 1)[1]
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
