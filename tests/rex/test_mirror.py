"""A desk watching its own Rex tab must not become its own blocked child."""
import os
from pathlib import Path
import sys
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from rexdesk import Desk, rex_bin


@unittest.skipUnless(rex_bin(), "requires Rex")
class Mirror(unittest.TestCase):
    def test_self_mirror(self):
        with Desk(f"self{os.getpid()}", backend="rex", cols=90, rows=28) as d:
            d.ipc("desk_status", id="job", state="blocked", kind="question", msg="Which way is up?")
            wid = d.ipc_json("open_rex", session=d.session, block="shell", w=58, h=12)["id"]
            deadline = time.monotonic() + 6
            while "File" not in d.ipc("terminal_read", window_id=wid):
                self.assertLess(time.monotonic(), deadline, "mirror did not display the desk")
                time.sleep(.1)
            time.sleep(1.2)  # allow a full status poll
            self.assertEqual(d.ipc_json("terminal_status", id=wid)["records"], [])
            d.ipc("desk_status", id="job", state="clear")
            records = d.status()
            self.assertEqual([r["state"] for r in records], ["idle"], records)
