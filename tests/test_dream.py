"""Dream colours (docs/dream.md): the words stay, they can be read, only the sixteen colours show, and off puts the desk back.

    python3 tests/test_dream.py        # a few seconds; needs build/app/wwdos and tmux
"""
import json
import os
import re
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
from rexdesk import Desk  # noqa: E402

# The sixteen as tmux hands them back, each the nearest of its 256.
NEAREST = (16, 19, 34, 37, 124, 127, 130, 248, 240, 63, 83, 87, 203, 207, 227, 231)
WORDS = "the harbour is the wrong way round today"


def rgb(n):
    if n >= 232:
        return (8 + 10 * (n - 232),) * 3
    n -= 16
    return tuple(0 if v == 0 else 55 + 40 * v for v in (n // 36, n // 6 % 6, n % 6))


def light(n):
    c = rgb(n)
    return sum(k * ((v / 255) ** 2.2) for k, v in zip((.2126, .7152, .0722), c)) + .05


def cells(vt):
    """(letter, ink, paper) for every letter, row by row."""
    out, ink, paper = [], None, None
    for row in vt.split("\n"):
        line = []
        for codes, letter in re.findall(r"\x1b\[([\d;]*)m|([^\x1b])", row):
            if letter:
                line.append((letter, ink, paper))
            for which, n in re.findall(r"([34]8);5;(\d+)", codes):
                ink, paper = (int(n), paper) if which == "38" else (ink, int(n))
        out.append(line)
    return out


def desk_rows(text):        # without the menu bar, whose face blinks
    return text.split("\n")[1:]


def starts():
    """A person's own desk starts in a dream and remembers being turned off; a desk with a folder given to it does not start in one."""
    bad = []
    with tempfile.TemporaryDirectory() as own:
        for env, wanted, then in (({}, "dream", "off"), ({}, "monochrome", "on"), ({}, "dream", ""), ({"WWDOS_THEME": "ega"}, "ega", ""),
                                  ({"WWDOS_HOME": own + "/given"}, "monochrome", "")):
            with Desk(f"dreamown{os.getpid()}", cols=80, rows=25, backend="tmux", env={"HOME": own, "WWDOS_HOME": "", **env}) as d:
                got = json.loads(d.ipc("get_state"))["theme_variant"]
                if got != wanted:
                    bad.append(f"a desk started with {env or 'nothing'} is {got}, not {wanted}")
                if then:
                    d.ipc("dream", action=then)
    return bad


def main():
    bad = []
    with Desk(f"dreamtest{os.getpid()}", cols=100, rows=40, backend="tmux") as d:
        for i, (x, y) in enumerate(((3, 2), (40, 12), (12, 22))):
            d.ipc("create_window", type="text_editor", x=x, y=y, w=48, h=14)
            d.ipc("send_text", id=f"w{i + 1}", content="\n".join([WORDS] * 6))
        time.sleep(.5)
        before, read = d.capture("vt"), 0
        for night in "pamp gake tripod ribs pudding wobble kettle orchard clerk lagoon ledger office asleep limes shelves upside cards alert shift kiosk mine".split():
            for seed in (1, 2, 3):
                d.ipc("dream", action="on", night=night, seed=seed, drift=0, loose=100)
                time.sleep(.25)
                seen = cells(d.capture("vt"))
                text = "\n".join("".join(c[0] for c in row) for row in seen)
                if text.count(WORDS) < 6:
                    bad.append(f"{night} {seed}: words are gone")
                for row in seen[1:39]:                 # not the menu bar or the status line
                    for letter, ink, paper in row:
                        if ink not in NEAREST or paper not in NEAREST:
                            bad.append(f"{night} {seed}: a colour outside the sixteen {ink} {paper}")
                        if letter.isalpha():
                            read += 1
                            a, b = sorted((light(ink), light(paper)))
                            if b / a < 2.2:
                                bad.append(f"{night} {seed}: {letter!r} cannot be read, {ink} on {paper}")
        # One's own colours: the bare desk is under the marks asked for, and what is wrong is said.
        d.ipc("dream", ground="14", pieces="9,9,7", bars="4", marks="14:5:■,9:8:■", drift=0)
        time.sleep(.3)
        got = json.loads(d.ipc("dream", action="state"))
        marks = sum(cell == ("■", NEAREST[5], NEAREST[14]) for row in cells(d.capture("vt"))[1:39] for cell in row)
        if got["night"] != "mine" or marks < 300:
            bad.append(f"own colours: night {got['night']}, {marks} purple marks on yellow")
        for wrong in ({"ground": "octarine"}, {"pieces": ""}, {"marks": "14:5"}, {"marks": "14:5:ab"}):
            if not d.ipc("dream", **wrong).startswith("err"):
                bad.append(f"no word about {wrong}")
        for _ in range(12):
            if json.loads(d.ipc("dream", action="another"))["night"] == "mine":
                bad.append("one's own colours came up unasked")
        if read < 10000:
            bad.append(f"only {read} letters were looked at")
        d.ipc("dream", action="off")
        time.sleep(.5)
        if desk_rows(d.capture("vt")) != desk_rows(before):
            bad.append("off does not put the desk back")
    bad += starts()
    for line in sorted(set(bad))[:20]:
        print("FAIL", line)
    print("ok" if not bad else f"{len(set(bad))} faults")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
