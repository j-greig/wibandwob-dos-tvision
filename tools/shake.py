#!/usr/bin/env python3
"""Shake the desk: random commands, keys, clicks and windows, to find what ends it.

    python3 tools/shake.py build              a desk that checks its own memory (about 15 minutes the first time, on 4 cores)
    python3 tools/shake.py run [FIRST LAST]   one shake for each seed, 220 things each; prints only what went wrong
    python3 tools/shake.py less SEED          the fewest lines that still end it, ready to try by hand
    WWDOS_BIN=DESK python3 tests/resident/... any suite on the checking desk

The same seed does the same things. A shake that ends the desk prints where. Nothing it does runs a program, asks a model or
goes to the network, but windows may save into exports/ and workspaces/ (`git status --ignored` shows what).
"""
import json
import os
import random
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "tools"))
WORK = Path(os.environ.get("WWDOS_SHAKE_DIR", "/tmp/wwdos-shake"))
DESK = WORK / "build/app/wwdos"
DESKS_AT_ONCE = 3
THINGS = 220
CLEAR_EVERY, STEP_EVERY = 60, 4

# Left out: what ends the desk on purpose, runs a program, asks a model, waits for a person, or writes where it is told.
NOT = set("""exit quit desk_clock desk_step resident_selftest resident_rehearse resident_menu wibwob_ask open_wibwob scramble_say
    batch night_state residents_sleep open_tui open_browser open_backrooms_tv gap_join save_workspace screenshot export_state
    import_state tool_run inject_command open_micropolis_ascii share_link board_post moan desk_ahead later ahead_turn open_ahead
    person_wait room_wait""".split())
NOT_IN_NAME = ("terminal", "rex", "cast")
NOT_TYPES = ("terminal", "browser", "backrooms", "wibwob", "rex", "doom", "micropolis", "rogue", "game", "test_pattern")
KEYS = """a 1 enter esc tab up down left right home end pgup pgdn del backspace f2 f5 space r s alt+f3 ctrl+c + -""".split()
VALUES = [0, 1, -1, 2, 3, 7, 10, 20, 40, 80, 500, -50, 99999, "", "x", "on", "off", "tea", "é漢字🙂", "a b\nc", 0.5]
BY_WIB = {"wait": 1, "actor": "wib", "source": "resident"}


def desk(seed, name):
    from deskstep import SteppedDesk
    r = random.Random(seed)
    return SteppedDesk(name, cols=r.choice([80, 80, 120, 200, 40]), rows=r.choice([50, 40, 25, 60]), fps=25, seed=seed)


def things(d, seed, n):
    """What a shake does, one at a time: [command, its words]. Send the answer back, for the ids in it."""
    r, ids = random.Random(seed), []
    commands = [c for c in json.loads(d.desk.ipc("get_capabilities"))["commands"]
                if c["name"] not in NOT and not any(x in c["name"] for x in NOT_IN_NAME)]
    movers = [c for c in commands if re.match("move|resize|close_w|focus|window|glide|send|roll|zoom", c["name"])]
    types = [t for t in sorted(set(re.findall(r'"type":"(\w+)"', d.desk.ipc("get_window_types")))) if not any(x in t for x in NOT_TYPES)]
    high = json.loads(d.desk.ipc("get_canvas_size"))["height"]
    for i in range(n):
        q = r.random()
        if q < .15:
            does = ["create_window", dict(type=r.choice(types), x=r.randint(-5, 70), y=r.randint(-2, 40), w=r.randint(1, 90), h=r.randint(1, 45))]
        elif q < .4 and ids:
            does = ["resident_key", dict(id=r.choice(ids), keys=" ".join(r.choices(KEYS, k=3)), **BY_WIB)]
        elif q < .5:
            does = ["resident_mouse", dict(action=r.choice(["click", "double", "scroll", "drag"]), x=r.randint(0, 80), y=r.randint(1, high - 2),
                                           x2=r.randint(0, 80), y2=r.randint(1, high - 2), dy=r.choice([1, -1]), **BY_WIB)]
        else:
            c = r.choice(movers if ids and r.random() < .3 else commands)
            words = sorted(set(re.findall(r"(\w+)=", c["description"])) - {"path", "file", "actor", "source"})
            kv = {k: r.choice(VALUES + ids[-1:]) for k in words if r.random() < .6}
            if ids and ("id" in words or r.random() < .3):
                kv["id"] = r.choice(ids)
            if c["name"].startswith("open_") and r.random() < .7:
                kv.update(x=r.randint(-10, 90), y=r.randint(-5, 50), w=r.randint(1, 100), h=r.randint(1, 50))
            does = [c["name"], kv]
        answer = yield does
        ids = (ids + re.findall(r'"id":"(w\d+)"', answer or ""))[-12:]
        if i % STEP_EVERY == 0:
            yield ["step", {}]
        if i % CLEAR_EVERY == CLEAR_EVERY - 1:
            yield ["close_all", {}]
            ids = []


def do(d, name, kv):
    if name == "step":
        d.step(look=False)
        return ""
    return d.desk.ipc(name, **kv)


def where(name):
    """What the checking desk said as it ended, in one line."""
    for f in sorted(WORK.glob(f"{name}.said.*")):
        said = f.read_text(errors="replace")
        what = re.search(r"Sanitizer: ([\w-]+)", said)
        ours = re.findall(r"#\d+ 0x\w+ in (.+?) " + re.escape(str(REPO)) + r"/(\S+?:\d+)", said)[:4]
        return (what.group(1) if what else "?") + ": " + " < ".join(f"{fn.split('(')[0]} {at}" for fn, at in ours)
    return ""


def shake(seed, n=THINGS):
    name, last, words = f"shake{seed}", None, ""
    for old in WORK.glob(f"{name}.said.*"):
        old.unlink()
    with open(WORK / f"{seed}.jsonl", "w") as log:
        try:
            with desk(seed, name) as d:
                all_of_it, answer = things(d, seed, n), None
                try:
                    while True:
                        last = all_of_it.send(answer)
                        log.write(json.dumps(last) + "\n")
                        log.flush()
                        answer = do(d, *last)
                except StopIteration:
                    d.desk.ipc("get_capabilities")
                except (OSError, RuntimeError, EOFError):
                    words = " ".join(Path(d.desk.log).read_text(errors="replace").split())[-200:]
                    raise
            return None
        except (OSError, RuntimeError, EOFError) as e:
            why = where(name) or words or f"{e!r:.160} (`shake.py build` makes a desk that says where)"
            return f"seed {seed} ended at {json.dumps(last, ensure_ascii=False)}\n    {why}"


def ends(seed, lines, name):
    try:
        with desk(seed, name) as d:
            for line in lines + [["step", {}], ["step", {}]]:
                do(d, *line)
            d.desk.ipc("get_capabilities")
        return False
    except (OSError, RuntimeError, EOFError):
        return True


def less(seed):
    lines = [json.loads(x) for x in open(WORK / f"{seed}.jsonl")]
    if not ends(seed, lines, f"less{seed}"):
        return f"seed {seed}: the same {len(lines)} lines did not end it this time"
    parts, turn = 2, 0
    while len(lines) > 1:
        size = max(1, len(lines) // parts)
        without = [lines[:i] + lines[i + size:] for i in range(0, len(lines), size)]
        with ThreadPoolExecutor(DESKS_AT_ONCE) as pool:
            hits = list(pool.map(lambda a: ends(seed, a[1], f"less{seed}t{turn}n{a[0]}"), enumerate(without)))
        turn += 1
        if any(hits):
            lines, parts = without[hits.index(True)], max(2, parts - 1)
        elif size == 1:
            break
        else:
            parts = min(len(lines), parts * 2)
    return "\n".join(json.dumps(x, ensure_ascii=False) for x in lines)


def build():
    flags = "-fsanitize=address -fno-omit-frame-pointer -O1"
    at = str(DESK.parent.parent)
    subprocess.run(["cmake", "-S", str(REPO), "-B", at, f"-DCMAKE_CXX_FLAGS={flags}", f"-DCMAKE_C_FLAGS={flags}",
                    "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address"]
                   + [f"-DCMAKE_{x}_COMPILER_LAUNCHER=ccache" for x in ("C", "CXX") if shutil.which("ccache")], check=True, stdout=subprocess.DEVNULL)
    subprocess.run(["cmake", "--build", at, "--target", "wwdos", "-j4"], check=True)
    print(f"WWDOS_BIN={DESK}")


def main():
    WORK.mkdir(parents=True, exist_ok=True)
    os.chdir(REPO)
    what, rest = (sys.argv[1:2] or ["help"])[0], sys.argv[2:]
    if what == "build":
        return build()
    if what not in ("run", "less") or (what == "less" and not rest):
        print(__doc__)
        return
    if DESK.exists():
        os.environ.setdefault("WWDOS_BIN", str(DESK))
    os.environ["ASAN_OPTIONS"] = "detect_leaks=0"
    if what == "less":
        print(less(int(rest[0])))
        return
    first, last = (int(rest[0]), int(rest[-1])) if rest else (1, 6)
    seeds, bad = range(first, last + 1), 0
    with ThreadPoolExecutor(DESKS_AT_ONCE) as pool:
        for said in filter(None, pool.map(one, seeds)):
            bad += 1
            print(said)
    print(f"{len(seeds)} shakes, {bad} ended the desk")
    sys.exit(1 if bad else 0)


def one(seed):
    """A shake in a process of its own, as each desk's checker needs its own place to write."""
    env = dict(os.environ, ASAN_OPTIONS=f"detect_leaks=0:log_path={WORK}/shake{seed}.said")
    code = f"import sys; sys.path.insert(0, 'tools'); import shake; print(shake.shake({seed}) or '')"
    return subprocess.run([sys.executable, "-c", code], env=env, capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout.strip()


if __name__ == "__main__":
    main()
