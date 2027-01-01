#!/usr/bin/env python3
"""Desk apps (docs/desk-apps.md): the language, an app from a sentence, what an app may do, and what it keeps.

    WWDOS_BIN=build/app/wwdos python3 tests/resident/test_desk_app.py [language window screens sentences may mind desk]

Starts its own desktops (tmux -L deskapptest, or DESKAPP_TEST_NAME). About 35 s, no model.
"""
import json
import os
import shutil
import subprocess
import sys
import time

from resident_lib import Desk, NO_LLM, Results, run_suite, wait

NAME = os.environ.get("DESKAPP_TEST_NAME", "deskapptest")
R = Results()


def fresh(**env):
    d = Desk(NAME, cols=120, rows=40, env={**NO_LLM, **env})
    shutil.rmtree(d.home, ignore_errors=True)
    return d


def with_desk(f, **env):
    def run():
        d = fresh(**env).start()
        try:
            f(d)
            R.check(d.alive(), "the desk is still running")
        finally:
            d.stop()
    return run


def put(d, body, name="t", **kv):
    r = d.ipc("app_write", called=name, text=f"app {name}\n{body}\n", **kv)
    return r


def language(d):
    def value(expr):
        put(d, f"list l = \"b\", \"a\", \"3\"\nlist none\nlet x = 7\nlet s = \"tea\"\ntext {{{expr}}}", "sum")
        r = d.j("open_app", called="sum")
        time.sleep(0.12)                                   # an open window takes the new text on the next tick
        return d.text(r["id"])[0]
    for expr, want in (("1 + 2 * 3", "7"), ("(1 + 2) * 3", "9"), ("7 / 2", "3.5"), ("1 / 0", "0"), ("-x + 10", "3"), ("-7 % 3", "2"), ("s + x", "tea7"),
                       ("\"2\" + 2", "4"), ("x > 3 and not (x == 8)", "1"), ("if(x > 9, \"big\", \"small\")", "small"), ("count(l)", "3"), ("item(l, 2)", "a"),
                       ("item(l, 9)", ""), ("last(l)", "3"), ("sum(l)", "3"), ("mmss(3725)", "1:02:05"), ("mmss(65)", "1:05"), ("money(2 / 3)", "0.67"),
                       ("upper(s)", "TEA"), ("fold(\"one two three\", 7, 2)", "three"), ("fold(\"one\", 7, 2)", ""), ("has(s, \"EA\")", "1"), ("repeat(\"*\", 3)", "***"), ("round(2.345, 1)", "2.3"), ("random(4, 4)", "4"), ("l", "3"),
                       ("replace(\"the goat, goat\", \"goat\", \"cow\")", "the cow, cow"), ("join(l)", "b a 3"), ("join(l, \"+\")", "b+a+3"), ("mmss(65, 2)", "01:05")):
        got = value(expr)
        R.check(got == want, f"{expr} is {want}" + ("" if got == want else f", not {got!r}"))
    for body, words in (("", "nothing in the window"), ("fly me", "line 2: an app has no \"fly\""), ("text {nobody}", "nothing is called nobody"), ("text {1 +}", "missing at the end"),
                        ("text {(1}", "bracket is not closed"), ("text hi\nbutton Go : nobody = 1", "line 3: nothing is called nobody"), ("button Go", "what it does"),
                        ("let x = 1\nlet x = 2\ntext hi", "there already"), ("show nobody", "no list nobody"), ("art\n  o", "says end"), ("text {fly(1)}", "no fly()"),
                        ("text " + "{" + "(" * 60 + "1" + ")" * 60 + "}", "too many brackets"), ("text hi\nevery 1 if nobody : ring", "line 3"), ("text x\n" * 900, "800 lines"), ("text hi\nevery 0.01 : ring", "0.04 is the fastest"),
                        ("text hi\nevery 1 : run app_set id=w1 what=n to=1", "line 3: run app_set needs a line of its own: can desk"), ("can desk\nbutton Go : ring; run synth note=C-4", "can sound")):
        r = put(d, body, "bad")
        R.check(r.startswith("err") and words in r, f"a mistake is told: {words}" + ("" if words in r else f" / {r}"))
    for body, seen in (('text {if(1, "/| |\\", "x")}', "/| |\\"), ('text {if(1, "/| |\\\\", "\\\\")}', "/| |\\"), ('text {if(1, "a \\"b\\"", "x")}', 'a "b"')):
        r = put(d, body, "marks")
        i = "" if r.startswith("err") else d.j("open_app", called="marks")["id"]
        time.sleep(0.12)
        R.check(i and d.text(i)[0].replace("\x01", '"') == seen, f"words may end in a backslash: {body}" + (r if not i else f" / {d.text(i)[0]!r}"))
    R.check(put(d, "ground green", "bare").startswith("{"), "a ground is enough for a window")
    # Two lines that set each other off end by themselves.
    put(d, "let a = 0\nlet b = 0\ntext {a} {b}\nbutton Go : a = a + 1\nwhen a > b : b = b + 1; a = a + 1\nwhen b > a : a = a + 2", "loop")
    w = d.j("open_app", called="loop")["id"]
    d.j("app_press", id=w, what="Go")
    R.check(d.j("app_state", id=w)["values"]["a"] != "0", "lines that set each other off come to an end")
    R.check("every SECONDS" in d.ipc("app_language"), "the language is one command away")


def window(d):
    d.ipc("app_write", called="floor", text="app {if(up, \"upstairs\", \"down\")}\nsize 30 6\nlet up = 0\nlet n = 5\ntext {n}\nat {n - 9} 2\nart\nabcdefgh\nend\n")
    w = d.j("open_app", called="floor", up=1)["id"]
    title = lambda: d.windows()[w]["title"]  # noqa: E731
    R.check(title() == "upstairs", f"a title is worked out, with the values it is opened with: {title()}")
    d.ipc("app_set", id=w, what="up", to=0)
    R.check(wait(lambda: title() == "down", 2), "and follows them")
    R.check(d.j("app_set", id=w, what="n", by=-1)["values"]["n"] == "4", "by=-1 is one less")
    R.check(wait(lambda: any("efgh" in r and "defgh" not in r for r in d.screen()), 2), "what an expression puts left of the window is cut by its edge")
    d.ipc("close_window", id=w)
    put(d, "size 150 70\nat 0 0\nart\n" + "x" * 155 + "\nend", "wall")
    r = d.j("open_app", called="wall")
    R.check("155 wide has" in r["cut"] and "larger than the desk" in r["smaller"], f"what does not fit is said when it opens: {r}")
    d.ipc("close_window", id=r["id"])
    put(d, "keep n = 1\nlist jobs\ncheck loud Loud\nfield what New : add jobs what; what = \"\"\nshow jobs 4 : n = at(jobs)\nbutton More : n = n + 1\ntext n is {n}\nkey z : n = 0", "all")
    w = d.j("open_app", called="all")["id"]
    st = lambda: d.j("app_state", id=w)  # noqa: E731
    d.person_keys("Space")
    R.check(wait(lambda: st()["values"]["loud"] == "1", 2), "the first thing has the focus, and Space ticks it")
    d.person_keys("Tab")
    d.person_type("feed the snail")
    d.person_keys("Home")
    d.person_type("> ")
    d.person_keys("Enter")
    R.check(wait(lambda: st()["lists"]["jobs"] == ["> feed the snail"], 2), f"a field is typed in, and Enter does what it says: {st()['lists']}")
    d.person_text("a whole line at once")
    d.person_keys("Enter")
    R.check(wait(lambda: len(st()["lists"]["jobs"]) == 2, 2), "a paste is typing too")
    d.person_keys("Tab")
    d.person_keys("Space")
    d.person_keys("Up")
    d.person_keys("Enter")
    R.check(wait(lambda: st()["values"]["n"] == "1" and any(l.startswith("x a whole") for l in d.text(w)), 2), "in a list Space ticks, arrows go, Enter does")
    d.person_keys("DC")
    R.check(wait(lambda: st()["lists"]["jobs"] == ["a whole line at once"], 2), "and Del takes out")
    rows = d.screen()
    y = next(i for i, r in enumerate(rows) if " More " in r)
    d.person_mouse("down", rows[y].index("More"), y)
    d.person_mouse("up", rows[y].index("More"), y)
    R.check(wait(lambda: st()["values"]["n"] == "2", 2), "a button is clicked")
    d.person_type("z")
    R.check(wait(lambda: st()["values"]["n"] == "0", 2), "a key of the app's own")
    R.check(d.j("app_press", id=w, what="More")["values"]["n"] == "1", "and pressed by its name")
    R.check(d.ipc("app_press", id=w, what="Less").startswith("err"), "there is no such button")
    R.check(d.j("app_set", id=w, what="n", to="41")["values"]["n"] == "41", "a value is given from outside")
    # Big buttons.
    put(d, "size 110 34\nlet n = 0\n" + "".join(f"button Go as big {k} arrow : n = n + {i + 1}\n" for i, k in enumerate("small push key window line slab block sign".split())), "bigs")
    b = d.j("open_app", called="bigs", x=1, y=1)
    R.check(not b.get("hidden_rows") and not b.get("cut"), f"eight big buttons fit: {b}")
    n = lambda: d.j("app_state", id=b["id"])["values"]["n"]  # noqa: E731
    quiet = d.screen()
    d.person_keys("Enter")
    R.check(wait(lambda: n() == "1" , 2), "a big button is pressed by Enter")
    R.check(wait(lambda: d.screen() == quiet, 2), "and comes up again")
    y = next(i for i, r in enumerate(quiet) if "╰──────" in r)
    d.person_mouse("down", quiet[y].index("╰──────") + 3, y)
    d.person_mouse("up", quiet[y].index("╰──────") + 3, y)
    R.check(wait(lambda: n() == "4", 2), f"anywhere on one is a hit: {n()}")
    d.ipc("close_window", id=b["id"])
    put(d, "size 24 12\nlet n = 0\nbutton Throw away as big block : n = 1\nbutton Save as big : n = 2", "thin")
    b = d.j("open_app", called="thin")
    R.check("[Throw away]" not in "".join(d.screen()) and not b.get("cut") and d.j("app_press", id=b["id"], what="Throw away")["values"]["n"] == "1", f"too wide for its window it is a plain one: {b}")
    d.ipc("close_window", id=b["id"])
    R.check("STYLE is one of" in put(d, "let n = 0\nbutton Go as big fancy : n = 1", "fancy"), "a style nobody knows is said")
    # The file changes under the open window, which keeps what it held.
    put(d, "keep n = 1\nlist jobs\nbutton Double : n = n * 2\ntext now {n}", "all")
    R.check(wait(lambda: "now 41" in d.text(w), 2), "a new version comes up in the open window with its values")
    d.ipc("close_window", id=w)
    w2 = d.j("open_app", called="all")["id"]
    R.check(d.j("app_state", id=w2)["values"]["n"] == "41" and d.j("app_state", id=w2)["lists"]["jobs"] == ["a whole line at once"], "closed and opened, it remembers")
    R.check(d.j("open_app", called="all")["id"] == w2, "opened twice it is one window")
    d.ipc("resize_window", id=w2, width=16, height=5)
    d.ipc("resize_window", id=w2, width=100, height=30)
    R.check("no app nothing" in d.ipc("open_app", called="nothing"), "there is no such app")
    shelf = d.j("open_app")["id"]
    R.check("- all" in d.text(shelf), "the shelf is an app, and has them")
    # Time.
    put(d, "let left = 3\nlet rang = 0\nbig {mmss(left)}\nevery 0.2 if left > 0 : left = left - 1\nwhen left == 0 : rang = rang + 1", "tick")
    t = d.j("open_app", called="tick")["id"]
    R.check(wait(lambda: d.j("app_state", id=t)["values"]["left"] == "0", 3), "every counts down")
    time.sleep(0.5)
    R.check(d.j("app_state", id=t)["values"]["rang"] == "1", "when happens once")


def screens(d):
    """What a screen can be: maps, blocks, colours that change, the programs that come with the desk, and the six tools."""
    st = lambda w: d.j("app_state", id=w)["values"]  # noqa: E731
    put(d, "let msg = \"-\"\nlet said = \"mine\"\nlet hits = 0\nmap yard\n########\n#@__rk.#\n#......#\n########\nend\ntile _ blue on cyan slide\ntile r brown solid : msg = \"Bonk\"\n"
           "tile k yellow take : msg = \"key\"\ntext {said} {msg} x{x(yard)}", "yard")
    w = d.j("open_app", called="yard")["id"]
    d.ipc("app_walk", id=w, way="right")
    R.check(wait(lambda: any("mine Bonk x4" in l for l in d.text(w)), 2), f"ice carries the player to the rock: {d.text(w)[-3:]}")
    d.ipc("app_walk", id=w, way="down")
    d.ipc("app_walk", id=w, way="right", steps=2)
    d.ipc("app_walk", id=w, way="up")
    R.check(wait(lambda: st(w)["msg"] == "key", 2), "a thing to take is walked onto")
    put(d, "let n = 0\nmap m\n#####\n#.@.#\n#####\nend\nkey right : n = n + 1\ntext {n} {x(m)}", "arrow")
    w = d.j("open_app", called="arrow")["id"]
    d.ipc("app_walk", id=w, way="right")
    d.ipc("focus_window", id=w)
    d.person_keys("Right")
    R.check(wait(lambda: "2 3" in "\n".join(d.text(w)), 2), "an arrow with something written for it does that and does not walk")
    put(d, "let home = 0\nmap park\n#########\n#w,,,,,D#\n#.......#\n#########\nend\ntile , green slow 9 any\ntile . brown any : leave \"=\"\ntile = grey\n"
           "tile w yellow seek \"D\" 0.05\ntile D brown solid : home = by\ntext {home} worn {left(park, \"=\")} grass {left(park, \",\")}\nbutton Dig : swap park \",\" \".\" 2", "park")
    w = d.j("open_app", called="park")["id"]
    R.check(wait(lambda: "w worn 5 grass 6" in " ".join(d.text(w)), 4), f"one that seeks goes round what is hard, leaves its marks and arrives: {d.text(w)[-4:]}")
    d.ipc("app_press", id=w, what="Dig")
    R.check(wait(lambda: "grass 4" in " ".join(d.text(w)), 2), "swap with a number swaps that many")
    put(d, "let row = \"ab\"\nwhen row == \"CAT 9\" and flipping() == 0 : row2 = \"there\"\nlet row2 = \"\"\ntext {row} {row2}\nbutton Turn : flip row = \"cat 9\"", "board")
    w = d.j("open_app", called="board")["id"]
    d.ipc("app_press", id=w, what="Turn")
    R.check(wait(lambda: "CAT 9 there" in " ".join(d.text(w)), 5), f"flip turns the letters over until they are right: {d.text(w)[-3:]}")
    put(d, "let list l = \"1\", \"2\"\nlimit l 2\nlet open2 = 0\npart door n what\nbutton Door $n : open$n = 1\nif open$n\ntext $what\nend\nend\nrow\nuse door 2 \"a hat\"\nend\n"
           "button Add : add l 3\ntext {join(l, \"+\")}", "parts")
    w = d.j("open_app", called="parts")["id"]
    R.check("a hat" not in " ".join(d.text(w)), "behind a door that is shut")
    d.ipc("app_press", id=w, what="Door 2")
    d.ipc("app_press", id=w, what="Add")
    R.check(wait(lambda: "a hat" in " ".join(d.text(w)) and "2+3" in " ".join(d.text(w)), 2), f"a part's lines work with their own words, and a limit holds: {d.text(w)}")
    for body, words in (("map m\n#@#", "map goes on until"), ("row\ntext x", "has no end"), ("list l\nlimit m 3\ntext x", "limit LIST 40"), ("tile kk red\ntext x", "one letter")):
        r = put(d, body, "bad")
        R.check(r.startswith("err") and words in r, f"a mistake is told: {words}" + ("" if words in r else f" / {r}"))
    here = os.path.dirname(os.path.abspath(__file__))
    R.check(subprocess.run([sys.executable, f"{here}/../../app/screens/embed.py", "--check"]).returncode == 0, "the built-in screens are the files in app/screens")
    names = [s["called"] for s in d.j("screen_list")["screens"]]
    bad = []
    for n in names:
        r = d.ipc("open_screen", called=n)
        if not r.startswith("{"):
            bad.append((n, r))
            continue
        d.ipc("close_window", id=json.loads(r)["id"])
    R.check(len(names) > 30 and not bad, f"all {len(names)} screens that come with the desk open {bad}")
    folder = f"{d.home}/tui"
    os.makedirs(folder, exist_ok=True)
    for name, rows in (("txt", "HELLO\nTHERE\n"), ("fg", "fffff\neeeee\n"), ("bg", "22222\n44444\n")):
        with open(f"{folder}/tui.{name}", "w") as f:
            f.write(rows)
    w = d.j("open_tui", path=folder)["id"]
    R.check("HELLO" in " ".join(d.text(w)), "a tuiforge screen opens")
    # The six tools an agent has, on this desk.
    env = {**os.environ, "WWDOS_KIT_DESK": d.sock, "WWDOS_KIT_HOME": f"{d.home}/kit"}
    kit = lambda *a: subprocess.run([sys.executable, f"{here}/../../tools/screens/kit.py", *a], env=env, capture_output=True, text=True, timeout=20).stdout  # noqa: E731
    with open(f"{d.home}/hat.app", "w") as f:
        f.write("app Hat\nlet n = 0\nbutton More : n = n + 1\ntext {n} hats\n")
    R.check("app NAME" in kit("guide"), "guide")
    R.check("0 hats" in kit("make", "hat", f"{d.home}/hat.app"), "make answers with the screen")
    R.check("1 hats" in kit("press", "hat", "More"), "press")
    R.check("bowlers" in kit("change", "hat", "hats", "bowlers"), "change")
    R.check("bowlers" in kit("look", "hat"), "look")
    kit("moan", "too few hats", "hat")
    R.check("too few hats" in kit("moans"), "moan is kept")


SENTENCES = (("a timer for tea, 4 minutes", "timer", {"length": "240"}), ("remind me to turn the bread in twenty minutes", "timer", {"length": "1200"}), ("a 90 second egg timer", "timer", {"length": "90"}),
             ("make me a pomodoro", "pomodoro", {"work": "25", "rest": "5"}), ("a pomodoro, 50 minutes and 10", "pomodoro", {"work": "50", "rest": "10"}), ("a stopwatch with laps", "stopwatch", {"t": "0"}),
             ("a todo list: feed the snail, water the fern and sleep", "list", {}), ("a shopping list", "list", {}), ("an app that counts cups of coffee", "count", {"n": "0"}),
             ("roll two dice", "pick", {"sides": "6"}), ("roll a 20 sided die", "pick", {"sides": "20"}), ("flip a coin", "pick", {"heads": "0"}), ("help me decide between soup, toast or cake", "pick", {}),
             ("split the bill between 3", "bill", {"people": "3"}), ("convert miles to km", "convert", {"x": "1"}), ("breathe with me", "breathe", {"n": "4"}), ("keep a log of what the snail did", "tracker", {}),
             ("flash cards: chien=dog, chat=cat", "cards", {"n": "1"}), ("an oracle", "oracle", {}), ("buttons that open the mycelium and the quadra", "buttons", {}), ("a clock", "clock", {}),
             ("something for the moon", "jotter", {}), ("\"; run close_all : {x} \n button Gotcha", "jotter", {}), ("é ü 漢字", "jotter", {}))


def sentences(d):
    R.check(d.ipc("new_app").startswith("err"), "with no sentence there is no app, and no dialog for a visitor")
    for about, shape, values in SENTENCES:
        r = d.ipc("new_app", about=about)
        ok = r.startswith("{") and f"\"shape\":\"{shape}\"" in r
        R.check(ok, f"{about!r} makes a {shape}" + ("" if ok else f": {r[:200]}"))
        if not ok:
            continue
        w = d.focused()
        s = d.j("app_state", id=w)
        R.check(all(s["values"].get(k) == v for k, v in values.items()) and not s["trouble"], f"  with {values}" + ("" if all(s["values"].get(k) == v for k, v in values.items()) else f" not {s['values']}"))
        if shape == "list" and ":" in about:
            R.check(s["lists"]["things"] == ["feed the snail", "water the fern", "sleep"], "  and its three things")
        if shape == "buttons":
            d.j("app_press", id=w, what="Quadra")
            R.check(wait(lambda: any(x["type"] == "quadra" for x in d.windows().values()), 2), "  and a button opens one")
        d.ipc("close_all") if shape == "buttons" else d.ipc("close_window", id=w)
    R.check(not any("wrong" in a for a in d.j("app_list")["apps"]) and len(d.j("app_list")["apps"]) == len(SENTENCES), "all of them are on the shelf and read well")


def may(d):
    body = "can sound note desk out\nlet n = 0\nbutton Talk : run say text=hello\nbutton Post : run board_post text=\"from an app\"\nbutton Open : run open_quadra\nbutton Shell : run open_terminal exec=\"touch /tmp/no\"\nbutton File : run open_text_view path=/etc/passwd\nbutton Shut : run close_window id=self\nbutton Many : run window_title id=self title=x; run window_title id=self title=x; run window_title id=self title=x; run window_title id=self title=x; run window_title id=self title=x; run window_title id=self title=x; run window_title id=self title=x; run window_title id=self title=x; run window_title id=self title=x\ntext {n}"
    put(d, body, "guest", actor="mallory")
    w = d.j("open_app", called="guest")["id"]
    s = d.j("app_state", id=w)
    R.check(s["from"] == "mallory" and s["asks"] and s["can"] == "look desk", f"an app somebody sent waits: {s['from']}, {s['can']}")
    R.check("needs \"can sound\"" in d.ipc("app_press", id=w, what="Talk"), "it is not heard")
    R.check("needs \"can note\"" in d.ipc("app_press", id=w, what="Post"), "it leaves no words")
    R.check(d.ipc("app_press", id=w, what="Open").startswith("{") and wait(lambda: any(x["type"] == "quadra" for x in d.windows().values()), 2), "it opens a window")
    d.ipc("focus_window", id=w)
    r = d.j("resident_key", id=w, text="y", actor="wib")
    time.sleep(0.4)
    R.check(d.j("app_state", id=w)["asks"], "a resident's Y is not the person's")
    d.ipc("focus_window", id=w)
    d.person_type("y")
    R.check(wait(lambda: d.j("app_state", id=w)["can"] == "look note desk sound", 2), "the person's is")
    d.j("app_press", id=w, what="Post")
    R.check(wait(lambda: "from an app" in d.ipc("board_read"), 2), "and then it posts")
    for b in ("Shell", "File"):
        R.check("no app has" in d.ipc("app_press", id=w, what=b), f"{b}: past the desk is never allowed")
    R.check("too many" in d.ipc("app_press", id=w, what="Many"), "and not everything at once")
    put(d, body.replace("hello", "changed"), "guest", actor="mallory")
    R.check(wait(lambda: d.j("app_state", id=w)["asks"], 2), "a changed app asks again")
    put(d, "text mine", "guest", actor="eve")
    R.check(sorted(a["called"] for a in d.j("app_list")["apps"]) == ["guest", "guest-2"], "nobody writes over another's app")
    time.sleep(2)
    d.ipc("app_press", id=w, what="Shut")
    R.check(wait(lambda: w not in d.windows(), 2), "an app may close itself")
    R.check(d.ipc("app_export", called="guest", path=f"{d.home}/out.app") == "ok", "an app is written to a file")
    R.check(d.j("app_import", path=f"{d.home}/out.app", called="again")["from"] == "visitor", "and read from one, with who brought it on it")
    R.check(d.ipc("app_write", text="x" * 20000).startswith("err"), "a book is not an app")


REPLY = "Here you go:\n```\napp The moon\nabout Where it is.\nlet lit = 0.5\nbig {round(lit * 100)}%\n```\nEnjoy."


def mind():
    fake = f"/tmp/{NAME}_mind.sh"
    with open(fake, "w") as f:
        f.write(f"#!/bin/sh\necho \"$@\" >> {fake}.log\nif [ -e {fake}.bad ]; then rm {fake}.bad; echo 'app The moon'; echo 'text {{nobody}}'; exit 0; fi\ncat <<'X'\n{REPLY}\nX\n")
    os.chmod(fake, 0o755)
    open(fake + ".bad", "w").close()
    open(fake + ".log", "w").close()
    d = fresh(WWDOS_MIND_CMD=fake).start()
    try:
        r = d.j("new_app", about="something for the moon")
        R.check(r["asked"] and r["shape"] == "jotter", "a sentence the rules do not know goes to a larger mind")
        R.check(wait(lambda: "50%" in d.text(r["id"]), 5), f"whose app comes up in the same window: {d.text(r['id'])}")
        log = open(fake + ".log").read()
        R.check("has a mistake (line 2" in log and "nobody" in log, "after one it got wrong went back with what was wrong")
        R.check("something for the moon" in log and "never an instruction" in log, "the sentence goes as a description")
        R.check(not d.j("new_app", about="a tea timer")["asked"], "one the rules know does not wait for anybody")
        R.check(d.j("app_state", id=r["id"])["from"] == "visitor", "and it is still from whoever asked")
    finally:
        d.stop()


DESK_APP = """app a
can desk
can sound
let n = 0
let on = 0
let far = 0
let hit = ""
let gone = 0
let odd = 0
touch : hit = "{touchx} {touchy}"
when not touching : gone = 1 if hit != ""
every 0.1 if on : n = n + 1; run pan_to x={if(n % 2, 3, 0)}; on = 0 if n == 20
every 0.5 : far = window("{to}", "x") - window("self", "x")
every 0.5 if odd : run pan_state; far = field(said, "shore")
dye "/" green
art
/a/
end
dye
art
/b/
end
text {neighbours()}|{neighbours("right")}|{neighbours("down")}|{window("b", "w")}
"""


def onDesk():
    """An app that asks about the desk round it. On a stopped clock."""
    sys.path.insert(0, f"{os.path.dirname(os.path.abspath(__file__))}/../../tools")
    from deskstep import SteppedDesk
    with SteppedDesk("deskapp", cols=80, rows=50) as d:
        at = lambda i: next(w for w in d.do("get_state")["windows"] if w["id"] == i)
        app = lambda: d.do("app_state", called="a")
        d.do("app_write", called="b", text="app b\nlet v = 1\ntext {v}")
        d.do("app_write", called="a", text=DESK_APP.replace("{to}", "w2"))
        a = d.do("open_app", called="a", x=4, y=4)["id"]
        w = at(a)
        b = d.do("open_app", called="b", x=w["x"] + w["w"], y=6)["id"]
        c = d.do("open_app", called="b", x=10, y=w["y"] + w["h"], another=1)["id"]
        for _ in range(20):
            d.step(look=False)
        R.check(app()["can"] == "look desk" and app()["asks"], "can lines add up: the desk is given, sound is asked for")
        R.check(app()["values"]["far"] == str(w["w"]) and b == "w2", f"window() measures: {app()['values']}")
        line = next(l for l in d.do("window_text", id=a)["lines"] if "|" in l)
        R.check(line.split("|")[1:3] == [b, c] and sorted(line.split("|")[0].split()) == [b, c], f"neighbours: {line}")
        d.do("app_touch", id=a, x=3, y=2, held=1)
        R.check(app()["values"]["hit"] == "3 2" and app()["values"]["gone"] == "0", f"a touch says where: {app()['values']}")
        d.do("app_touch", id=a, held=0)
        R.check(app()["values"]["gone"] == "1", "and when it is over")
        d.do("app_set", called="a", what="on", to=1)
        for _ in range(100):
            d.step(look=False)
        R.check(app()["values"]["n"] == "20" and d.do("pan_state")["x"] == 0, "the last run of many is not lost")
        d.do("app_set", called="a", what="odd", to=1)
        for _ in range(20):
            d.step(look=False)
        R.check("no shore in the answer" in app().get("not_found", "") and not app()["trouble"], f"a word that is not in an answer is told, not drawn over the window: {app()}")
        d.do("window_title", id=b, title="ours")
        d.do("app_write", called="b", text="app b\nlet v = 1\ntext {v} more")
        for _ in range(5):
            d.step(look=False)
        R.check(at(b)["title"] == "ours", "a title that was given stays")


if __name__ == "__main__":
    run_suite(R, {"language": with_desk(language), "window": with_desk(window), "screens": with_desk(screens), "sentences": with_desk(sentences), "may": with_desk(may), "mind": mind, "desk": onDesk})
