"""Two independent native desks exchanging the same deltas used by the room bridge."""
import os
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from rexdesk import Desk
from room.state_diff import apply_delta_to_ipc, compute_delta, windows_from_state


class Cameras(unittest.TestCase):
    def test_share_art_across_cameras(self):
        def windows(d):
            return windows_from_state(d.ipc_json("get_state"))

        def visitor(label, width):
            return Desk(f"cam{label}{os.getpid()}", cols=width, rows=28, backend="auto",
                        env={"WWDOS_THEME": "ega"})

        with visitor("a", 85) as a, visitor("b", 65) as b:
            a.ipc("pan_to", x=5, y=1)
            b.ipc("pan_to", x=18, y=3)
            a.ipc("open_primer", path="modules/example-primers/primers/wibwob-faces.txt",
                  title="Two visitors", colour="cyan", ink=0, x=23, y=5, w=34, h=18)
            before = windows(a)
            ids = {}
            apply_delta_to_ipc(b.sock, compute_delta({}, before), ids)
            self.assertEqual(windows(b), before)
            a.ipc("pan_to", x=26, y=5)
            self.assertIsNone(compute_delta(before, windows(a)))
            self.assertEqual(b.ipc_json("get_state")["pan"], {"x": 18, "y": 3})
            a.ipc("move_window", id=next(iter(before)), x=-24, y=-3)
            apply_delta_to_ipc(b.sock, compute_delta(before, windows(a)), ids)
            win = b.ipc_json("get_state")["windows"][0]
            self.assertEqual((win["x"], win["y"]), (-16, -1))
            b.ipc("pan_home")
            self.assertEqual(windows(a), windows(b))
            self.assertEqual(next(iter(windows(b).values()))["x"], 2)


if __name__ == "__main__":
    unittest.main()
