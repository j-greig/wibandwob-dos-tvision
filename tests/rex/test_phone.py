#!/usr/bin/env python3
"""The desk on a phone-sized screen (46x30, a phone in portrait in Rex for iOS).

A phone's compose drawer sends a whole line in one write, which arrives as a paste; a touch is a
mouse report with no Alt key. Runs on the pty backend, and on Rex when it is installed.
"""
import os
import sys
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
from rexdesk import Desk, rex_bin  # noqa: E402


def wait(pred, timeout=5.0, every=0.1):
    end = time.time() + timeout
    while time.time() < end:
        v = pred()
        if v:
            return v
        time.sleep(every)
    return None


def backends():
    want = os.environ.get("PHONE_BACKENDS")
    if want:
        return want.split(",")
    return ["pty"] + (["rex"] if rex_bin() else [])


class Phone(unittest.TestCase):
    def run_backend(self, backend):
        name = f"phone{backend}{os.getpid() % 10000}"
        with Desk(name, cols=46, rows=30, backend=backend) as d:
            # compose: one write of a whole line types into the editor
            eid = d.ipc_json("create_window", type="text_editor", x=2, y=2, w=24, h=8)["id"]
            time.sleep(0.3)
            d.write("hello from the phone")
            got = wait(lambda: d.ipc_json("window_text", id=eid)["lines"][:1] == ["hello from the phone"])
            self.assertTrue(got, d.ipc_json("window_text", id=eid))

            # touch: a plain drag on bare desk pans the camera (no Alt on a phone)
            d.write("\x1b[<0;35;20M")
            for i in range(1, 11):
                d.write(f"\x1b[<32;{35 - i};{20 - i // 2}M")
                time.sleep(0.02)
            d.write("\x1b[<0;25;15m")
            pan = wait(lambda: (lambda p: p if p["x"] == 10 and p["y"] == 5 else None)(d.ipc_json("pan_state")))
            self.assertTrue(pan, d.ipc_json("pan_state"))

            if backend != "pty":
                # the menus and the keys stay readable: no face over Help, no indicator over a key
                screen = d.capture().splitlines()
                self.assertIn("Help", screen[0])
                self.assertNotIn("LLM", screen[-1])

    @unittest.skipUnless(rex_bin(), "requires Rex capture")
    def test_status_row(self):
        for cols in (80, 85, 120):
            with self.subTest(cols=cols), Desk(f"keys{os.getpid()}{cols}", backend="rex", cols=cols) as d:
                d.ipc("pan_to", x=5, y=1)
                time.sleep(.25)
                row = d.capture().splitlines()[-1]
                self.assertIn("Alt-F3 Close", row)
                self.assertIn("F8 Scramble", row)
                if cols == 120:
                    self.assertIn("PAN 5,1", row)
                    self.assertIn("API", row)

    def test_backends(self):
        for b in backends():
            with self.subTest(backend=b):
                self.run_backend(b)


if __name__ == "__main__":
    unittest.main()
