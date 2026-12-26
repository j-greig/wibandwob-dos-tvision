#!/usr/bin/env python3
"""Write the screens of this folder into the program: python3 app/screens/embed.py [--check] (writes screens.cpp)."""
import pathlib
import sys

here = pathlib.Path(__file__).parent
parts = []
for p in sorted(here.glob("*.app")):
    t = p.read_text().rstrip("\n") + "\n"
    text = "\n".join('     R"~~~(%s)~~~"' % t[i:i + 8000] for i in range(0, len(t), 8000))
    parts.append('    {"%s",\n%s},\n' % (p.stem, text))
out = ('// Written by app/screens/embed.py from the .app files beside it. Do not edit.\n#include "../desk_app.h"\n\nnamespace deskapp {\n'
       'const std::vector<std::pair<const char*, const char*>>& screens() {\n    static const std::vector<std::pair<const char*, const char*>> all = {\n%s    };\n    return all;\n}\n}  // namespace deskapp\n' % "".join(parts))
to = here / "screens.cpp"
if "--check" in sys.argv:
    sys.exit(0 if to.exists() and to.read_text() == out else "app/screens/screens.cpp is old: python3 app/screens/embed.py")
to.write_text(out)
