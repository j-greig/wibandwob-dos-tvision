#!/usr/bin/env python3
"""tools/moans.py without a desk: a film asks for something in the same list as the moans, and nothing private is in how it reads in public. 1 s."""
import os
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
faults = 0


def ok(what, good):
    global faults
    faults += not good
    print(("ok    " if good else "FAULT ") + what)


with tempfile.TemporaryDirectory() as kit:
    env = {**os.environ, "WWDOS_KIT_HOME": kit, "HOME": kit, "WWDOS_HOME": kit}

    def tool(*args, code=None):
        r = subprocess.run([sys.executable, str(ROOT / "tools/moans.py"), *args], env=env, capture_output=True, text=True)
        return (r.returncode, r.stdout + r.stderr) if code else r.stdout + r.stderr

    ok("nobody moans at first", tool() == "nobody moans\n")
    tool("--say", "the door is too small", "--about", "castle_door")
    for _ in range(2):
        tool("--ask", "words along a path in 3D", "--about", "land", "--by-hand", "a small engine", "--where", "secret/place.py")
    out = tool()
    ok("one list, the most frequent first", out.startswith("- 2 x land, asked: words along a path in 3D\n") and "said: the door is too small" in out)
    ok("with what was made by hand, and where", "by hand: a small engine" in out and "where: secret/place.py" in out)
    pub = tool("--in-public", "words along a path in 3D")
    ok("in public: the need, what was made, how often", all(w in pub for w in ("(land): words along", "a small engine", "Asked 2 times", "Not sent")))
    ok("in public: not where", "secret" not in pub)
    ok("a moan is not a request", tool("--in-public", "the door is too small", code=True)[0] == 1)
    for bad in ("see ~/films/x/", "like g3.py does", "as in wibandwob-something", "ask @somebody", "call `draw`", "src/land/engine"):
        tool("--ask", bad)
        ok(f"not for everybody: {bad}", tool("--in-public", bad, code=True)[0] == 1)
    tool("--ask", "a day/night switch, 16 colours, and a slower camera", "--by-hand", "engine.cpp")
    ok("nor by hand", tool("--in-public", "a day/night switch, 16 colours, and a slower camera", code=True)[0] == 1)
    tool("--ask", "a day/night switch")
    ok("ordinary words pass", "day/night" in tool("--in-public", "a day/night switch") and "holds" not in tool("--in-public", "a day/night switch"))
    subprocess.run([sys.executable, "-c", "import moans; moans.ask('rain that falls on a hat', 'land')"], env={**env, "PYTHONPATH": str(ROOT / "tools")}, check=True)
    ok("from Python", "asked: rain that falls on a hat" in tool())
    import time
    time.sleep(1)
    tool("--mended", "words along a path in 3D", "--how", "thread")
    ok("the first words are enough when one fits", tool("--mended", "the door") == "" and "the door" not in tool())
    ok("not when several do", "several" in tool("--mended", "a day"))
    ok("mended", "asked: words along" not in tool() and "mended: thread" in tool("--news"))
print(f"\n{faults} faults")
sys.exit(bool(faults))
