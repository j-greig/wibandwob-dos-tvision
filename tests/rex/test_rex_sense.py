#!/usr/bin/env python3
"""The residents' sense of the person's Rex workspace (app/rex_sense.cpp, tools/rex/wibwob_relay.lua).

    python3 tests/rex/test_rex_sense.py      # rex_event through the socket; with Rex on PATH, the relay end to end
"""
import os
import subprocess
import sys
import tempfile
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from rexdesk import Desk, rex, rex_bin  # noqa: E402
from isolated_rex import isolated_rex


def wait(pred, timeout=6.0):
    t0 = time.time()
    while time.time() - t0 < timeout:
        v = pred()
        if v:
            return v
        time.sleep(0.1)
    return pred()


class RexSense(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if rex_bin():
            cls.enterClassContext(isolated_rex())
        cls.d = Desk(f"rsense{os.getpid() % 10000}", backend="pty", env={"WWDOS_SLEEP_MS": "0"}).start()

    @classmethod
    def tearDownClass(cls):
        cls.d.stop()

    def scramble_text(self):
        sid = next((w["id"] for w in self.d.ipc_json("get_state")["windows"] if w.get("type") == "scramble"), None)
        return "\n".join(self.d.ipc_json("window_text", id=sid).get("lines", [])) if sid else ""

    def test_events(self):
        d = self.d
        d.ipc("open_scramble")
        r = d.ipc_json("rex_event", kind="status", block="block:aa", session="agents", label="shell",
                       state="blocked", status_kind="permission", app="claude-code", msg="Edit 3 files?")
        self.assertEqual(r["sentence"], 'claude-code is waiting for permission: Edit 3 files? ("shell" in agents)')
        acts = d.ipc_json("acts", limit=500)["acts"]
        self.assertTrue(any(a["actor"] == "rex" and "Edit 3 files?" in a["what"] for a in acts))
        world = d.ipc_json("rex_world")["blocks"]
        self.assertEqual(world[0]["state"], "blocked")
        self.assertEqual(world[0]["app"], "claude-code")
        self.assertTrue(wait(lambda: "waiting on you" in str(self.scramble_text())), "Scramble said nothing")
        # the desk's own reports come back through Rex: ignored
        r = d.ipc_json("rex_event", kind="status", block="block:me", state="working", app="wibwob")
        self.assertIn("ignored", r)
        self.assertNotIn("block:me", d.ipc("rex_world"))
        # an exit, a bell, a close
        self.assertIn("exited with status 2", d.ipc_json("rex_event", kind="exit", block="block:bb", session="ci",
                                                          label="tests", exit="2")["sentence"])
        self.assertIn("bell", d.ipc_json("rex_event", kind="bell", block="block:bb")["sentence"])
        d.ipc("rex_event", kind="block", what="closed", block="block:bb")
        self.assertFalse(any(b["block"] == "block:bb" for b in d.ipc_json("rex_world")["blocks"]))
        self.assertTrue(d.ipc("rex_event", kind="nonsense").startswith("err"))

    @unittest.skipUnless(rex_bin(), "rex is not installed")
    def test_relay_catches_up_and_clears(self):
        from pathlib import Path
        d = self.d
        sess = f"late{os.getpid()}"
        rex("new", sess, "--", "bash", "--norc")
        self.addCleanup(rex, "kill", sess, check=False)
        rex("send", "-s", sess, f". {HERE}/st.sh; st blocked kind=question app=late 'msg=How high?'\r")
        self.assertTrue(wait(lambda: "How high?" in rex("block", "call", "-s", sess, "-b", "shell",
                                                        "program_status", input="")))
        with tempfile.TemporaryDirectory() as board:
            relay = subprocess.Popen([rex_bin(), "do", os.path.join(ROOT, "tools/rex/wibwob_relay.lua"),
                                      "--all", "--fail-fast", f"repo={ROOT}", f"sock={d.sock}", f"board={board}"])
            data = Path(board, "switch.board")
            def waiting():
                return data.exists() and "How high?" in data.read_text()
            def current():
                return next((b for b in d.ipc_json("rex_world")["blocks"] if b["session"] == sess), {})
            try:
                self.assertTrue(wait(lambda: waiting() and current().get("state") == "blocked"))
                rex("send", "-s", sess, "st working id=child; st clear id=child; printf '\\a'\r")
                self.assertTrue(wait(lambda: "bells 1" in Path(board, "switch.data").read_text()))
                self.assertTrue(waiting())
                rex("send", "-s", sess, "st clear\r")
                self.assertTrue(wait(lambda: not waiting() and current().get("state") == ""))
                rex("kill", sess)
                self.assertTrue(wait(lambda: not current()))
            finally:
                relay.terminate()
                relay.wait(timeout=5)

    @unittest.skipUnless(rex_bin(), "rex is not installed")
    def test_relay_end_to_end(self):
        d = self.d
        board = tempfile.mkdtemp(prefix="switch-")
        sess = f"rsagent{os.getpid() % 10000}"
        relay = subprocess.Popen([rex_bin(), "do", os.path.join(ROOT, "tools/rex/wibwob_relay.lua"), "--all",
                                  f"repo={ROOT}", f"sock={d.sock}", f"board={board}"],
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            time.sleep(1.0)
            rex("new", sess, "--", "bash", "--norc")
            time.sleep(0.4)
            rex("send", "-s", sess, f". {HERE}/st.sh; st blocked kind=question app=agentx 'msg=Which branch?'\n")
            got = wait(lambda: next((b for b in d.ipc_json("rex_world")["blocks"] if b["app"] == "agentx"), None))
            self.assertTrue(got, "the relay did not reach the desk")
            self.assertEqual(got["session"], sess)
            self.assertEqual(got["msg"], "Which branch?")
            self.assertTrue(wait(lambda: "Which branch?" in open(os.path.join(board, "switch.board")).read()
                                 if os.path.exists(os.path.join(board, "switch.board")) else False))
            self.assertIn("blocked 1", open(os.path.join(board, "switch.data")).read())
        finally:
            rex("kill", sess, check=False)
            relay.terminate()
            relay.wait()

    @unittest.skipUnless(rex_bin(), "rex is not installed")
    def test_open_rex_window(self):
        """A Rex block as a desk window: its screen shows, typing reaches it, its status marks the frame."""
        d = self.d
        sess = f"rsmirror{os.getpid() % 10000}"
        rex("new", sess, "--", "bash", "--norc")
        try:
            time.sleep(0.4)
            rex("send", "-s", sess, f"clear; echo hello-from-rex; . {HERE}/st.sh; st working app=cargo 'msg=Linking'\n")
            wid = d.ipc_json("open_rex", block="shell", session=sess, w=60, h=12)["id"]
            self.assertTrue(wait(lambda: "hello-from-rex" in d.ipc("terminal_read", window_id=wid)))
            head = wait(lambda: d.ipc_json("terminal_status", id=wid).get("headline"))
            self.assertEqual((head or {}).get("app"), "cargo")
            d.ipc("terminal_write", window_id=wid, text="echo typed-in-desk\r")
            self.assertTrue(wait(lambda: "typed-in-desk" in rex("capture", "-s", sess, "--trim")))
            self.assertIn(f"Rex: shell in {sess}", d.ipc_json("describe", id=wid)["title"])
        finally:
            rex("kill", sess, check=False)


if __name__ == "__main__":
    unittest.main()
