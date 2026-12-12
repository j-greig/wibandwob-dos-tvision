"""Both Switchboard renderers must display pre-existing questions."""
import os
from pathlib import Path
import sys
import time
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from rexdesk import Desk, rex, rex_bin
from isolated_rex import isolated_rex


@unittest.skipUnless(rex_bin(), "requires Rex")
class Switchboard(unittest.TestCase):
    def exercise(self, *args):
        with isolated_rex():
            rex("new", "garden", "--", "bash", "--norc")
            rex("send", "-s", "garden",
                f". '{ROOT}/tests/rex/st.sh'; st blocked kind=question app=seed 'msg=Plant?'\r")
            cmd = [str(ROOT / "tools/rex/switchboard.sh"), *args, "/tmp/no-desk-" + str(os.getpid())]
            # A Rex session can outlive its program. Check the exit status
            # from inside the block before tearing down the session.
            cmd = ["sh", "-c", '"$@" && echo BOARD_FINISHED; sleep 6', "sh", *cmd]
            with Desk(f"board{os.getpid()}", backend="rex", cmd=cmd) as board:
                def expect(text):
                    deadline = time.monotonic() + 8
                    while text not in (screen := board.capture()):
                        self.assertLess(time.monotonic(), deadline, screen)
                        time.sleep(.15)
                expect("Plant?")
                # Let the deck start its watch timer before the live change.
                time.sleep(.6)
                rex("send", "-s", "garden", "st clear\r")
                expect("nothing is waiting")
                self.assertNotIn("Plant?", "\n".join(board.capture().splitlines()[:12]))
                board.keys("q" if args else "\x1b")
                expect("BOARD_FINISHED")

    def test_desk_owns_relay(self):
        with isolated_rex(), Desk(f"listen{os.getpid()}", backend="rex") as d:
            rex("new", "garden", "--", "bash", "--norc")
            rex("send", "-s", "garden",
                f". '{ROOT}/tests/rex/st.sh'; st blocked kind=question app=seed 'msg=Plant?'\r")
            wid = d.listen()
            deadline = time.monotonic() + 8
            while "Plant?" not in d.ipc("terminal_read", window_id=wid):
                self.assertLess(time.monotonic(), deadline)
                time.sleep(.1)
            self.assertIn("Plant?", d.ipc("rex_world"))
            d.ipc("close_window", id=wid)
            self.assertFalse(any(w["id"] == wid for w in d.ipc_json("get_state")["windows"]))
            rex("send", "-s", "garden", "st done app=seed 'msg=Planted!'\r")
            time.sleep(.7)
            self.assertIn("Planted!", rex("block", "call", "-s", "garden", "-b", "shell", "program_status"))
            self.assertNotIn("Planted!", d.ipc("rex_world"))

    def test_terminal(self):
        self.exercise("--terminal")

    @unittest.skipUnless((ROOT / "modules-private/works/screens/switchboard/switchboard.deck").exists()
                         and (ROOT / "build-works/works").exists(), "optional Works is absent")
    def test_works(self):
        self.exercise()


if __name__ == "__main__":
    unittest.main()
