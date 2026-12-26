#!/usr/bin/env python3
"""The desk's sheets of "One cat" against the page's own, cell by cell (docs/house.md). The page is not in this repo.

usage: python3 tests/gap/one_cat.py PAGE.html      a few seconds
"""
import os
import random
import subprocess
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def main(page):
    dice, asks = random.Random(12), []
    for n in range(12):
        states = ["c0", "c1", "c2", "c3", *(f"w{i}" for i in range(16)), *(f"x{i}" for i in range(3, 12))] if n == 0 else ["c", "w", "x"] * 8
        for k in states:
            asks.append((n, k, dice.choice([0, 1, 18, 90, 365, 699, 700, 1460]), dice.randrange(2), dice.randrange(-1, 13), dice.choice([0, 1, 7, 1000, 123456])))
    said = "\n".join(" ".join(map(str, a)) for a in asks) + "\n"
    tool = [f"{REPO}/tools/gap/one_cat.mjs", page]
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(["node", *tool, f"{d}/houses.txt"], check=True)
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++14", "-O2", "-Wall", "-o", f"{d}/sheet", f"{REPO}/tests/gap/one_cat_sheet.cpp", f"{REPO}/app/one_cat.cpp"], check=True)
        theirs = subprocess.run(["node", *tool, "--draw"], input=said, capture_output=True, text=True, check=True).stdout.split("\n")
        ours = subprocess.run([f"{d}/sheet", f"{d}/houses.txt"], input=said, capture_output=True, text=True, check=True).stdout.split("\n")
    rows = (len(ours) - 1) // len(asks)
    cells = exact = off = plain = 0
    worst = (0, ())
    for i, a in enumerate(asks):
        bad = 0
        for p, q in zip(theirs[i * rows:(i + 1) * rows], ours[i * rows:(i + 1) * rows]):
            (pt, pi), (qt, qi) = p.split("\t"), q.split("\t")
            cells += len(pi)
            bad += sum(1 for x in range(len(pi)) if (pt[x], pi[x]) != (qt[x], qi[x]) and not pt[x] == qt[x] == " ")
        exact += bad == 0
        off += bad
        plain += bad > 0 and not a[3]
        worst = max(worst, (bad, a))
    # A gift is laid by rules that look at what is already there, a hair included; the desk lays it as it falls with no hairs.
    ok = len(theirs) == len(ours) and not plain and off < cells / 1000
    print(f"{'ok   ' if ok else 'WRONG'} {len(asks)} sheets, {exact} the same in every cell, {plain} without a gift that are not; {off} of {cells} cells differ, {worst[0]} in the worst {worst[1]}")
    return not ok


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
