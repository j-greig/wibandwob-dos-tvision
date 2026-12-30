#!/usr/bin/env python3
"""Run a private WibWob-DOS desk for an agent or a test, in Rex when it is there, else in tmux.

    from rexdesk import Desk
    with Desk("mytest", cols=120, rows=36) as d:      # backend: rex if `rex` is on PATH, else tmux
        d.ipc("open_terminal", title="build")
        d.keys("echo hi\\r")                           # the person typing (one key per write in tmux)
        print(d.capture())                            # the screen as text; capture("vt") keeps colour
        d.png("/tmp/shot.png")                        # the screen as a PNG (tools/ansi_to_png.py)
        print(d.status())                             # the desk's OSC 7501 records, as the terminal holds them

    python3 tools/rexdesk.py up NAME [--backend rex|tmux] [--resume] [--listen] [--cols N --rows N] [-- CMD...]
    python3 tools/rexdesk.py trust                  print a Rex trust rule for this checkout
    python3 tools/rexdesk.py ipc NAME CMD [k=v ...]
    python3 tools/rexdesk.py look NAME [-o out.png]   screen text, PNG and status
    python3 tools/rexdesk.py down NAME

Why Rex: ids never change and are never reused, so there is no shared socket name to collide on and
no `pkill -f` pattern that hits another agent's desk; `rex capture --format=vt` keeps trailing coloured
cells (tmux needs -N); a person can watch the desk appear as a labelled tab on the Mac or the phone; and
the terminal itself reads the desk's OSC 7501 status (block method program_status), which tmux drops.

Backends:
  rex   one Rex session per desk, labelled wwdos-NAME; the desk is its first block.
  tmux  tmux -L NAME, its own server, as tests/resident/resident_lib.py does.
  pty   a pty in this process; no screen capture, but every byte the desk writes is kept, so
        status() parses OSC 7501 from the stream itself (tests, CI without Rex or with tmux only).
Each desk has its own WWDOS_HOME, socket (/tmp/wibwob_NAME.sock), no boot screen, no sleep, no restore.
Docs: docs/rex.md.
"""
from __future__ import annotations

import base64
import json
import os
import re
import shlex
import shutil
import socket
import subprocess
import sys
import threading
import time

import deskipc

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_BIN = next((p for p in (os.environ.get("WWDOS_BIN"),
                                os.path.join(ROOT, "build-glitch", "app", "wwdos"),
                                os.path.join(ROOT, "build", "app", "wwdos")) if p and os.path.exists(p)),
                   os.path.join(ROOT, "build", "app", "wwdos"))


# Rex saves --env in the terminal record. Only persist desk launch preferences,
# never a caller's entire environment, API keys or the terminal resume token.
REX_PREFERENCES = ("WIBWOB_INSTANCE", "WWDOS_HOME", "WWDOS_RESTORE", "WWDOS_BOOT",
                   "WWDOS_SLEEP_MS", "WWDOS_MIDI", "WWDOS_SOUND_OUT", "WWDOS_TR808_AUDIO",
                   "WWDOS_THEME", "WWDOS_STATUS_OSC", "WWDOS_TOUCH_PAN")


def trust_rule(binary=DEFAULT_BIN):
    exe = json.dumps(os.path.realpath(binary), ensure_ascii=False)
    cwd = json.dumps(os.path.realpath(ROOT), ensure_ascii=False)
    return f'rex.set("resume.trust.wwdos", {{ command = {{ {exe} }}, dir = {cwd} }})'


def rex_bin() -> str | None:
    return shutil.which("rex") or (os.path.expanduser("~/.local/bin/rex")
                                  if os.path.exists(os.path.expanduser("~/.local/bin/rex")) else None)


def rex(*args: str, check: bool = True, input: str | None = None) -> str:
    r = subprocess.run([rex_bin() or "rex", *args], capture_output=True, text=True, input=input or "")
    if check and r.returncode != 0:
        raise RuntimeError(f"rex {' '.join(args)}: {r.stderr.strip() or r.stdout.strip()}")
    return r.stdout


# ---------------------------------------------------------------- OSC 7501 in a byte stream

OSC7501 = re.compile(rb"\x1b\]7501;([^\x07\x1b]*)(?:\x07|\x1b\\)")


def parse_7501(body: str) -> dict | None:
    """One report body -> dict (msg/title decoded), None when it is not a report."""
    rec: dict = {}
    for pair in body.split(":"):
        k, eq, v = pair.partition("=")
        if eq:
            rec[k.strip()] = v.strip()
    if rec.get("state") not in ("idle", "working", "done", "blocked", "error", "clear"):
        return None
    for k in ("msg", "title"):
        if k in rec:
            raw = rec[k] + "=" * (-len(rec[k]) % 4)
            rec[k] = base64.b64decode(raw).decode("utf-8", "replace")
    return rec


def records_from_stream(data: bytes) -> list[dict]:
    """Applies every OSC 7501 report in data in order, as a terminal would: the records left."""
    recs: dict[str, dict] = {}
    for m in OSC7501.finditer(data):
        r = parse_7501(m.group(1).decode("ascii", "replace"))
        if not r:
            continue
        rid = r.get("id", "")
        if r["state"] == "clear":
            recs = {k: v for k, v in recs.items() if rid and not (k == rid or k.startswith(rid + "/"))}
            continue
        recs[rid] = r
    return list(recs.values())


# ---------------------------------------------------------------- the desk

class Desk:
    def __init__(self, name: str, cols: int = 120, rows: int = 36, env: dict | None = None,
                 binary: str | None = None, backend: str = "auto", cmd: list[str] | None = None):
        self.name = name
        self.cols, self.rows = cols, rows
        self.binary = binary or DEFAULT_BIN
        self.sock = f"/tmp/wibwob_{name}.sock"
        self.log = f"/tmp/wibwob_{name}.stderr"
        self.home = f"/tmp/wibwob_{name}.home"
        self.env = {"WWDOS_HOME": self.home, "WWDOS_BOOT": "0", "WWDOS_SLEEP_MS": "0", "WWDOS_RESTORE": "0",
                    "WWDOS_MIDI": "off", "WWDOS_TR808_AUDIO": "0", "WWDOS_SOUND_OUT": "null",
                    "WIBWOB_INSTANCE": name, **(env or {})}
        if backend == "auto":
            backend = os.environ.get("REXDESK_BACKEND") or ("rex" if rex_bin() else "tmux")
        self.backend = backend
        self.cmd = cmd   # a program to run in place of the desk (rexdesk up NAME -- CMD)
        self.session = f"wwdos-{name}"
        self._pty_fd = None
        self._pty_pid = None
        self._buf = bytearray()
        self._reader = None

    # ---- life
    def _shell_cmd(self) -> str:
        extra = " ".join(f"{k}={shlex.quote(v)}" for k, v in self.env.items())
        prog = " ".join(shlex.quote(c) for c in self.cmd) if self.cmd else shlex.quote(self.binary)
        return f"cd {shlex.quote(ROOT)} && {extra} exec {prog} 2>{shlex.quote(self.log)}"

    def start(self, timeout: float = 15.0) -> "Desk":
        if not self.cmd:
            try:
                socket.socket(socket.AF_UNIX, socket.SOCK_STREAM).close()
            except OSError as e:
                raise SystemExit(f"Unix sockets are blocked here ({e}), so tmux and ipc cannot work. A desk still runs, all in "
                                 "one go: python3 tools/tape.py once out.png 'open_cube x=2 y=1 w=40 h=16'")
        self.stop()
        if os.path.exists(self.sock):
            os.unlink(self.sock)
        if self.backend == "rex":
            prefs = []
            if not self.cmd:
                for key in REX_PREFERENCES:
                    if key in self.env:
                        prefs.extend(["--env", f"{key}={self.env[key]}"])
            rex("new", self.session, "--window", "desk", *prefs, "--", "sh", "-c", self._shell_cmd())
            self.block = self._first_block()
            rex("block", "call", "-s", self.session, "-b", self.block, "resize",
                json.dumps({"columns": self.cols, "rows": self.rows}), check=False)
        elif self.backend == "tmux":
            subprocess.run(["tmux", "-L", self.name, "new-session", "-d", "-s", self.name, "-x", str(self.cols),
                            "-y", str(self.rows), self._shell_cmd()], check=True)
        elif self.backend == "pty":
            import pty, fcntl, termios, struct
            pid, fd = pty.fork()
            if pid == 0:
                os.environ["TERM"] = "xterm-256color"
                os.execvp("sh", ["sh", "-c", self._shell_cmd()])
            fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", self.rows, self.cols, 0, 0))
            self._pty_pid, self._pty_fd = pid, fd
            self._reader = threading.Thread(target=self._read_pty, daemon=True)
            self._reader.start()
        else:
            raise ValueError(f"unknown backend {self.backend}")
        if self.cmd:
            return self
        t0 = time.time()
        while time.time() - t0 < timeout:
            try:
                if self.ipc("get_canvas_size"):
                    return self
            except OSError:
                pass
            time.sleep(0.01)
        raise RuntimeError(f"desk {self.name} did not answer on {self.sock} ({self.backend}); see {self.log}")

    def listen(self) -> str:
        """Show Rex status in a terminal whose lifetime owns the relay."""
        canvas = self.ipc_json("get_canvas_size")
        width, height = canvas["width"], canvas["height"] - 1
        if width >= 100 and height >= 20:
            self.ipc("open_scramble")
            width -= 40
        command = shlex.join([os.path.join(ROOT, "tools/rex/switchboard.sh"), "--terminal", self.sock])
        reply = self.ipc_json("open_terminal", title="Rex", x=0, y=0, w=min(92, width),
                              h=min(26, height), exec="exec " + command)
        return reply["id"]

    def _read_pty(self):
        while True:
            try:
                b = os.read(self._pty_fd, 65536)
            except OSError:
                return
            if not b:
                return
            self._buf.extend(b)

    def _first_block(self) -> str:
        out = json.loads(rex("block", "ls", "-s", self.session, "--json"))
        return out["blocks"][0]["block_id"]

    def stop(self):
        if self.backend == "rex":
            rex("kill", self.session, check=False)
        elif self.backend == "tmux":
            r = subprocess.run(["tmux", "-L", self.name, "kill-server"], stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL)
            if r.returncode == 0:
                self._wait_gone()
        elif self.backend == "pty" and self._pty_pid:
            import signal
            try:
                os.kill(self._pty_pid, signal.SIGHUP)
                for _ in range(50):
                    if os.waitpid(self._pty_pid, os.WNOHANG)[0]:
                        break
                    time.sleep(0.05)
                else:
                    os.kill(self._pty_pid, signal.SIGKILL)
                    os.waitpid(self._pty_pid, 0)
            except (ProcessLookupError, ChildProcessError):
                pass
            self._pty_pid = None
            try:
                os.close(self._pty_fd)
            except OSError:
                pass

    def _wait_gone(self, timeout: float = 3.0):
        """kill-server answers before the server and the desk have ended: a desk started under the same name in that
        moment fails, or loses its socket file to the old one. A desk with a dialog open ignores the hangup: it is
        left after the timeout."""
        t0 = time.time()
        while time.time() - t0 < timeout:
            said = subprocess.run(["tmux", "-L", self.name, "ls"], capture_output=True, text=True).stderr
            if ("no server running" in said or "error connecting" in said) and not deskipc.alive(self.sock):
                return
            time.sleep(0.01)

    def __enter__(self):
        return self.start()

    def __exit__(self, *exc):
        self.stop()

    # ---- the socket
    def ipc(self, cmd: str, timeout: float = 5.0, **kv) -> str:
        return deskipc.call(self.sock, cmd, timeout=timeout, **kv)

    def ipc_json(self, cmd: str, **kv):
        return json.loads(self.ipc(cmd, **kv))

    # ---- the person
    def keys(self, text: str):
        """Types text as the person. In tmux each key is its own write (three in one read are a paste)."""
        if self.backend == "rex":
            rex("send", "-s", self.session, "-b", self.block, text)
        elif self.backend == "tmux":
            for ch in text:
                subprocess.run(["tmux", "-L", self.name, "send-keys", "-t", self.name, "-l", ch], check=True)
        else:
            for ch in text:
                os.write(self._pty_fd, ch.encode())
                time.sleep(0.005)

    def write(self, data: str):
        """Sends bytes in one write, as a paste, a phone's compose drawer or a mouse report arrives."""
        if self.backend == "rex":
            rex("block", "call", "-s", self.session, "-b", self.block, "write", json.dumps({"data": data}), input="")
        elif self.backend == "tmux":
            subprocess.run(["tmux", "-L", self.name, "send-keys", "-t", self.name, "-l", data], check=True)
        else:
            os.write(self._pty_fd, data.encode())

    # ---- the screen
    def capture(self, fmt: str = "text") -> str:
        if self.backend == "rex":
            return rex("capture", "-s", self.session, "-b", self.block, f"--format={fmt}")
        if self.backend == "tmux":
            args = ["tmux", "-L", self.name, "capture-pane", "-p", "-t", self.name]
            if fmt == "vt":
                args += ["-e", "-N"]
            return subprocess.run(args, capture_output=True, text=True).stdout
        raise RuntimeError("the pty backend keeps the byte stream, not a screen: use raw()")

    def raw(self) -> bytes:
        return bytes(self._buf)

    def png(self, path: str) -> str:
        vt = self.capture("vt")
        tmp = path + ".ans"
        with open(tmp, "w") as f:
            f.write(vt)
        subprocess.run([sys.executable, os.path.join(ROOT, "tools", "ansi_to_png.py"), tmp, "-o", path],
                       check=True, capture_output=True)
        os.unlink(tmp)
        return path

    # ---- OSC 7501: what the terminal holds about the desk
    def status(self) -> list[dict]:
        if self.backend == "rex":
            out = rex("block", "call", "-s", self.session, "-b", self.block, "program_status")
            return json.loads(out).get("records", [])
        if self.backend == "pty":
            return records_from_stream(self.raw())
        # tmux drops OSC 7501: ask the desk what it wrote
        return json.loads(self.ipc("desk_status")).get("records", [])


# ---------------------------------------------------------------- CLI

def main(argv: list[str]) -> int:
    if argv == ["trust"]:
        print(trust_rule())
        return 0
    if len(argv) < 2 or argv[0] not in ("up", "ipc", "look", "down", "status"):
        print(__doc__)
        return 2
    verb, name, rest = argv[0], argv[1], argv[2:]
    backend, cols, rows, cmd, out = "auto", 120, 36, None, f"/tmp/wwdos_{argv[1]}.png"
    if "--" in rest:
        cmd = rest[rest.index("--") + 1:]
        rest = rest[:rest.index("--")]
    it = iter(rest)
    args = []
    resume = listen = False
    for a in it:
        if a == "--backend": backend = next(it)
        elif a == "--resume" and verb == "up": resume = True
        elif a == "--listen" and verb == "up": listen = True
        elif a == "--cols": cols = int(next(it))
        elif a == "--rows": rows = int(next(it))
        elif a == "-o": out = next(it)
        else: args.append(a)
    if verb in ("up", "down"):
        # a desk outlives this process (rex, tmux): the backend is remembered next to the socket
        state = f"/tmp/wibwob_{name}.rexdesk"
        if verb == "down":
            b = open(state).read().strip() if os.path.exists(state) else backend
            Desk(name, backend=b).stop()
            if os.path.exists(state):
                os.unlink(state)
            return 0
        d = Desk(name, cols=cols, rows=rows, backend=backend, cmd=cmd)
        if (resume or listen) and (d.backend != "rex" or cmd):
            print("--resume and --listen require a Rex desk", file=sys.stderr)
            return 2
        if resume:
            d.env["WWDOS_RESTORE"] = "1"
        d.start()
        if listen:
            try:
                d.listen()
            except Exception:
                d.stop()
                raise
        open(state, "w").write(d.backend)
        print(json.dumps({"name": name, "backend": d.backend, "socket": d.sock,
                          "session": d.session if d.backend == "rex" else name}))
        return 0
    state = f"/tmp/wibwob_{name}.rexdesk"
    d = Desk(name, backend=open(state).read().strip() if os.path.exists(state) else backend)
    if d.backend == "rex":
        d.block = d._first_block()
    if verb == "ipc":
        kv = dict(a.split("=", 1) for a in args[1:])
        print(d.ipc(args[0], **kv))
    elif verb == "status":
        print(json.dumps(d.status(), indent=1))
    elif verb == "look":
        print(d.capture())
        print(d.png(out))
        print(json.dumps(d.status(), indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
