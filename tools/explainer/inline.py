#!/usr/bin/env python3
"""Make an explainer page one file: every local picture becomes a data: URL, so the page can be sent or published alone.

    python3 tools/explainer/inline.py docs/explainers/nano/index.html [OUT.html]

OUT defaults to <name>.single.html beside the page. Remote pictures and missing files are left as they are.
"""
import base64, mimetypes, pathlib, re, sys

page = pathlib.Path(sys.argv[1]).resolve()
out = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else page.with_name(page.stem + ".single.html")
html = page.read_text(encoding="utf-8")

def data(m):
    src = m.group(2)
    f = (page.parent / src).resolve()
    if re.match(r"^(https?:|data:)", src) or not f.is_file():
        return m.group(0)
    mime = mimetypes.guess_type(f.name)[0] or "application/octet-stream"
    return f'{m.group(1)}data:{mime};base64,{base64.b64encode(f.read_bytes()).decode()}{m.group(3)}'

html = re.sub(r'(<img[^>]*\ssrc=")([^"]+)(")', data, html)
out.write_text(html, encoding="utf-8")
print(f"{out} ({out.stat().st_size // 1024} kB)")
