#!/usr/bin/env python3
"""The page for a television: python3 kernel/tools/make_telly.py [build-web/wwdos.js] [dist-web/telly.html]

Run kernel/build-web.sh first. One file with the desk, its letters and its sound in it; it opens with no network (docs/removals.md).
"""
import pathlib, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
PAGES = ROOT / "kernel/pages"


def main() -> int:
    if sys.argv[1:2] in (["-h"], ["--help"]):
        print(__doc__)
        return 0
    app = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build-web/wwdos.js"
    out = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "dist-web/telly.html"
    script = lambda p: "<script>\n" + p.read_text().replace("</script", "<\\/script") + "\n</script>"
    page = (PAGES / "shell-telly.html").read_text().split("\n", 1)[1]
    page = page.replace("<!--INLINE_FONTS-->", (PAGES / "telly-fonts.css").read_text())
    page = page.replace("<!--INLINE_SOUND-->", script(PAGES / "telly-sound.js")).replace("<!--INLINE_APP-->", script(app))
    out.write_text('<!doctype html>\n<html lang="en">\n' + page + "\n</html>\n")
    print(f"{out}: {out.stat().st_size:,} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
