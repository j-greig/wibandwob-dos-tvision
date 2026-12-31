#!/usr/bin/env python3
"""The TR-808, the TB-303 and the MS-20 on one clock, played by command and by MIDI (docs/band.md)."""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from deskstep import SteppedDesk  # noqa: E402

FAILS = []
BEAT = 60000 / 122


def check(ok, what):
    print(("PASS " if ok else "FAIL ") + what)
    if not ok:
        FAILS.append(what)


def desk(name):
    return SteppedDesk(name, cols=82, rows=80, env={"WWDOS_MIDI": "null"})


def go(d, frames):
    for _ in range(frames):
        d.step(look=False)


def notes(d, channel, note=None):
    """When each note on a channel left, on the one clock."""
    head = f"{0x90 | (channel - 1):02X} "
    return [m["ms"] for m in d.do("midi", action="log", n=1024)["log"]
            if m["dir"] == "out" and m["hex"].startswith(head) and not m["hex"].endswith(" 00")
            and (note is None or m["hex"].split()[1] == f"{note:02X}")]


def off_grid(d, start, channel):
    """The furthest a channel's notes are from the sixteenths counted from start."""
    six = BEAT / 4
    at = notes(d, channel)
    return max(abs((t - start + six / 2) % six - six / 2) for t in at) if at else 999


def on_the_bar(d):
    d.do("open_tr808", x=0, y=0); d.do("open_tb303", x=0, y=25); d.do("open_ms20", x=0, y=50)
    d.do("tr808", action="load_preset", preset="house")
    d.do("ms20", action="patch", patch="mice")
    d.do("tb303", action="pattern", pattern="C . . . . . . . . . . . . . . .")
    d.do("tr808", action="play", actor="wib")
    go(d, 9)
    check(d.do("tb303", action="play", actor="wob")["transport"] == "waiting for the bar", "a bass line started inside a bar waits for the next")
    go(d, 11)
    d.do("ms20", action="play", actor="scramble")
    go(d, 150)
    b = d.do("band")
    check([(p["plays"], p["who"], p["waiting"]) for p in b["players"]] ==
          [("tr808", "wib", False), ("tb303", "wob", False), ("ms20", "scramble", False)], "the band says who plays what")
    start = notes(d, 10)[0]
    bass = notes(d, 2)
    check(bass and abs((bass[0] - start) - 4 * BEAT) < 1, f"it came in one bar after the drums ({(bass[0] - start) / BEAT:.3f} beats)")
    go(d, 25 * 300)
    worst = [off_grid(d, start, c) for c in (10, 2, 3)]
    check(max(worst) < 2, f"after five minutes all three are within {max(worst):.2f} ms of the drums' first beat")
    bar = 4 * BEAT
    late = [abs((t - start + bar / 2) % bar - bar / 2) for t in notes(d, 2)]
    check(late and max(late) < 2, "and the bass is still on the first beat of the bar")


def drums_leave(d):
    d.do("tr808", action="stop")
    go(d, 60)
    b = d.do("band")
    check(b["running"] and [p["plays"] for p in b["players"]] == ["tb303", "ms20"], "the others go on when the drums stop")
    d.do("band", action="tempo", bpm=100)
    check(d.do("tr808", action="state")["tempo"] == 100 and d.do("tb303", action="state")["tempo"] == 100, "one tempo for all")
    d.do("tr808", action="play")
    check(d.do("tr808", action="state")["transport"] != "playing", "the drums wait for the bar too")
    go(d, 80)
    check(d.do("tr808", action="state")["transport"] == "playing", "and come in on it")
    d.do("band", action="stop")
    go(d, 2)
    check(not d.do("band")["running"], "band stop stops everyone")


def by_midi(d):
    knob = lambda machine, k: d.do(machine, action="state")["knobs"][k]
    d.do("midi", action="in", data="B1 4A 7F")
    d.do("midi", action="in", data="B1 47 00")
    check(knob("tb303", "cutoff") == 100 and knob("tb303", "resonance") == 0, "controllers 74 and 71 on channel 2 turn the 303's cutoff and resonance")
    d.do("tb303", action="set", cutoff=50)
    log = d.do("midi", action="log", n=20)["log"]
    check(any(m["dir"] == "out" and m["hex"].startswith("B1 4A") for m in log), "a knob turned here goes out as its controller")
    for machine in ("tb303", "ms20"):
        m = d.do(machine, action="midi_map")
        knobs = set(d.do(machine, action="state")["knobs"])
        check(knobs <= set(m["cc"]), f"every knob of the {machine} has a controller {sorted(knobs - set(m['cc']))}")
    d.do("midi", action="in", data="92 30 64")
    go(d, 8)
    heard = d.do("hear", seconds=1)
    d.do("midi", action="in", data="82 30 00")
    check('"ms20"' in json.dumps(heard), "a key on channel 3 plays the MS-20, and it is heard")
    d.do("midi", action="in", data="FA")
    go(d, 3)
    check(d.do("band")["running"], "MIDI start starts the band")
    d.do("midi", action="in", data="FC")
    go(d, 3)
    check(not d.do("band")["running"], "MIDI stop stops it")


def by_themselves(d):
    d.do("close_all")
    d.do("band", action="jam", tempo=240, seed=3)
    go(d, 25 * 2)
    seen, heads = set(), set()
    for _ in range(60):
        go(d, 12)
        b = d.do("band")
        seen.add(b["jam"]["part"])
        heads |= {(p["plays"], p["who"]) for p in b["players"]}
    check(len(seen) == 8, f"the tune goes through its eight parts ({len(seen)})")
    check(heads == {("tr808", "wib"), ("tb303", "wob"), ("ms20", "scramble")}, "each plays its own machine")
    d.do("tb303", action="set", cutoff=99, actor="visitor")
    go(d, 25 * 5)
    b = d.do("band")
    check(b["jam"]["taken"] == {"tb303": "visitor"} and d.do("tb303", action="state")["knobs"]["cutoff"] == 99, "a machine somebody touches is theirs")
    go(d, 25 * 10)
    check(d.do("band")["jam"]["taken"] == {}, "left alone, its player comes back")
    d.do("band", action="stop")
    go(d, 50)
    b = d.do("band")
    check(not b["running"] and b["jam"] is None, "and band stop ends it")


def every_sound(d):
    d.do("close_all")
    d.do("open_ms20", x=0, y=0)
    for p in d.do("ms20", action="patches")["patches"]:
        name = p["name"] if isinstance(p, dict) else p
        d.do("ms20", action="patch", patch=name)
        s = d.do("ms20", action="note", note="C", ms=300)
        check(s["ok"] and s["patch"] == name, f"patch: {name}")
        go(d, 6)
    try:
        d.do("ms20", action="patch", cables="nothing>lpf")
        refused = False
    except RuntimeError as e:
        refused = "is not a cable" in str(e)
    check(refused, "a cable from a socket it has not got is refused")


with desk("band") as d:
    on_the_bar(d)
    drums_leave(d)
    by_midi(d)
    by_themselves(d)
    every_sound(d)
print(f"{len(FAILS)} failed")
sys.exit(bool(FAILS))
