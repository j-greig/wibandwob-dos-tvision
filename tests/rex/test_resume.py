"""Desk state after a hangup, independent of Rex's trust settings."""
import os
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from rexdesk import Desk


class Resume(unittest.TestCase):
    def test_primers(self):
        name = f"resume{os.getpid()}"
        with tempfile.TemporaryDirectory() as home:
            env = {"WWDOS_HOME": home, "WWDOS_RESTORE": "1", "WWDOS_MIND_CMD": "/usr/bin/false"}
            art = Path(home, "a primer.txt")
            art.write_text("THE SYMBIENTS\n")
            gone = Path(home, "gone.txt")
            gone.write_text("temporary\n")
            bounds = dict(x=4, y=2, w=36, h=12)
            with Desk(name, backend="pty", env=env) as d:
                d.ipc("open_primer", path=art, title="Twins", **bounds)
                d.ipc("open_primer", path=gone, title="Temporary", **bounds)
            gone.unlink()
            with Desk(name, backend="pty", env=env) as d:
                saved = {r["title"]: r for r in d.ipc_json("get_self")["restored"]}
                self.assertTrue(saved["Twins"]["to"], saved)
                self.assertFalse(saved["Temporary"]["to"])
                self.assertIn("primer", saved["Temporary"]["reason"])
                win = next(w for w in d.ipc_json("get_state")["windows"] if w["id"] == saved["Twins"]["to"])
                self.assertEqual(win["type"], "frame_player")
                self.assertEqual({k: win[k] for k in bounds}, bounds)
                self.assertIn(b"THE SYMBIENTS", d.raw())


if __name__ == "__main__":
    unittest.main()
