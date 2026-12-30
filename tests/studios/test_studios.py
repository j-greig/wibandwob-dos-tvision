#!/usr/bin/env python3
"""The studios' pictures, frame for frame: a seed somebody wrote down still gives the picture it gave them. No desk. About 6 s.

    python3 tests/studios/test_studios.py            against frames.txt
    python3 tests/studios/test_studios.py --write    after a change that is meant to be seen

frames.txt was made when the drawing moved from Python into the desk, and its runs were the same in both, but for
random seeds 1 and 19, where the Python fell over."""
import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
PRESETS = "game-of-life corners-bleed eno-bloom coral-reef mycelium crystal tidal erosion aurora spiral-life".split()


def runs():
    for land in range(7):
        for mode in range(4):
            yield f"contour 68 21 {land * 10 + mode} {land} 5 0 0 {mode} 0.5"
            yield f"contour 68 21 {land * 10 + mode} {land} 4 1 0 {mode} 0.25"
        yield f"contour 90 20 {land} {land} 6 0 1 0"
    for i, name in enumerate(PRESETS):
        yield f"growth 68 21 {i} {name} 60 0"
        yield f"growth 68 21 {i} {name} 60 0 {HERE}/stamp.txt 9 3 1 {HERE}/stamp.txt 40 8 0"
        yield f"growth 40 17 {i} {name} 40 1 {HERE}/stamp.txt 0 0 0"
    for seed in range(40):
        yield f"growth 68 21 {seed} random 120 0"


def main():
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["c++", "-std=c++14", "-O2", "-o", f"{tmp}/frames", str(HERE / "frames.cpp"), str(ROOT / "app/contour_drawing.cpp"),
                        str(ROOT / "app/growth_drawing.cpp")], check=True)
        now = {}
        for run in runs():
            out = subprocess.run([f"{tmp}/frames", *run.split()], capture_output=True, check=True).stdout
            now[run.replace(f"{HERE}/", "")] = f"{out.count(bytes([0x1E]))} {hashlib.sha256(out).hexdigest()[:16]}"
        small = [f"contour 5 5 1 {land} 5 {grow} {tri} {mode}" for land in range(7) for grow in (0, 1) for tri in (0, 1) for mode in range(4)]
        small += [f"growth 5 5 {seed} {name} 30 0" for seed in range(3) for name in PRESETS + ["random"]]
        fell = [run for run in small if subprocess.run([f"{tmp}/frames", *run.split()], capture_output=True).returncode]
    kept = HERE / "frames.txt"
    if "--write" in sys.argv:
        kept.write_text("".join(f"{run} = {got}\n" for run, got in now.items()))
    was = dict(line.split(" = ") for line in kept.read_text().splitlines())
    other = [run for run in now if now[run] != was.get(run)]
    print(f"{len(now) - len(other)} of {len(now)} pictures are as they were; {len(fell)} of {len(small)} tiny windows fell over")
    for run in other + fell:
        print("  not so:", run)
    sys.exit(bool(other or fell))


if __name__ == "__main__":
    main()
