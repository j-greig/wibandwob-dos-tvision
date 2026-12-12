# /// script
# requires-python = ">=3.11"
# dependencies = ["httpx"]
# ///
"""Hand-written programs for the eval goals: the target the nano model should produce, and proof that the
program language and executor can pass every goal. Primer goals are left out (the art is private).

    uv run tools/local_agent/nano/gold.py [--api http://127.0.0.1:8191] [--only hard-]
"""
from __future__ import annotations

GOLD = {
    "open-01": "open $a text_editor",
    "open-02": "open $a life",
    "open-03": "open $a cube",
    "open-04": "open $a orbit",
    "open-05": "open $a gradient",
    "open-06": "open $a test_pattern",
    "open-07": "open $a verse",
    "open-08": "open $a paint",
    "open-09": "open $a text_editor ; open $b text_editor",
    "open-10": 'open $a text_editor title " Notes "',
    "open-11": 'open $a text_editor title " Petri " ; open $b life',
    "open-12": "open $a gradient ; open $b cube",
    "open-13": "open $a text_editor ; size $a 50 15 ; move $a 10 5",
    "open-14": "open $a text_editor ; open $b life ; open $c orbit",
    "text-01": 'open $a text_editor ; write $a " hello "',
    "text-02": 'open $a text_editor ; write $a " soft rain on the roof / the gutters sing quietly / morning drinks it all "',
    "text-03": 'open $a text_editor ; write $a " milk / eggs / bread "',
    "text-04": 'open $a text_editor title " Todo " ; write $a " buy stamps "',
    "text-05": 'open $a text_editor ; write $a " 1 / 2 / 3 / 4 / 5 "',
    "text-06": 'open $a text_editor ; write $a " The quick brown fox jumps over the lazy dog . "',
    "text-07": 'open $a text_editor ; write $a " the moon is a coin / spent on the night "',
    "text-08": 'open $a text_editor ; write $a " Wib / Wob "',
    "text-09": 'replace [ type text_editor ] " fresh "',
    "text-10": 'write [ type text_editor ] " / second line "',
    "text-11": 'open $a text_editor title " Week " ; write $a " Monday / Tuesday / Wednesday / Thursday / Friday "',
    "text-12": 'open $a text_editor title " Left " ; open $b text_editor title " Right " ; write $a " alpha " ; write $b " beta "',
    "figlet-01": 'open $a text_editor ; figlet $a " HELLO " standard',
    "figlet-02": 'open $a text_editor ; figlet $a " WIB " standard',
    "figlet-03": 'open $a text_editor ; figlet $a " WOB " slant',
    "figlet-04": 'open $a text_editor ; figlet $a " DOS " standard',
    "figlet-05": 'open $a text_editor ; figlet $a " Hi " standard',
    "figlet-06": 'open $a text_editor ; figlet $a " RAIN " small',
    "figlet-07": 'open $a text_editor title " Banner " ; figlet $a " WELCOME " standard',
    "figlet-08": 'open $a text_editor ; figlet $a " GO " standard ; write $a " / ready when you are "',
    "figlet-09": 'figlet [ type text_editor ] " HI " standard',
    "layout-01": "open $a text_editor ; open $b text_editor ; layout $a $b",
    "layout-02": "open $a text_editor ; open $b text_editor ; open $c text_editor ; layout $a $b $c",
    "layout-03": "open $a text_editor ; open $b text_editor ; open $c text_editor ; open $d text_editor ; layout $a $b $c $d",
    "layout-04": "open $a life ; open $b cube ; open $c orbit ; layout $a $b $c",
    "layout-05": "open $a gradient ; open $b gradient ; open $c gradient ; layout $a | $b | $c",
    "layout-06": "open $a text_editor ; open $b life ; layout $a | $b",
    "layout-07": "open $a test_pattern ; open $b test_pattern ; open $c test_pattern ; open $d test_pattern ; layout $a $b | $c $d",
    "layout-08": "open $a gradient ; open $b gradient ; open $c gradient ; open $d gradient ; open $e gradient ; open $f gradient ; layout $a $b $c | $d $e $f",
    "layout-09": "open $a text_editor ; open $b life ; fill $a left ; fill $b right",
    "layout-10": "open $a cube ; open $b orbit ; fill $a right ; fill $b left",
    "layout-11": "open $a paint ; open $b text_editor ; fill $a top ; fill $b bottom",
    "layout-12": "open $a verse ; open $b gradient ; size $a 30 10 ; size $b 30 10 ; put $a topleft ; put $b bottomright",
    "layout-13": "open $a text_editor ; open $b text_editor ; tile",
    "layout-14": "open $a life ; open $b life ; open $c life ; cascade",
    "layout-15": "open $a text_editor ; open $b life ; open $c cube ; open $d orbit ; tile",
    "layout-16": "layout [ all ]",
    "layout-17": 'fill [ title " Notes " ] left ; fill [ title " Clock " ] right',
    "resize-01": "open $a text_editor ; size $a 30 10",
    "resize-02": "size [ only ] 60 20",
    "resize-03": "move [ only ] 100 20",
    "resize-04": "size [ only ] 160 = ; move [ only ] 0 =",
    "resize-05": "open $a life ; size $a 20 8 ; put $a center",
    "resize-06": "open $a cube ; fill $a full",
    "resize-07": 'size [ title " Notes " ] 25 =',
    "resize-08": "put [ only ] bottomright",
    "focus-01": "focus [ type life ]",
    "focus-02": 'focus [ title " First " ]',
    "focus-03": "find $a [ type text_editor ] ; open $b cube ; focus $a",
    "multi-01": 'open $a text_editor ; figlet $a " WELCOME " standard ; open $b life ; fill $a left ; fill $b right',
    "multi-02": 'open $a text_editor title " Plan " ; write $a " one / two " ; open $b cube ; layout $a $b',
    "multi-03": "open $a life ; open $b cube ; open $c orbit ; open $d gradient ; layout $a $b | $c $d",
    "multi-04": 'open $a text_editor title " Left " ; open $b text_editor title " Right " ; layout $a $b ; write $a " L " ; write $b " R "',
    "multi-05": 'open $a text_editor ; figlet $a " DOS " standard ; open $b gradient ; fill $a top ; fill $b bottom',
    "multi-06": 'open $a text_editor title " A " ; open $b text_editor title " B " ; open $c text_editor title " C " ; layout $a $b $c ; write $a " A " ; write $b " B " ; write $c " C "',
    "multi-07": 'open $a life ; open $b text_editor ; write $b " alive " ; focus $a',
    "multi-08": 'open $a text_editor ; figlet $a " NEW " standard ; open $b text_editor ; write $b " opening soon " ; layout $a $b',
    "multi-09": 'open $a paint ; open $b text_editor title " Caption " ; write $b " my drawing " ; layout $a | $b',
    "multi-10": 'open $a text_editor ; open $b text_editor ; write $a " one " ; write $b " two " ; close $a',
    "multi-11": "open $a cube ; open $b orbit ; open $c life ; tile ; close $b",
    "multi-12": 'open $a text_editor ; open $b text_editor ; open $c text_editor ; open $d text_editor ; layout $a $b | $c $d ; write $a " 1 " ; write $b " 2 " ; write $c " 3 " ; write $d " 4 "',
    "multi-13": 'open $a text_editor title " Colors " ; write $a " red / green / blue " ; open $b gradient ; layout $a | $b',
    "cleanup-01": "close [ all ]",
    "cleanup-02": "close [ all ]",
    "cleanup-03": 'keep [ title " Keep " ]',
    "cleanup-04": "close [ type cube ]",
    "cleanup-05": 'close [ title " Old " ]',
    "cleanup-06": "close [ type text_editor ]",
    "cleanup-07": "close [ front ]",
    "cleanup-08": "close [ all ] ; open $a life",
    "cleanup-09": "close [ type text_editor ] ; tile",
    "cleanup-10": "close [ type text_editor ]",
    "cleanup-11": "close [ narrower 40 ]",
    "hard-01": "close [ type cube ] ; layout [ all ]",
    "hard-02": 'open $a text_editor title " Plan " ; write $a " 1 . wake / 2 . code / 3 . sleep " ; open $b life ; open $c cube ; layout $a $b | $c',
    "hard-03": 'replace [ title " Draft " ] " the cat sat on the mat "',
    "hard-04": "open $a gradient ; open $b gradient ; open $c gradient ; open $d gradient ; layout $a $b | $c $d",
    "hard-05": 'layout [ title " One " ] [ title " Two " ] [ title " Three " ]',
    "hard-06": 'open $a text_editor title " Sign " ; figlet $a " HELLO " slant ; open $b verse ; layout $a $b',
    "hard-07": 'keep [ title " Keep " ] ; fill [ title " Keep " ] left',
    "hard-08": 'open $a text_editor title " Ant " ; open $b text_editor title " Bee " ; open $c text_editor title " Cat " ; open $d text_editor title " Index " ; write $d " Ant / Bee / Cat " ; layout $a $b | $c $d',
    "hard-09": 'move [ title " Notes " ] 0 0',
    "hard-10": 'focus [ title " Back " ] ; write [ title " Back " ] " done "',
    "hard-11": "open $a life ; open $b life ; open $c life ; layout in right $a | $b | $c",
    "hard-12": 'open $a text_editor title " Clock " ; open $b life ; open $c life ; layout $a | $b $c',
    "hard-13": "layout [ all ]",
    "hard-14": 'open $a text_editor title " Snow " ; write $a " snow on the sill / snow in the street / quiet everywhere " ; open $b gradient ; layout $b | $a',
    "hard-15": 'reverse [ title " Fruit " ]',
    "hard-16": "open $a text_editor ; size $a 40 10 ; put $a bottomright",
    "hard-17": 'layout [ title " Red " ] [ title " Green " ] [ title " Blue " ]',
    "hard-18": 'open $a text_editor title " Left " ; figlet $a " WIB " standard ; open $b text_editor title " Right " ; figlet $b " WOB " standard ; layout $a $b',
    "hard-19": 'copy [ title " Source " ] [ title " Copy " ]',
    "hard-20": "open $a orbit ; open $b cube ; fill $a left ; fill $b right",
}


def main() -> int:
    import argparse
    import json
    import sys
    from pathlib import Path

    import httpx
    here = Path(__file__).resolve().parent
    sys.path[:0] = [str(here), str(here.parent / "eval")]
    from checks import run_check
    from dsl import run_program
    from ops import run_ops

    ap = argparse.ArgumentParser()
    ap.add_argument("--api", default="http://127.0.0.1:8191")
    ap.add_argument("--only", default="")
    a = ap.parse_args()
    api = httpx.Client(base_url=a.api, timeout=30)
    goals = [json.loads(l) for l in (here.parent / "eval/goals.jsonl").read_text().splitlines() if l.strip()]
    bad = n = 0
    for g in goals:
        prog = GOLD.get(g["id"])
        if prog is None or (a.only and not g["id"].startswith(tuple(a.only.split(",")))):
            continue
        n += 1
        api.post("/windows/close_all", json={})
        run_ops(api, g.get("setup", []))
        ok, why = run_program(api, prog)
        if ok:
            ok, why = run_check(g["check"], api.get("/state").json(), g["args"])
        if not ok:
            bad += 1
            print(f"FAIL {g['id']}: {why}\n     {g['goal']}\n     {prog}")
    api.post("/windows/close_all", json={})
    print(f"{n - bad}/{n} gold programs pass")
    return 1 if bad else 0


if __name__ == "__main__":
    raise SystemExit(main())
