"""A full server restart with a disposable trust rule and separate server defaults."""
import json
import os
from pathlib import Path
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from rexdesk import Desk, rex, rex_bin, trust_rule
from isolated_rex import isolated_rex


@unittest.skipUnless(rex_bin() and os.geteuid() != 0, "Rex resume requires a non-root server")
class RexRestart(unittest.TestCase):
    def test_trusted_restart(self):
        name = f"restart{os.getpid()}"
        with tempfile.TemporaryDirectory() as home, isolated_rex(
            trust_rule(), WIBWOB_INSTANCE=name + "fallback", WWDOS_HOME=home + "/default",
            WWDOS_BOOT="1", WWDOS_THEME="monochrome"
        ) as restart:
            with Desk(name, backend="rex", env={"WWDOS_HOME": home + "/desk",
                                              "WWDOS_RESTORE": "1", "WWDOS_THEME": "ega"}) as d:
                def trusted_owner():
                    raw = rex("block", "call", "-s", d.session, "-b", d.block, "program_resume_records")
                    return next((r["owner"]["pid"] for r in json.loads(raw)["records"]
                                 if r.get("trusted") and r.get("chosen")), None)

                d.ipc("open_primer", path="modules/example-primers/primers/wibwob-faces.txt",
                      x=1, y=1, w=34, h=20, title="Twins")
                pid = trusted_owner()
                self.assertIsNotNone(pid)
                restart()
                deadline = time.monotonic() + 10
                while time.monotonic() < deadline:
                    try:
                        if d.ipc_json("get_self")["waking"] == 2 and trusted_owner() and d.status():
                            break
                    except (OSError, RuntimeError):
                        pass
                    time.sleep(.1)
                else:
                    self.fail(f"desk did not resume on {d.sock}")
                self.assertNotEqual(pid, trusted_owner())
                self.assertEqual(d.ipc_json("get_self")["home"], home + "/desk")
                self.assertEqual(d.ipc_json("get_state")["theme_variant"], "ega")
                self.assertEqual(d.status()[0]["state"], "idle")
                screen = d.capture()
                self.assertNotIn("BOOT", screen)
                self.assertIn("THE SYMBIENTS", screen)


if __name__ == "__main__":
    unittest.main()
