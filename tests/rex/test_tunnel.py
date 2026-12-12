"""Loopback integration with a real Rex server, desk PTY and forwarded Unix socket."""
from contextlib import contextmanager
import importlib.util
import json
import os
from pathlib import Path
import select
import socket
import subprocess
import sys
import time
import unittest
from urllib.request import urlopen, Request

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from rexdesk import Desk, rex, rex_bin
from isolated_rex import isolated_rex


def port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def tunnel(name, *args):
    return [sys.executable, "-u", str(ROOT / "tools/rex/desk_tunnel.py"), name,
            "-S", os.environ["REX_SERVER"], "--local-name", name + "near", *args]


@contextmanager
def connected(name, *args):
    p = subprocess.Popen(tunnel(name, *args), stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log = b""
    try:
        until = time.monotonic() + 25
        while b"Ctrl-C closes" not in log:
            if time.monotonic() > until or p.poll() is not None:
                raise RuntimeError(log.decode())
            if select.select([p.stdout], [], [], .25)[0]:
                log += os.read(p.stdout.fileno(), 4096)
        yield Desk(name + "near", backend="pty")
    finally:
        p.terminate()
        p.wait(timeout=8)
        p.stdout.close()


@unittest.skipUnless(rex_bin(), "requires Rex")
class Tunnels(unittest.TestCase):
    def test_socket_and_reconnect(self):
        with isolated_rex(), Desk(f"far{os.getpid()}", backend="rex") as d:
            for _ in range(2):
                with connected(d.name, "--no-api") as near:
                    self.assertEqual(near.ipc("get_canvas_size"), d.ipc("get_canvas_size"))
                self.assertFalse(os.path.lexists(near.sock))
            self.assertFalse(any(b.get("creator_name") == "com.superlogical.tunnel"
                                 for b in json.loads(rex("block", "ls", "-s", d.session, "--json"))["blocks"]))

    def test_dead_socket(self):
        name = f"dead{os.getpid()}"
        with isolated_rex(), Desk(name, backend="rex", cmd=["sleep", "15"]):
            result = subprocess.run(tunnel(name, "--no-api", "--timeout", "1"),
                                    capture_output=True, timeout=6)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(b"did not become ready", result.stderr)
            self.assertNotIn(b"Ctrl-C closes", result.stdout)
            self.assertFalse(os.path.lexists(Desk(name + "near").sock))

    @unittest.skipUnless(importlib.util.find_spec("fastapi_mcp"), "requires tools/api_server/requirements.txt")
    def test_api_state_and_events(self):
        with isolated_rex(), Desk(f"web{os.getpid()}", backend="rex") as d:
            local, remote = port(), port()
            base = f"http://127.0.0.1:{local}"
            with connected(d.name, "--api-port", str(remote), "--local-port", str(local)) as near:
                near.ipc("open_primer", path="modules/example-primers/primers/wibwob-faces.txt",
                         x=3, y=2, w=34, h=20, title="Twins")
                with urlopen(base + "/state", timeout=4) as response:
                    self.assertEqual(json.load(response)["windows"][0]["title"], "Twins")
                with urlopen(base + "/events", timeout=4) as events:
                    self.assertIn(b"show events", events.readline())
                    req = Request(base + "/events/mark", data=b'{"label":"hill"}',
                                  headers={"Content-Type": "application/json"})
                    with urlopen(req, timeout=4) as response:
                        self.assertEqual(response.status, 200)
                    self.assertTrue(any(b"hill" in events.readline() for _ in range(8)))


if __name__ == "__main__":
    unittest.main()
