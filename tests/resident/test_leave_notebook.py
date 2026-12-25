#!/usr/bin/env python3
"""Left for you and the residents' notebooks (app/leave_window.cpp, app/notebook_window.cpp).

Starts its own desktop (tmux -L keeptest, LEAVE_TEST_NAME changes the name) with a private WWDOS_HOME, stops and
starts it to check what crosses a restart, and looks for a written notebook line in everything the desk says or
writes. No model is called. Binary: WWDOS_BIN or build-resident/app/wwdos.

Usage:
    python3 tests/resident/test_leave_notebook.py              # both groups
    python3 tests/resident/test_leave_notebook.py leave        # one: leave, notebook
"""

import base64
import json
import os
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import REPO, Desk, Results  # noqa: E402

R = Results()
NAME = os.environ.get("LEAVE_TEST_NAME", "keeptest")
HOME = f"/tmp/wibwob_{NAME}.self"
SECRET = "the moon is a quiet landlady"
AS_WIB = {"actor": "wib", "source": "resident"}
AS_WOB = {"actor": "wob", "source": "resident"}


def desk(**env):
    path = ":".join(p for p in os.environ.get("PATH", "").split(":") if not os.path.exists(os.path.join(p, "claude")))
    return Desk(NAME, env={"WWDOS_HOME": HOME, "WWDOS_RESTORE": "1", "PATH": path, "ANTHROPIC_API_KEY": "",
                           **{k: str(v) for k, v in env.items()}})


def again(d):
    """The person exits and somebody starts the desk again on the same home."""
    R.check(d.quit(), "the desk closes")
    time.sleep(1)
    d.start()
    time.sleep(0.4)


def of_type(d, t):
    return [w for w in d.j("look_glance")["windows"] if w["type"] == t]


def wait(cond, timeout=6.0):
    t0 = time.time()
    while time.time() - t0 < timeout:
        v = cond()
        if v:
            return v
        time.sleep(0.05)
    return None


def leave(d, action="state", **kv):
    return d.j("leave", action=action, **kv)


def acts(d):
    return d.j("acts", limit=4000)["acts"]


# ---------------------------------------------------------------- wish 3

def group_leave():
    print("leave: a drawing for whoever sits down next")
    shutil.rmtree(HOME, ignore_errors=True)
    d = desk().start()
    try:
        s = leave(d)
        R.check(s["sheets"] == 0 and not s["open"] and not of_type(d, "leave"), "a new desk has nothing left on it and opens no window")

        s = leave(d, "draw", who="wib", text=" /\\_/\\\n( o.o )", x=3, y=2, **AS_WIB)
        wid = s["id"]
        R.check(s["who"] == "wib" and s["lines"][2:] == ["    /\\_/\\", "   ( o.o )"], f"wib draws in one act ({s['lines']})")
        R.check([w["owner"] for w in of_type(d, "leave")] == ["wib"], "the window is on the desk, opened by wib")
        R.check(os.path.exists(os.path.join(HOME, "LEFT", "1.WWP")), "it is on disk as soon as it is drawn, in the paint format")

        R.check(d.ipc("paint_text", id=wid, x=3, y=4, text="hello", fg=11, **AS_WOB) == "ok", "the paint commands take the window's id")
        s = leave(d)
        R.check(s["who"] == "wib and wob" and s["lines"][4] == "   hello" and s["sheets"] == 1, f"wob adds to the open sheet and is named too ({s['who']})")
        grid = base64.b64encode(b"\xb0\xdb").decode()
        d.ipc("paint_grid", id=wid, x=0, y=11, w=2, h=1, chars=grid, attrs=base64.b64encode(b"\x0f\x0f").decode(), **AS_WOB)
        R.check(leave(d)["lines"][11] == "\u2591\u2588", "a CP437 cell reads back as the character it shows")
        R.check("   hello" in d.ipc("paint_export", id=wid), "paint_export reads the sheet")

        s = leave(d, "sign", who="Wib & Wob", **AS_WIB)
        R.check(s["done"] and s["who"] == "Wib & Wob", "signing names who left it")
        R.check(d.ipc("leave", action="sign", who="me").startswith("err this sheet is already left"), "a signed sheet is not signed over")
        R.check(wait(lambda: "left by Wib & Wob, " in "\n".join(d.screen())), "the person sees who left it, and when")

        d.ipc("paint_clear", id=wid, **AS_WOB)
        s = leave(d)
        R.check(s["sheets"] == 1 and s["sheet"] == 0, "wiping a signed drawing turns to a clean sheet and keeps the drawing")
        R.check(leave(d, "prev")["lines"][4] == "   hello", "and prev pages back to it")
        d.ipc("paint_cell", id=wid, x=20, y=6, fg=14, bg=0, **AS_WOB)
        s = leave(d)
        R.check(s["sheets"] == 2 and s["sheet"] == 2 and s["who"] == "wob" and not s["done"], f"a mark on it makes a copy on top, wob's ({s['sheet']}/{s['sheets']} {s['who']})")
        R.check("\u2588" not in "".join(leave(d, "prev")["lines"][:11]), "the signed one underneath is as it was")

        # The person: a clean sheet, a drag with the mouse, a word with the text tool, then the signature.
        w = d.windows()[wid]
        cx, cy = w["x"] + 1, w["y"] + 2      # the sheet's first cell on the screen (row 0 is the menu bar)
        d.person_mouse("down", cx + 29, cy + 13)
        d.person_mouse("up", cx + 29, cy + 13)
        R.check(wait(lambda: leave(d)["sheet"] == 0), "a click on New gives the person a clean sheet")
        for kind, x in (("down", 2), ("drag", 3), ("drag", 4), ("up", 4)):
            d.person_mouse(kind, cx + x, cy + 1)
            time.sleep(0.05)
        s = wait(lambda: (lambda v: v if v["sheets"] == 3 and v["lines"][1:] == ["  \u2588\u2588\u2588"] else None)(leave(d)))
        R.check(s and s["who"] == "person", f"a drag draws and is the person's ({s and s['who']}; {leave(d)['lines']})")
        d.person_type("t")
        d.person_text("next")                 # one write: arrives as a paste
        R.check(wait(lambda: leave(d)["lines"][1:] == ["  \u2588\u2588next"]), f"the text tool types, a paste too ({leave(d)['lines']})")
        d.person_keys("Escape")
        time.sleep(0.6)
        d.person_type("s")
        R.check(wait(lambda: "Left by" in "\n".join(d.screen())), "s asks for a name")
        d.person_type("James")
        d.person_keys("Enter")
        R.check(wait(lambda: leave(d)["who"] == "James" and leave(d)["done"]), "and signs with it")
        d.person_keys("PageUp")
        R.check(wait(lambda: leave(d)["sheet"] == 2), "PgUp pages back")

        R.check(d.ipc("leave", action="draw", text="x" * 41).startswith("err the sheet is 40x12"), "a drawing too wide is refused, not cut")
        R.check(d.ipc("leave", action="draw", text="caf\u00e9").startswith("err text= takes plain ASCII"), "and so is one the canvas cannot hold")
        R.check(leave(d)["sheets"] == 3, "a refused drawing leaves the stack alone")
        d.ipc("resize_window", id=wid, width=20, height=8)
        w = d.windows()[wid]
        R.check((w["w"], w["h"]) == (42, 16) and leave(d)["cols"] == 40, "the window keeps its size, so no drawing is cut")

        R.check(any(a["what"].startswith("leave action=draw") and a["actor"] == "wib" for a in acts(d)), "the act log says who drew")
        n = len(acts(d))
        leave(d)
        R.check(len(acts(d)) == n, "reading the sheet is not an act")
        d.j("resident_mode", who="wib", mode="witness", actor="wib")
        R.check(d.ipc("leave", action="draw", text="no", **AS_WIB).startswith("err refused"), "a WITNESS does not draw")
        R.check(leave(d, **AS_WIB)["sheets"] == 3, "but may look")
        d.j("resident_mode", who="wib", mode="flow", actor="wib")

        # A restart: something was left, so it is there.
        d.ipc("close_window", id=wid)
        R.check(not leave(d)["open"], "closed")
        again(d)
        R.check(wait(lambda: of_type(d, "leave")), "the next start opens the window: something was left since")
        s = leave(d)
        R.check(s["sheets"] == 3 and s["sheet"] == 3 and s["who"] == "James" and s["lines"][1:] == ["  \u2588\u2588next"], f"with the newest drawing ({s['who']}, {s['lines']})")
        R.check(of_type(d, "leave")[0]["owner"] == "app", "opened by the desk, not by a caller")
        again(d)
        R.check(wait(lambda: of_type(d, "leave")), "a window left open is open at the next start")
        d.ipc("close_window", id=of_type(d, "leave")[0]["id"])
        again(d)
        time.sleep(0.5)
        R.check(not of_type(d, "leave"), "nothing new and the window closed: the desk does not show it again")
        R.check(leave(d)["who"] == "James", "state still reads it without a window")

        # An unsigned drawing left at a kill, and a desk told to restore nothing.
        leave(d, "draw", who="wob", text="unsigned")
        pane = subprocess.run(["tmux", "-L", NAME, "list-panes", "-F", "#{pane_pid}"], capture_output=True, text=True).stdout.split()[0]
        kids = subprocess.run(["pgrep", "-P", pane], capture_output=True, text=True).stdout.split()
        subprocess.run(["kill", "-9", kids[0] if kids else pane])
        time.sleep(1)
        d = desk(WWDOS_RESTORE=0).start()
        time.sleep(0.5)
        R.check(not d.windows(), "WWDOS_RESTORE=0 starts with an empty desk")
        s = leave(d)
        R.check(s["who"] == "wob" and s["lines"] == ["unsigned"] and s["done"], "the drawing a kill left behind is on disk, and finished")
        wid = d.j("open_leave")["id"]
        R.check(d.j("open_leave")["id"] == wid and len(of_type(d, "leave")) == 1, "open_leave opens the one window")

        d.ipc("paint_clear", id=wid, **AS_WIB)
        R.check(leave(d)["sheets"] == 4, "clearing somebody else's drawing keeps it")
        leave(d, "draw", who="wib", text="scrawl", **AS_WIB)
        leave(d, "clear", who="wib", **AS_WIB)
        R.check(leave(d)["sheets"] == 4, "clearing your own unsigned one does not")
        for i in range(20):
            leave(d, "draw", who="wob", text=f"sheet {i}")
        s = leave(d)
        kept = [f for f in os.listdir(os.path.join(HOME, "LEFT")) if f.endswith(".WWP")]
        R.check(s["sheets"] == 16 and len(kept) == 16 and s["lines"] == ["sheet 19"], f"the last sixteen are kept, on disk too ({s['sheets']}, {len(kept)})")
        t = of_type(d, "leave")[0]
        R.check(t["state"].startswith("a drawing left by wob, ") and "sheet 16 of 16" in t["state"], f"look_glance says it ({t['state']})")
        R.check(d.j("window_text", id=wid)["lines"] == ["sheet 19"], "window_text reads the drawing")
    finally:
        d.stop()


# ---------------------------------------------------------------- wish 6

def leaks(d, wid):
    """Every place the desk speaks or writes, except the notebook's own file: the ones that hold the line."""
    ws = f"/tmp/wibwob_{NAME}.workspace.json"
    d.ipc("export_state", path=ws)
    said = {c: d.ipc(c, **kv) for c, kv in {
        "window_text": {"id": wid}, "look_glance": {}, "look_read": {"id": wid}, "look_changes": {"reader": "wob"}, "describe": {"id": wid},
        "acts": {"limit": 4000}, "person_events": {"since": 0, "limit": 2000}, "get_state": {}, "resident_status": {}, "notebook": {},
        "resident_front": {}, "get_self": {}}.items()}
    with open(ws, errors="replace") as f:
        said["workspace"] = f.read()
    with open(d.log, errors="replace") as f:
        said["stderr"] = f.read()
    for root, _, files in os.walk(HOME):
        for name in files:
            if os.path.basename(root) != "NOTEBOOK":
                with open(os.path.join(root, name), errors="replace") as f:
                    said[name] = f.read()
    return [k for k, v in said.items() if "landlady" in v or "the moon" in v]


def person_opens(d, wid):
    d.ipc("focus_window", id=wid)
    d.person_type("o")


def group_notebook():
    print("notebook: a resident writes and nobody is asked to read it")
    shutil.rmtree(HOME, ignore_errors=True)
    d = desk().start()
    try:
        s = d.j("notebook")
        R.check([n["who"] for n in s["notebooks"]] == ["wib", "wob", "scramble"] and all(n["pages"] == 0 for n in s["notebooks"]), "each resident has one, empty")
        r = d.j("notebook", action="write", text=SECRET, **{"as": "wib"})
        R.check(r["ok"] and r["pages"] == 1, "as=wib writes a page")
        d.j("exec_command", name="notebook", action="write", text=SECRET + "\nand pays on time", **AS_WIB)
        r = d.j("exec_command", name="notebook", action="read", **AS_WIB)
        R.check([p["text"] for p in r["read"]] == [SECRET, SECRET + "\nand pays on time"], "wib reads them back, line ends and all")
        R.check(d.j("notebook", action="read", page=1, **AS_WIB)["read"][0]["page"] == 1, "or one page")
        for what in ("read", "write", "tear", "open_cover"):
            r = d.ipc("notebook", action=what, who="wib", text="hm", page=1, **AS_WOB)
            R.check(r.startswith("err this is wib's notebook"), f"wob does not {what} in it")
        R.check(d.ipc("notebook", action="read", who="wib").startswith("err this is wib's"), "nor does a visitor")
        R.check(d.ipc("notebook", action="write", text="x" * 4001, **AS_WIB).startswith("err a page holds"), "a page too long is refused whole")
        R.check(d.ipc("notebook", action="write", text="hm", **{"as": "bob"}).startswith("err whose"), "only residents have one")
        R.check(d.j("notebook", who="wib")["pages"] == 2, "and none of that changed it")

        wid = d.j("create_window", type="notebook", **AS_WOB)["id"]
        R.check(d.windows()[wid]["title"] == "Wob's notebook", "create_window type=notebook opens the caller's own")
        d.ipc("close_window", id=wid)
        ids = d.j("open_notebook")["ids"]
        R.check(len(ids) == 3 and d.j("open_notebook", who="wob")["id"] == ids[1], "three books on the desk, one each")
        wid = ids[0]
        g = {w["id"]: w for w in of_type(d, "notebook")}
        R.check(g[wid]["state"] == "a closed notebook, 2 pages (wib's)", f"it says what it is ({g[wid]['state']})")
        R.check(d.j("window_text", id=wid)["lines"] == ["Wib", "2 pages"], "its text is its cover")
        d.j("look_changes", reader="wob")
        R.check(wait(lambda: "2 pages" in "\n".join(d.screen())) and "moon" not in "\n".join(d.screen()), "the person sees a closed cover")
        what = [a["what"] for a in acts(d) if a["actor"] == "wib"]
        R.check("wrote in wib's notebook" in what, f"the act log says that wib wrote ({what[-1:]})")
        R.check(leaks(d, wid) == [], f"and the line is nowhere but in the notebook ({leaks(d, wid)})")

        # The person opens it on purpose, and wib can find out.
        person_opens(d, wid)
        R.check(wait(lambda: "Wib will know" in "\n".join(d.screen())) and "moon" not in "\n".join(d.screen()), "the first O only says that wib will know")
        d.person_type("o")
        R.check(wait(lambda: "and pays on time" in "\n".join(d.screen())), "the second opens the newest page")
        s = d.j("notebook", who="wib")
        R.check(s["cover"] == "open" and [x["who"] for x in s["read_by"]] == ["person"], f"wib finds who read it ({s['read_by']})")
        R.check(any(a["what"] == "opened the cover of wib's notebook and read in it" and a["actor"] == "person" and a["window"] == wid for a in acts(d)), "and the act log has it")
        R.check(leaks(d, wid) == [], f"an open page is on the glass and still in no report ({leaks(d, wid)})")
        d.person_keys("PageUp")
        R.check(wait(lambda: "1/2" in "\n".join(d.screen())), "PgUp turns back a page")
        d.person_type("o")
        R.check(wait(lambda: d.j("notebook", who="wib")["cover"] == "closed") and "moon" not in "\n".join(d.screen()), "O closes it")

        # A covered window does not redraw; its old picture must not hold the page.
        d.j("notebook", action="open_cover", **AS_WIB)
        R.check([x["who"] for x in d.j("notebook", who="wib")["read_by"]] == ["person"], "wib opening it is nobody's reading")
        g = {w["id"]: w for w in of_type(d, "notebook")}[wid]
        d.j("create_window", type="test_pattern", x=0, y=0, w=60, h=30)
        time.sleep(0.2)
        d.j("notebook", action="close_cover", **AS_WIB)
        R.check("moon" not in d.ipc("look_study", id=wid, x=0, y=0, w=g["w"], h=g["h"]), "a covered book that closes leaves nothing behind it")

        film = f"/tmp/wibwob_{NAME}.cast"
        d.j("notebook", action="open_cover", **AS_WIB)
        time.sleep(0.2)
        d.j("desk_record", action="start", file=film)
        R.check(wait(lambda: d.j("notebook", who="wib")["cover"] == "closed"), "a film of the desk closes the book")
        R.check(d.ipc("notebook", action="open_cover", **AS_WIB).startswith("err the desk is being filmed"), "and it stays closed while it runs")
        d.j("desk_record", action="stop")
        with open(film, errors="replace") as f:
            R.check("landlady" not in f.read(), "no frame holds the line")

        R.check(d.ipc("notebook", action="tear", **AS_WIB).startswith("err page="), "tear wants the page named")
        d.j("notebook", action="tear", page=2, **AS_WIB)
        r = d.j("notebook", action="read", **AS_WIB)
        R.check([p["text"] for p in r["read"]] == [SECRET], "wib tears a page out")
        # The menu item is the person's own act, not a visitor's claim to be the person.
        for w in of_type(d, "notebook"):
            d.ipc("close_window", id=w["id"])
        d.person_keys("M-t")
        time.sleep(0.3)
        d.person_text("d")
        time.sleep(0.3)
        d.person_text("n")
        R.check(wait(lambda: [w["owner"] for w in of_type(d, "notebook")] == ["person"] * 3), "Tools > Desk things > Notebooks puts them out for the person")
        R.check(not any("claimed to be the console" in a["what"] for a in acts(d)), "as the person, not as a claim to be one")
        d.j("resident_mode", who="wib", mode="witness", actor="wib")
        R.check(d.ipc("notebook", action="write", text="hm", **AS_WIB).startswith("err refused"), "a WITNESS does not write")
        R.check(d.j("notebook", action="read", **AS_WIB)["pages"] == 1, "but reads its own")
        d.j("open_notebook", who="wib")

        again(d)
        r = d.j("notebook", action="read", **AS_WIB)
        R.check([p["text"] for p in r["read"]] == [SECRET], "the page is there after a restart")
        s = d.j("notebook", who="wib")
        R.check([x["who"] for x in s["read_by"]] == ["person"] and s["cover"] == "closed", "so is who read it, and the cover is closed")
        wid = d.j("open_notebook", who="wib")["id"]
        R.check(leaks(d, wid) == [], f"nothing the closing desk wrote holds the line ({leaks(d, wid)})")
        with open(os.path.join(HOME, "NOTEBOOK", "WIB.TXT")) as f:
            R.check(f.readline().strip() == "This is Wib's notebook. Nobody is asked to read it.", "the file says whose it is")
    finally:
        d.stop()


GROUPS = {"leave": group_leave, "notebook": group_notebook}

if __name__ == "__main__":
    for g in sys.argv[1:] or GROUPS:
        GROUPS[g]()
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)
