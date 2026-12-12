# /// script
# requires-python = ">=3.10"
# dependencies = ["fonttools==4.62.1"]
# ///
"""uv run unkernel/make_font.py — turn the desktop's bitmap atlas into a terminal font."""
import base64
import json
from pathlib import Path
import re
import unicodedata

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import newTable
from fontTools.ttLib.tables.ttProgram import Program

HERE = Path(__file__).resolve().parent
COPYRIGHT = ("Copyright © 1998-2025 Roman Czyborra, Paul Hardy, Qianqian Fang, Andrew Miller, "
             "Johnnie Weaver, David Corbett, Nils Moskopp, Rebecca Bettencourt, Ho-Seok Ee, et al.")


def build():
    source = (HERE.parent / "kernel/pages/atlas.js").read_text()
    atlas = json.loads(re.sub(r'(\w+):', r'"\1":', source.split("window.WWDOS_ATLAS=")[1].strip().rstrip(";")))
    bits = base64.b64decode(atlas["bits"])
    # Rex frame marks added after the desktop atlas. Source: Unifont
    # 16.0.04, font/plane00/unifont-base.hex (same license as the atlas).
    for cp, bitmap in {
        0x2016: "00000014141414141414141414141400",
        0x2713: "00000000010102024444282810100000",
        0x2717: "00000000212214140808141422224040",
    }.items():
        if cp not in atlas["cps"]:
            atlas["cps"].append(cp)
            atlas["idx"].append(len(bits) // 16)
            atlas["wide"].append(0)
            bits += bytes.fromhex(bitmap)
    cmap = {cp: f"uni{cp:04X}" for cp in atlas["cps"]}
    glyphs = {".notdef": TTGlyphPen(None).glyph()}
    metrics = {".notdef": (512, 0)}
    for cp, idx, wide in zip(atlas["cps"], atlas["idx"], atlas["wide"], strict=True):
        # The source has a few 16-pixel symbols (e.g. ⚆) in single terminal cells.
        # Fit their ink to the advance before they can overwrite a neighbour.
        advance = 1024 if unicodedata.east_asian_width(chr(cp)) in "WF" else 512
        scale = advance // (16 if wide else 8)
        pen = TTGlyphPen(None)
        left = advance
        for row in range(16):
            pixels = "".join(f"{bits[16 * (idx + half) + row]:08b}" for half in range(1 + wide))
            for run in re.finditer("1+", pixels):
                x, end = run.start() * scale, run.end() * scale
                left = min(left, x)
                y = (13 - row) * 64
                pen.moveTo((x, y))
                pen.lineTo((end, y))
                pen.lineTo((end, y - 64))
                pen.lineTo((x, y - 64))
                pen.closePath()
        glyphs[cmap[cp]] = pen.glyph()
        metrics[cmap[cp]] = (advance, left if left < advance else 0)

    fb = FontBuilder(1024, isTTF=True)
    fb.setupGlyphOrder(list(glyphs))
    fb.setupCharacterMap(cmap)
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics(metrics)
    fb.setupHorizontalHeader(ascent=832, descent=-192)
    fb.setupOS2(sTypoAscender=832, sTypoDescender=-192, usWinAscent=832, usWinDescent=192)
    fb.setupNameTable(dict(familyName="WibWob Cell", styleName="Regular", fullName="WibWob Cell",
                           psName="WibWobCell", copyright=COPYRIGHT,
                           licenseDescription="Derived from GNU Unifont 16.0.04 under SIL OFL 1.1.",
                           licenseInfoURL="https://openfontlicense.org/"))
    fb.setupPost()
    # With no hint program FreeType auto-hints a solid block to 17 pixels.
    # An explicit no-op preserves the exact pixel grid.
    program = newTable("fpgm")
    program.program = Program()
    program.program.fromAssembly(["PUSHB[ ] 1", "POP[ ]"])
    fb.font["fpgm"] = program
    fb.font["head"].created = fb.font["head"].modified = 3800000000
    fb.save(HERE / "web/cell.ttf")


if __name__ == "__main__":
    build()
