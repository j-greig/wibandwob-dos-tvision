#!/usr/bin/env python3
"""Write rooms.txt and beings.txt into the program: python3 app/removals/embed.py (writes rooms.cpp)."""
import pathlib
here = pathlib.Path(__file__).parent
def lit(p):
    t = (here / p).read_text()
    return "\n".join('    R"~~~(%s)~~~"' % t[i:i + 8000] for i in range(0, len(t), 8000))
(here / "rooms.cpp").write_text("// Written by app/removals/embed.py from rooms.txt. Do not edit.\nnamespace removals {\nextern const char* const kRoomsText;\nconst char* const kRoomsText =\n%s;\n}\n" % lit("rooms.txt"))
