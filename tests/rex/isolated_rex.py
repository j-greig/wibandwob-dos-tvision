"""Private Rex server for tests that observe all sessions or restart a server."""
from contextlib import contextmanager
import os
from pathlib import Path
import subprocess
import tempfile
import time
from unittest.mock import patch

from rexdesk import rex_bin


@contextmanager
def isolated_rex(config="", **env):
    with tempfile.TemporaryDirectory(prefix="wwrex-", dir="/tmp") as tmp:
        settings = Path(tmp, "init.lua")
        settings.write_text(config)
        endpoint = f"unix://{tmp}/rex.sock"
        cli = rex_bin()
        with patch.dict(os.environ, {"REX_SERVER": endpoint, "REX_BLOCK": ""}):
            def start():
                server = subprocess.Popen(
                    [cli, "server", "run", "--listen", endpoint, "--state-dir", tmp + "/state",
                     "--config", str(settings)],
                    env={**os.environ, "HOME": tmp, **env}, stdin=subprocess.DEVNULL,
                    stdout=subprocess.DEVNULL, stderr=log)
                try:
                    deadline = time.monotonic() + 6
                    while time.monotonic() < deadline and server.poll() is None:
                        if Path(tmp, "rex.sock").exists() and subprocess.run(
                                [cli, "-S", endpoint, "--autostart=false", "whoami", "--json"],
                                capture_output=True, timeout=3).returncode == 0:
                            return server
                        time.sleep(.05)
                    raise RuntimeError("Private Rex server failed: " + Path(log.name).read_text()[-500:])
                except BaseException:
                    server.terminate()
                    server.wait(timeout=10)
                    raise

            def restart():
                nonlocal server
                server.terminate()
                server.wait(timeout=10)
                server = start()

            with Path(tmp, "server.log").open("w") as log:
                server = start()
                try:
                    yield restart
                finally:
                    server.terminate()
                    server.wait(timeout=10)


def wait(pred, timeout=6.0, every=0.1):
    """Ask pred until it answers something true, or once more when the time is up."""
    end = time.time() + timeout
    while time.time() < end:
        v = pred()
        if v:
            return v
        time.sleep(every)
    return pred()


def backends(var):
    """The backends to run: what the environment variable var lists, else the pty and Rex when it is installed."""
    want = os.environ.get(var)
    return want.split(",") if want else ["pty"] + (["rex"] if rex_bin() else [])
