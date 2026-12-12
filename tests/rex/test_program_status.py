#!/usr/bin/env python3
"""OSC 7501 both ways (docs/program-status.md).

Out: the desk reports its own state to the terminal it runs in, and a desk terminal's status
bubbles up as a child record. In: a desk terminal reads its programs' reports into its frame,
describe, terminal_status and the Feed.

    python3 tests/rex/test_program_status.py            # pty backend (no Rex needed), plus Rex when on PATH
    REXDESK_BACKENDS=rex python3 tests/rex/test_program_status.py
    WWDOS_BIN=build-glitch/app/wwdos ...

The pty backend parses the bytes the desk wrote; the Rex backend asks Rex itself (block method
program_status), so it checks what Rex's tab and session picker show.
"""
import json
import os
import sys
import time
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from rexdesk import Desk, rex_bin  # noqa: E402

ST = os.path.join(os.path.dirname(__file__), "st.sh")


def wait(pred, timeout=5.0, every=0.1):
    t0 = time.time()
    while time.time() - t0 < timeout:
        v = pred()
        if v:
            return v
        time.sleep(every)
    return pred()


def backends():
    want = os.environ.get("REXDESK_BACKENDS")
    if want:
        return want.split(",")
    return ["pty"] + (["rex"] if rex_bin() else [])


class ProgramStatus(unittest.TestCase):
    def run_backend(self, backend):
        name = f"pst{backend}{os.getpid() % 10000}"
        with Desk(name, cols=100, rows=30, backend=backend) as d:
            root = lambda: next((r for r in d.status() if not r.get("id")), None)
            r = wait(lambda: root())
            self.assertIsNotNone(r, "the desk reported no root record")
            self.assertEqual(r["state"], "idle")
            self.assertEqual(r.get("app"), "wibwob")

            # a terminal in the desk: its program reports blocked, the window reads it
            tid = d.ipc_json("open_terminal", x=1, y=1, w=70, h=12, title="build")["id"]
            time.sleep(0.8)
            d.ipc("terminal_write", window_id=tid,
                  text=f". {ST}; st blocked kind=permission app=terraform 'msg=Apply 3 changes?'\n")
            got = wait(lambda: d.ipc_json("terminal_status", id=tid).get("headline"))
            self.assertTrue(got, "the terminal window read no report")
            self.assertEqual(got["state"], "blocked")
            self.assertEqual(got["app"], "terraform")
            self.assertEqual(got["sentence"], "terraform is waiting for permission: Apply 3 changes?")
            desc = d.ipc_json("describe", id=tid)["state"]
            self.assertIn("terraform is waiting for permission", desc)
            acts = d.ipc_json("acts", limit=200)["acts"]
            self.assertTrue(any(a["actor"] == "terraform" and a["result"] == "program status" for a in acts),
                            "the Feed has no act for the report")

            # ... and the desk passes it up to its own terminal: root blocked, child w<id>
            def bubbled():
                recs = {x.get("id", ""): x for x in d.status()}
                return recs if recs.get("", {}).get("state") == "blocked" and tid in recs else None
            recs = wait(bubbled)
            self.assertTrue(recs, f"the desk did not pass the blocked status up: {d.status()}")
            self.assertEqual(recs[tid].get("app"), "terraform")
            self.assertIn("Apply 3 changes?", recs[""]["msg"])

            # Strip the leading ESC ] before printing. %q escapes punctuation
            # differently in bash and zsh, and replaying the OSC would hide it.
            d.ipc("terminal_write", window_id=tid,
                  text="printf '\\033]7501;?\\033\\\\'; read -rs -t 1 -d '\\' r; printf 'reply=%s\\n' \"${r#??}\"\n")
            text = wait(lambda: "7501;?:states=idle" in d.ipc("terminal_read", window_id=tid), timeout=3)
            self.assertTrue(text, "no feature detection reply: " + d.ipc("terminal_read", window_id=tid))

            # clear: everything goes, the desk is idle again
            d.ipc("terminal_write", window_id=tid, text="st clear\n")
            self.assertTrue(wait(lambda: not d.ipc_json("terminal_status", id=tid)["records"]))
            self.assertTrue(wait(lambda: (root() or {}).get("state") == "idle"))

            # desk_status: a show reports done; the person's key marks it seen
            d.ipc("desk_status", id="show", state="done", msg="The show finished")
            self.assertTrue(wait(lambda: (root() or {}).get("state") == "done"))
            self.assertIn("The show finished", root()["msg"])
            self.assertTrue(d.ipc("desk_status", state="working").startswith("err"))

    def test_resume_report(self):
        # OSC 7577: with a token in its environment the desk tells the terminal how to start it again.
        import base64, hashlib, re
        token = "test-token-0123456789abcdef"
        name = f"psr{os.getpid() % 10000}"
        with Desk(name, cols=100, rows=30, backend="pty", env={"OSC7577_TOKEN": token}) as d:
            pat = re.compile(rb"\x1b\]7577;([^\x1b\x07]*)\x1b\\")
            m = wait(lambda: pat.search(d.raw()))
            self.assertTrue(m, "the desk sent no OSC 7577 report")
            body, mac = m.group(1).decode().rsplit(":mac=", 1)
            self.assertEqual(mac, hashlib.sha256((body + ":" + token).encode()).hexdigest())
            kv = dict(p.split("=", 1) for p in body.split(":"))
            self.assertEqual(set(kv), {"pid", "time", "argv", "cwd"})
            argv0 = base64.b64decode(kv["argv"]).decode()
            self.assertTrue(os.path.isabs(argv0) and os.path.basename(argv0) == "wwdos", argv0)
            self.assertEqual(base64.b64decode(kv["cwd"]).decode(), os.getcwd())
            self.assertLess(abs(int(kv["time"]) - time.time()), 30)

    def test_backends(self):
        for b in backends():
            with self.subTest(backend=b):
                self.run_backend(b)


if __name__ == "__main__":
    unittest.main()
