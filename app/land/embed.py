#!/usr/bin/env python3
"""Puts stuff.txt, letters.txt, pieces/*.piece, cards/*.card and worlds/*.land into the program: python3 app/land/embed.py (writes texts.cpp)."""
import pathlib
here = pathlib.Path(__file__).parent
def lit(text):
    return "\n".join('    R"~~~(%s)~~~"' % text[i:i + 8000] for i in range(0, len(text), 8000))
def files(pattern):
    return "\n".join("\n".join(l.rstrip() for l in p.read_text().splitlines()) for p in sorted(here.glob(pattern))) + "\n"
out = "// Written by app/land/embed.py. Do not edit.\n#include <string>\n#include <utility>\n#include <vector>\nnamespace land {\n"
for name, pattern in (("kStuffText", "stuff.txt"), ("kLettersText", "letters.txt"), ("kPiecesText", "pieces/*.piece"), ("kCardsText", "cards/*.card")):
    out += "extern const char* const %s;\nconst char* const %s =\n%s;\n" % (name, name, lit(files(pattern)))
worlds = "".join('    {"%s",\n%s},\n' % (p.stem, lit(p.read_text())) for p in sorted(here.glob("worlds/*.land")))
out += "const std::vector<std::pair<std::string, std::string>>& worlds() {\n    static const std::vector<std::pair<std::string, std::string>> all = {\n" + worlds + "    };\n    return all;\n}\n"
(here / "texts.cpp").write_text(out + "}\n")
