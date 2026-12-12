"""Held-out picture and primer requests: does the model write the right picture/primer statements?

    uv run --with numpy --with torch tools/local_agent/nano/pictures_eval.py --model tools/local_agent/nano/nano.bin [-v]

Each case lists the art statements the program must hold, as (op, subject) pairs in any order; subject "any"
means a random piece. Subjects match on the singular stem ("owls" == "owl"). `extra` names other ops that must
appear (an ordinary window request mixed in). Phrasings here are written by hand and are not templates in gen.py.
"""
import argparse
import re
import sys
from collections import Counter
from pathlib import Path

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE))

P, R = "picture", "primer"
CASES = [
    ("show me five owls", [(P, "owl")] * 5, []),
    ("a frog and a skull", [(P, "frog"), (P, "skull")], []),
    ("open the floppy disk primer", [(R, "floppy disk")], []),
    ("can I see a cat", [(P, "cat")], []),
    ("draw me a lighthouse", [(P, "lighthouse")], []),
    ("three dragons please", [(P, "dragon")] * 3, []),
    ("put a rabbit and a teapot on the desk", [(P, "rabbit"), (P, "teapot")], []),
    ("I'd like to see some ascii art of a ship", [(P, "ship")], []),
    ("give me two random primers", [(R, "any")] * 2, []),
    ("four random pictures", [(P, "any")] * 4, []),
    ("show a horse, a cow and a pig", [(P, "horse"), (P, "cow"), (P, "pig")], []),
    ("open a picture of the moon", [(P, "moon")], []),
    ("ascii art of a bicycle", [(P, "bicycle")], []),
    ("open two butterfly primers", [(R, "butterfly")] * 2, []),
    ("make a collage of six pictures", [(P, "any")] * 6, []),
    ("draw a tree", [(P, "tree")], []),
    ("show me a robot", [(P, "robot")], []),
    ("a dog picture", [(P, "dog")], []),
    ("pictures of a fish and a bird", [(P, "fish"), (P, "bird")], []),
    ("open three primers", [(R, "any")] * 3, []),
    ("I want to see an elephant", [(P, "elephant")], []),
    ("show two castles", [(P, "castle")] * 2, []),
    ("an owl drawing", [(P, "owl")], []),
    ("draw a flower and a sun", [(P, "flower"), (P, "sun")], []),
    ("open five different primers", [(R, "any")] * 5, []),
    ("show a skull and open a text editor", [(P, "skull")], ["open"]),
    ("draw a cat then tile the windows", [(P, "cat")], ["tile"]),
    ("open a text editor and show me a frog", [(P, "frog")], ["open"]),
    ("three owls and close everything else", [(P, "owl")] * 3, []),
    ("show a mushroom", [(P, "mushroom")], []),
    ("open a clock window", [], ["open"]),
    ("open a text editor called Notes", [], ["open"]),
    ("tile the windows", [], ["tile"]),
    ("close all windows", [], ["close"]),
    ("open two text editors", [], ["open"]),
]


def stem(s: str) -> str:
    s = s.strip().lower()
    return s[:-1] if s.endswith("s") and not s.endswith("ss") and len(s) > 3 else s


def art_of(prog: str):
    got = Counter()
    for m in re.finditer(r'\b(picture|primer) \$\w+ " ([^"]*) "', prog):
        got[(m.group(1), stem(m.group(2)))] += 1
    return got


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", required=True)
    ap.add_argument("-v", action="store_true")
    a = ap.parse_args()
    from runtime import NanoRuntime
    rt = NanoRuntime(a.model)
    art_ok = mixed_ok = n_art = n_plain = plain_ok = 0
    for goal, want, extra in CASES:
        prog = rt.program(goal)
        got = art_of(prog)
        ops = set(re.findall(r"^\s*(\w+)", prog, re.M))
        ok = got == Counter((op, stem(x)) for op, x in want) and all(e in ops for e in extra)
        if want:
            n_art += 1; art_ok += ok
        else:
            n_plain += 1; plain_ok += ok
        if a.v and not ok:
            print(f"FAIL {goal!r}\n     {prog}")
    total = art_ok + plain_ok
    print(f"pictures: {art_ok}/{n_art} = {100 * art_ok // n_art}%  plain windows {plain_ok}/{n_plain}  "
          f"all {total}/{len(CASES)}  ({Path(a.model).stat().st_size // 1024} KB)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
