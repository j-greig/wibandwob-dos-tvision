#!/usr/bin/env python3
"""Asking the desk in a sentence (docs/ask.md).

usage: python3 tests/resident/test_ask.py [model do box goals]    about 40 s in all

  model   the model in the program and the one in Python give the same programs (needs numpy)
  do      every verb of the language, on a live desk
  box     F9: a request comes first in the list, and Enter does it
  goals   the requests of tools/local_agent/eval and rewordings of them, judged by what is on the desk afterwards

-v prints every goal that was missed. WWDOS_BIN picks the binary, ASK_TEST_NAME the desks' names.
"""
import json
import os
import random
import re
import subprocess
import sys
import tempfile
import time
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
NANO, EVAL = os.path.join(REPO, "tools/local_agent/nano"), os.path.join(REPO, "tools/local_agent/eval")
sys.path[:0] = [HERE, NANO, EVAL]
from checks import run_check  # noqa: E402
from resident_lib import Desk  # noqa: E402

NAME = os.environ.get("ASK_TEST_NAME", "asktest")
LEAST = {"asked": 0.85, "reworded": 0.80}         # of the goals; below this the model has got worse
bad = []


def check(ok, what, more=""):
    if not ok:
        bad.append(what)
    print(("ok    " if ok else "WRONG ") + what + ("" if ok or more == "" else f": {more}"), flush=True)


def jsonl(path):
    with open(path) as f:
        return [json.loads(line) for line in f if line.strip()]


# What people try first. All of these must be right, not most of them.
PLAIN = {
    "open a cube": "open $a cube",
    "open a cube on the left": "open $a cube ; fill $a left",
    "open a cube on the right": "open $a cube ; fill $a right",
    "open the garden on the right": "open $a garden ; fill $a right",
    "open a text editor in the top left corner": "open $a text_editor ; put $a topleft",
    "show me the game of life": "open $a life",
    "make a new editor": "open $a text_editor",
    "write hello in a new editor": 'open $a text_editor ; write $a " hello "',
    'open a text editor titled Plan and write "hello from the page" in it': 'open $a text_editor title " Plan " ; write $a " hello from the page "',
    "open two cubes side by side": "open $a cube ; open $b cube ; layout $a $b",
    "open a cube on the left and a torus on the right": "open $a cube ; open $b torus ; fill $a left ; fill $b right",
    "tile the windows": "tile",
    "close everything": "close [ all ]",
}


def goals():
    by = {g["id"]: g for g in jsonl(f"{EVAL}/goals.jsonl") if g["category"] != "primer"}
    return [("asked", g["goal"], g) for g in by.values()] + [("reworded", p["goal"], by[p["base"]]) for p in jsonl(f"{NANO}/paraphrases.jsonl") if p["base"] in by]


def desk(n, cols=160, rows=50, **env):
    d = Desk(f"{NAME}{n}", cols=cols, rows=rows, env=env)
    d.start()
    return d


def state(d):
    s = json.loads(d.ipc("get_state"))
    wins, big = [], defaultdict(list)
    for a in json.loads(d.ipc("acts", since=0, limit=4000))["acts"]:
        if a["what"].startswith("send_figlet"):
            said = dict(re.findall(r"(\w+)=(\S+)", a["what"]))
            big[a["window"]].append({"text": said.get("text", ""), "font": said.get("font", "")})
    for w in s["windows"]:
        text = ""
        if w["type"] == "text_editor":
            text = "\n".join(json.loads(d.ipc("window_text", id=w["id"])).get("lines", []))
        wins.append({**w, "rect": {k: w[k] for k in "xywh"}, "props": {"content": text, "figlet_history": big[w["id"]]}})
    size = json.loads(d.ipc("get_canvas_size"))
    return {"windows": wins, "canvas": size}


def setup(d, ops):
    """The windows a goal starts from (tools/local_agent/eval/ops.py, over the socket)."""
    ids = {}
    d.ipc("close_all")
    for o in ops:
        k = o["op"]
        if k == "open":
            b = dict(o["body"])
            ids[o["as"]] = json.loads(d.ipc("create_window", **{**b.pop("rect", {}), **b}))["id"]
            if "title" in b and b["type"] != "text_editor":
                d.ipc("window_title", id=ids[o["as"]], title=b["title"])
        elif k == "text":
            d.ipc("send_text", id=ids[o["win"]], content=o["content"], mode=o.get("mode", "append"))
        elif k == "figlet":
            d.ipc("send_figlet", id=ids[o["win"]], text=o["text"], font=o.get("font", "standard"))
        elif k == "move":
            d.ipc("move_window", id=ids[o["win"]], x=o["x"], y=o["y"])
            if "w" in o:
                d.ipc("resize_window", id=ids[o["win"]], width=o["w"], height=o["h"])
        elif k in ("focus", "close"):
            d.ipc(f"{k}_window", id=ids[o["win"]])
        else:
            d.ipc(k)


def model():
    asked = [g for _, g, _ in goals()]
    odd = ["", "?!", "\"", "open", "émigré café ☃ open a cube", "x " * 200, "$a [ ] ;", "put 9999999 at 12"]
    try:
        import gen
        r = random.Random(808)
        asked += [gen.sample(r)[0] for _ in range(300)]
    except ImportError:
        pass
    with tempfile.TemporaryDirectory() as t:
        made, exe = f"{t}/model.cpp", f"{t}/ask_model"
        subprocess.run(["cmake", f"-DIN={NANO}/nano.bin", f"-DOUT={made}", "-DNAME=kNanoModel", "-P", f"{REPO}/app/nano/embed.cmake"], check=True)
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++14", "-O2", "-Wall", "-o", exe, f"{REPO}/tests/nano/ask_model.cpp",
                        f"{REPO}/app/nano/grammar.cpp", f"{REPO}/app/nano/model.cpp", made], check=True)
        run = lambda lines: subprocess.run([exe], input="\n".join(lines) + "\n", capture_output=True, text=True, check=True).stdout.splitlines()
        t0 = time.time()
        said = [x.split("\t", 1)[1] for x in run(asked)]
        each = (time.time() - t0) * 1000 / len(asked)
        check(each < 100, f"a sentence takes {each:.0f} ms")
        check(len(run(odd[1:])) == len(odd) - 1, "nonsense does not upset it")
        wrong = [(q, got) for (q, want), got in zip(PLAIN.items(), run(list(PLAIN))) if got.split("\t")[-1] != want]
        check(not wrong, f"the {len(PLAIN)} things people try first are right", wrong)
        programs = [p for p in said if p]
        check(all(w == "good" for w in run(["=" + p for p in programs])), "every program it writes is one")
        no = ["", "open", "open $b life", "close $a", "open $a hat", "write $a \" x \"", "open $a life ; write $a \" x \"", "fill [ all ] up", "find $a [ all ] ; close $b", "tile tile"]
        check(all(w.startswith("bad") for w in run(["=" + p for p in no])), "and what is not one is refused")
    try:
        from grammar import valid
        from runtime import NanoRuntime
    except ImportError:
        print("skip  no numpy: not compared with the Python one")
        return
    rt = NanoRuntime(f"{NANO}/nano.bin")
    some = list(range(0, len(asked), 3))
    diff = [(asked[i], said[i]) for i in some if rt.program(asked[i]) != said[i]]
    check(len(diff) <= len(some) // 100, f"the same as the Python one, {len(some) - len(diff)} of {len(some)}", diff[:2])
    check(all(not valid(p) for p in programs) and all(valid(p) for p in no), "and the two grammars agree")


def do():
    d = desk("do")
    try:
        def act(program):
            return json.loads(d.ipc("ask_do", program=program))
        by = lambda: {w["title"]: w for w in state(d)["windows"]}
        rect = lambda w: tuple(w["rect"][k] for k in "xywh")
        r = act('open $a text_editor title " Plan " ; open $b text_editor title " Notes " ; write $a " milk / eggs , tea " ; layout $a $b')
        w = by()
        check(r["ok"] and len(r["opened"]) == 2 and rect(w["Plan"]) == (0, 0, 80, 48) and rect(w["Notes"]) == (80, 0, 80, 48), "two windows side by side", w)
        check(w["Plan"]["props"]["content"].split("\n")[:2] == ["milk", "eggs, tea"], "with words in one", w["Plan"]["props"])
        act("copy [ title \" plan \" ] [ title \" notes \" ] ; reverse [ title \" Notes \" ]")
        check(by()["Notes"]["props"]["content"].split("\n")[:2] == ["eggs, tea", "milk"], "copied, and turned round")
        act("fill [ title \" Plan \" ] topright ; size [ title \" Notes \" ] 40 = ; put [ title \" Notes \" ] bottomleft")
        w = by()
        check(rect(w["Plan"]) == (80, 0, 80, 24) and rect(w["Notes"]) == (0, 24, 40, 24), "filled, sized and put", (rect(w["Plan"]), rect(w["Notes"])))
        r = act("undo")
        check(r["ok"], "a step can be taken back", r)
        act("keep [ title \" Plan \" ]")
        check(list(by()) == ["Plan"], "everything closed but one")
        r = act("close [ title \" Nobody \" ] ; focus [ title \" Nobody \" ]")
        check(not r["ok"] and "nobody" in r["stopped"], "what cannot be done says why", r)
        check(len(by()) == 1, "and leaves the rest alone")
        check(d.ipc("ask_do", program="shout $a").find('"ok":false') > 0, "what is not a program is not begun")
        r = act("open $a life ; open $b cube ; open $c torus ; layout in bottom [ type life ] | $b $c")
        s = state(d)["windows"]
        check(r["ok"] and all(x["y"] >= 24 for x in s if x["type"] != "text_editor"), "three in the lower half")
        d.ipc("close_all")
        from grammar import SETS
        missing = [t for t in SETS["types"] if t not in d.ipc("get_window_types")]
        check(not missing, "the desk has every window the language names", missing)
        r = act('picture $a " any " ; picture $b " any "')
        check(r["ok"] and len({x["path"] for x in state(d)["windows"]}) == 2, "two drawings, not the same one", r)
        for p in ('app $a " a timer for tea , 4 minutes "', 'post " hello from the test "', "weather rain", "weather clear", "record start", "record stop", "later tidy 3 0"):
            r = act(p)
            check(r["ok"], f"{r['in_words']}", r)
        check('"hello from the test"' in d.ipc("board_read", last=3), "the post is on the board")
        check("tidy" in d.ipc("night_state") and "03:00" in d.ipc("night_state"), "the job is on the night's list")
        r = act('send " hi " left')
        check(not r["ok"] and r["stopped"], "nobody is on the left, and it says so: " + r.get("stopped", ""))
        check(d.ipc("ask", text="open a cube", may="look desk").startswith("err may"), "a visitor's pass does not reach it")
        check(json.loads(d.ipc("ask_plan", text="open two editors", may="look"))["program"].count("open ") == 2, "but may see what it would do")
        d.ipc("close_all")
        r = json.loads(d.ipc("ask", text="open a cube. then open a torus. then tile the windows"))
        check(r["ok"] and {x["type"] for x in state(d)["windows"]} == {"cube", "torus"}, "one thing after another", r)
        acts = d.ipc("acts", since=0, limit=4000)[-1500:]
        check("cube" in acts or "torus" in acts or "ask" in acts, "and the act log has it", acts[-300:])
    finally:
        d.stop()


def box():
    d = desk("box", 100, 36)
    try:
        d.person_keys("F9")
        d.person_type("open a spinning cube on the left")
        time.sleep(.9)
        text = "\n".join(d.screen())
        check("do" in text and "open a cube" in text, "what it would do comes first, in words", text[:900])
        check(not [w for w in state(d)["windows"] if w["type"] == "cube"], "and has not been done")
        d.person_keys("Enter")
        time.sleep(.6)
        s = state(d)["windows"]
        check([w["type"] for w in s] == ["cube"], "Enter does it and the box goes away", s)
        check(s and s[0]["x"] == 0 and s[0]["w"] == 50, "on the left", s)
        d.person_keys("F9")
        d.person_type("bring Nobody to the front")
        time.sleep(.2)
        d.person_keys("Enter")
        time.sleep(.6)
        text = "\n".join(d.screen())
        check("there is no window called nobody" in text or "Nothing of that" in text or "find" in {w["type"] for w in state(d)["windows"]}, "what cannot be done leaves the box there")
    finally:
        d.stop()


def judge(d, lot, rows, loud):
    for kind, text, g in lot:
        setup(d, g.get("setup", []))
        r = json.loads(d.ipc("ask", text=text)) if text.strip() else {"ok": False}
        ok, why = r["ok"], r.get("stopped", "")
        if ok:
            ok, why = run_check(g["check"], state(d), g["args"])
        rows.append((kind, g["category"], ok))
        if loud and not ok:
            print(f"      {kind} {g['id']}: {text}\n        {r.get('program')}\n        {why}", flush=True)


def goals_part(loud=False):
    lots, rows = goals(), []
    desks = [desk(f"g{i}") for i in range(3)]
    try:
        with ThreadPoolExecutor(len(desks)) as pool:
            list(pool.map(lambda i: judge(desks[i], lots[i::len(desks)], rows, loud), range(len(desks))))
    finally:
        for d in desks:
            d.stop()
    for kind, least in LEAST.items():
        got = [ok for k, _, ok in rows if k == kind]
        by = defaultdict(list)
        for k, c, ok in rows:
            if k == kind:
                by[c].append(ok)
        check(sum(got) >= least * len(got), f"{kind}: {sum(got)} of {len(got)} done right   " + "  ".join(f"{c} {sum(v)}/{len(v)}" for c, v in by.items()))


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if a != "-v"]
    parts = {"model": model, "do": do, "box": box, "goals": lambda: goals_part("-v" in sys.argv)}
    for name in args or parts:
        print(name)
        parts[name]()
    print(f"{len(bad)} wrong" if bad else "all pass")
    sys.exit(bool(bad))
