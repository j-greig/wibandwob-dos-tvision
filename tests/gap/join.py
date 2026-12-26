#!/usr/bin/env python3
"""Two desks in terminals meet in a friends' room (tools/gap/join.mjs, docs/rooms-gap.md): a note, an app on a disk, hands.

Starts its own desks and the server (wrangler dev, in partykit/), and stops them after. About 30 s.
Needs: npm ci --prefix partykit, node 22. Binary: WWDOS_BIN. Name: GAP_TEST_NAME (default gaptest).
"""
import os
import re
import signal
import socket
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "resident"))
from resident_lib import Desk, REPO, Results, run_suite, wait  # noqa: E402

NAME = os.environ.get("GAP_TEST_NAME", "gaptest")
R = Results()
TEA = "app Tea timer\nabout Times a pot.\ncan sound\nkeep minutes = 4\ntext {minutes} minutes\nbutton More : minutes = minutes + 1\n"


def free():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


def answers(port):
    try:
        socket.create_connection(("127.0.0.1", port), 1).close()
        return True
    except OSError:
        return False


class Join:
    def __init__(self, desk, *args):
        self.log = tempfile.NamedTemporaryFile("w+", suffix=".join")
        self.p = subprocess.Popen(["node", f"{REPO}/tools/gap/join.mjs", *args, "--desk", desk.sock], stdout=self.log, stderr=self.log)

    def text(self):
        return open(self.log.name).read()

    def stop(self):
        self.p.send_signal(signal.SIGINT)
        self.p.wait(10)


def friends():
    print("\n[friends] a link, two terminals, and what goes between them")
    port, procs, desks = free(), [], []
    env = {**os.environ, "CI": "1", "WRANGLER_SEND_METRICS": "false"}
    store = tempfile.TemporaryDirectory()
    server = subprocess.Popen([f"{REPO}/partykit/node_modules/.bin/wrangler", "dev", "--ip", "127.0.0.1", "--port", str(port), "--persist-to", store.name,
                               "--inspector-port", "0", "--show-interactive-dev-session=false"], cwd=f"{REPO}/partykit", env=env, start_new_session=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for s in "ab":
            desks.append(Desk(NAME + s, cols=100, rows=30, env={"WWDOS_SOUND_OUT": "null"}).start())
        a, b = desks
        R.check(wait(lambda: answers(port), 20), "the server answers")
        procs.append(Join(a, "new", f"127.0.0.1:{port}", "--name", "wib", "--page", "https://desk.example/embed/gap.html"))
        link = wait(lambda: (re.search(r"comes in with: (\S+)", procs[0].text()) or [None, None])[1])
        R.check(link and link.startswith("https://desk.example/embed/gap.html?room=ws") and "friends-" in link, f"the first one gets a link to send ({link})")
        procs.append(Join(b, link, "--name", "wob"))
        R.check(wait(lambda: "you are wob" in procs[1].text() and "here: wib" in procs[1].text()), "the other comes in with it, and each has the name they asked for")
        R.check(wait(lambda: a.j("gap_state")["desks"] == 2 and b.j("gap_state")["desks"] == 2), "both desks are in the row")

        note = a.j("thing_make", kind="note", text="come over", to="wob")
        R.check(note.get("to") == "wob", "a note is sent by name as it is made")
        a.ipc("app_write", text=TEA)
        a.j("thing_make", kind="app", called="tea-timer", to="wob")
        R.check(wait(lambda: {"note", "app"} <= {t["kind"] for t in b.j("things")["things"] if t["mode"] == "lying"}, 25), "a note and an app cross")
        things = {t["kind"]: t for t in b.j("things")["things"]}
        R.check(things["note"]["text"].strip() == "come over" and things["app"]["name"] == "Tea timer", "both are what was sent")
        R.check(wait(lambda: not a.j("things")["things"]), "and are gone from the desk that sent them")
        R.check(not [w for w in b.windows().values() if w["type"] == "app"], "nothing opens by itself")
        t = things["app"]
        for _ in range(2):
            b.person_mouse("down", t["x"] + 1, t["y"] + 1)
            b.person_mouse("up", t["x"] + 1, t["y"] + 1)
        win = wait(lambda: next((w for w in b.windows().values() if w["type"] == "app"), None))
        R.check(win, "a double click on the disk opens it")
        R.check(win and wait(lambda: "May it be heard? Y or N. From" in "\n".join(b.screen()), 3), "it asks before it may be heard: it came from somebody else")

        a.person_mouse("move", 40, 10)
        R.check(not wait(lambda: "▲ wib" in "\n".join(b.screen()), 1.5), "a mouse over one's own desk is not on the other's")
        a.person_mouse("move", 99, 14)
        row = wait(lambda: next((i for i, s in enumerate(b.screen()) if "▲ wib" in s), None))
        R.check(row and abs(row - 14) <= 1, f"held at the right edge, a hand shows on the next desk (row {row})")
        a.person_mouse("move", 40, 10)
        R.check(wait(lambda: "▲ wib" not in "\n".join(b.screen()), 5), "and goes when it goes back")

        procs.pop().stop()
        R.check(not b.j("gap_state")["joined"], "whoever leaves has left")
        R.check(wait(lambda: "nobody else is here" in procs[0].text()), "and the other is told")
    finally:
        for p in procs:
            p.stop()
        for d in desks:
            d.stop()
        os.killpg(server.pid, signal.SIGKILL)


if __name__ == "__main__":
    run_suite(R, {"friends": friends})
