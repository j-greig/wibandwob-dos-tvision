"""Helpers for the resident input tests: a private desktop instance, its socket, and a person.

Each Desk runs one wwdos instance in its own tmux server (tmux -L <name>) with its own
IPC socket (/tmp/wibwob_<name>.sock), so a test never touches another session's desktop.
The person's input goes in through tmux (keys, and xterm SGR mouse sequences), the way a
keyboard and mouse reach the app; the resident's goes through the socket.
"""

import json
import os
import shlex
import shutil
import socket
import subprocess
import sys
import time
import traceback

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(REPO, "tools"))
import deskipc  # noqa: E402

DEFAULT_BIN = next((p for b in ("build-resident", "build") if os.path.exists(p := os.path.join(REPO, b, "app", "wwdos"))), "build/app/wwdos")
SYS_PATH = "/usr/bin:/bin:/usr/sbin:/sbin"
# A desktop that cannot reach a model: no claude CLI on PATH and no key.
NO_LLM = {"PATH": SYS_PATH, "ANTHROPIC_API_KEY": ""}

FAKE_CLAUDE = r"""#!/bin/sh
# A stand-in for the claude CLI: says it is logged in, logs each call, answers with a canned reply.
if [ "$1" = "auth" ]; then echo '{"loggedIn": true, "email": "test@example.invalid", "authMethod": "test"}'; exit 0; fi
for a in "$@"; do printf '%s\n' "<$a>"; done > "$FAKE_DIR/args.txt"
cat "$FAKE_DIR/reply.txt"
"""


def wait(cond, timeout=10.0, step=0.1):
    """Ask cond until it answers something true (returned) or the time is up (None)."""
    t0 = time.time()
    while time.time() - t0 < timeout:
        v = cond()
        if v:
            return v
        time.sleep(step)
    return None


def no_model_env():
    """This shell's PATH without the claude CLI, for a desktop that needs the rest of it."""
    path = ":".join(p for p in os.environ.get("PATH", "").split(":")
                    if not os.path.exists(os.path.join(p, "claude")))
    return {"PATH": path, "ANTHROPIC_API_KEY": ""}


class FakeClaude:
    """A stand-in claude CLI in a directory of its own; env puts it first on a desktop's PATH."""
    def __init__(self, name, script=FAKE_CLAUDE):
        self.dir = f"/tmp/wibwob_{name}_fake"
        os.makedirs(self.dir, exist_ok=True)
        self.write("claude", script)
        os.chmod(f"{self.dir}/claude", 0o755)
        self.reply("nothing yet\n")
        self.env = {**NO_LLM, "PATH": f"{self.dir}:{SYS_PATH}", "FAKE_DIR": self.dir}

    def write(self, name, text):
        with open(f"{self.dir}/{name}", "w") as f:
            f.write(text)

    def reply(self, text):
        """What the next call answers."""
        self.write("reply.txt", text)

    def args(self):
        """The arguments of the last call, one <...> a line."""
        path = f"{self.dir}/args.txt"
        return open(path).read() if os.path.exists(path) else ""


class Desk:
    def __init__(self, name, binary=None, cols=160, rows=50, env=None):
        self.name = name
        # A private self on disk, no boot screen, no sleep and no restored windows unless a test asks, so a
        # desktop starts with no windows of its own and never writes to ~/.wwdos. WWDOS_WARM=0 keeps Scramble
        # from walking over the screens the suites read (and her tune out of what they hear).
        self.home = f"/tmp/wibwob_{name}.home"
        self.env = {"WWDOS_HOME": self.home, "WWDOS_BOOT": "0", "WWDOS_SLEEP_MS": "0",
                    "WWDOS_RESTORE": "0", "WWDOS_MIDI": "off", "WWDOS_WARM": "0", "WWDOS_TR808_AUDIO": "0", **(env or {})}
        self.binary = binary or os.environ.get("WWDOS_BIN", DEFAULT_BIN)
        self.cols, self.rows = cols, rows
        self.sock = f"/tmp/wibwob_{name}.sock"
        self.log = f"/tmp/wibwob_{name}.stderr"

    # ---------------------------------------------------------------- life
    def start(self, timeout=10.0):
        if not (os.path.isfile(self.binary) and os.access(self.binary, os.X_OK)):
            raise SystemExit(f"no desktop to test at {self.binary}. Build one with tools/cloud_setup.sh, or name yours: WWDOS_BIN=<path to wwdos>")
        if not shutil.which("tmux"):
            raise SystemExit("the tests run the desktop in tmux, which is not installed (tools/cloud_setup.sh does it)")
        self.stop()
        extra = "".join(f"{k}={shlex.quote(v)} " for k, v in self.env.items())
        cmd = (f"cd {REPO} && {extra}WIBWOB_INSTANCE={self.name} "
               f"{self.binary} 2>{self.log}")
        subprocess.run(["tmux", "-L", self.name, "new-session", "-d", "-s", self.name,
                        "-x", str(self.cols), "-y", str(self.rows), cmd], check=True)

        def answers():
            try:
                return self.ipc("get_canvas_size")
            except OSError:
                return None
        if wait(lambda: answers() or not self.alive(), timeout, 0.02) and self.alive():
            return self
        try:
            said = open(self.log, errors="replace").read()[-600:].strip()
        except OSError:
            said = ""
        raise RuntimeError(f"desktop {self.name} did not start ({self.binary})" + (f"\n{said}" if said else ""))

    def quit(self, timeout=10.0):
        """The person chooses Exit (Alt+X); returns True when the app has ended."""
        self.person_keys("M-x")
        return bool(wait(lambda: not self.alive(), timeout))

    def stop(self):
        r = subprocess.run(["tmux", "-L", self.name, "kill-server"],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if r.returncode == 0:   # there was one: give its app the time to let go of the socket
            time.sleep(0.2)
            wait(lambda: not self.answered(), 6, 0.05)

    def answered(self):
        """Somebody still listens on the socket: a desk that is closing may take longer than its terminal."""
        with socket.socket(socket.AF_UNIX) as s:
            try:
                s.connect(self.sock)
            except OSError:
                return False
        return True

    def alive(self):
        r = subprocess.run(["tmux", "-L", self.name, "has-session", "-t", self.name],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return r.returncode == 0

    # ---------------------------------------------------------------- socket
    def ipc(self, cmd, timeout=5.0, **kv):
        return deskipc.call(self.sock, cmd, timeout=timeout, partial=True, **kv)

    def j(self, cmd, **kv):
        r = self.ipc(cmd, **kv)
        try:
            return json.loads(r)
        except json.JSONDecodeError:
            raise AssertionError(f"{cmd} {kv} -> {r!r}")

    def state(self):
        return self.j("get_state")

    def windows(self):
        return {w["id"]: w for w in self.state()["windows"]}

    def focused(self):
        for w in self.state()["windows"]:
            if w.get("focused"):
                return w["id"]
        return None

    def editor(self, x, y, w, h, title="ed"):
        r = self.j("create_window", type="text_editor", x=x, y=y, w=w, h=h, title=title)
        return r["id"]

    def text(self, wid):
        r = self.ipc("window_text", id=wid)
        if r == "err unknown cmd":
            return self.text_on_screen(wid)   # an app without window_text (the unmodified build)
        return json.loads(r)["lines"]

    def text_on_screen(self, wid):
        """The window's text rows as the person sees them (no scrolled-off text)."""
        w = self.windows()[wid]
        rows = self.screen()
        out = []
        for y in range(w["y"] + 2, w["y"] + w["h"]):
            line = rows[y] if y < len(rows) else ""
            out.append(line[w["x"] + 1:w["x"] + w["w"] - 2].rstrip())
        while out and not out[-1]:
            out.pop()
        return out or [""]

    def wait_seqs(self, first, last, timeout=15.0):
        """Wait until every resident item first..last has a result in the log; return them by seq."""
        want = set(range(first, last + 1))
        got = {}
        t0 = time.time()
        while time.time() - t0 < timeout:
            st = self.j("resident_status", since=first - 1, limit=4000)
            for e in st["log"]:
                if e["seq"] in want:
                    got[e["seq"]] = e
            if want <= set(got):
                return got
            time.sleep(0.05)
        raise AssertionError(f"resident items {sorted(want - set(got))[:10]}... not done in {timeout}s")

    def queue(self, cmd, **kv):
        """Queue a resident command and wait for every item it queued; return (reply, log entries by seq)."""
        r = self.ipc(cmd, **kv)
        j = json.loads(r) if r.startswith("{") else {}
        if not j.get("ok"):
            return r, {}
        return j, self.wait_seqs(j["first"], j["last"])

    def wait_text(self, wid, needle, timeout=6.0):
        """Wait until a line of the window holds needle."""
        def holds():
            r = self.ipc("window_text", id=wid)
            return r.startswith("{") and any(needle in l for l in json.loads(r)["lines"])
        return bool(wait(holds, timeout, 0.15))

    # ---------------------------------------------------------------- the person
    def person_text(self, text):
        subprocess.run(["tmux", "-L", self.name, "send-keys", "-t", self.name, "-l", text], check=True)

    def person_type(self, text, gap=0.012):
        """Type like a person: one key per write. Three or more printable keys in one read are
        a paste to Turbo Vision (kbPaste), which the text editor view does not insert."""
        for ch in text:
            self.person_text(ch)
            time.sleep(gap)

    def person_keys(self, *keys):
        subprocess.run(["tmux", "-L", self.name, "send-keys", "-t", self.name, *keys], check=True)

    def person_mouse(self, kind, x, y, button=0):
        """kind: down | up | drag | move. x, y are screen cells (0-based); sent as xterm SGR (1006)."""
        code = {"down": button, "up": button, "drag": 32 + button, "move": 35}[kind]
        end = "m" if kind == "up" else "M"
        self.person_text(f"\x1b[<{code};{x + 1};{y + 1}{end}")

    def console_menu(self, letter):
        """The person chooses an item of Tools > Residents (Alt+T, s, then its letter)."""
        for key in ("M-t", "s"):
            self.person_keys(key)
            time.sleep(0.3)
        self.person_keys(letter)

    def _capture(self, *flags):
        return subprocess.run(["tmux", "-L", self.name, "capture-pane", "-p", "-N", *flags, "-t", self.name],
                              capture_output=True, text=True).stdout

    def screen(self):
        return self._capture().split("\n")

    def screen_with_colours(self):
        """Every cell with its colours (-e keeps the escape sequences)."""
        return self._capture("-e")


class Results:
    def __init__(self):
        self.passed = 0
        self.failed = 0

    def check(self, cond, msg):
        if cond:
            self.passed += 1
            print(f"  PASS: {msg}")
        else:
            self.failed += 1
            print(f"  FAIL: {msg}")
        return cond

    def finish(self):
        print(f"\n{self.passed} passed, {self.failed} failed")
        sys.exit(1 if self.failed else 0)


def run_suite(results, groups, desk=None):
    """Run the groups named on the command line (all without a name), print the count and exit.

    With desk, one desktop is started for every group and must still run at the end. Without it each group
    starts its own, so a group that breaks does not stop the next."""
    names = [g.lower() for g in sys.argv[1:]] or list(groups)
    args = (desk.start(),) if desk else ()
    for g in names:
        try:
            groups[g](*args)
        except Exception as e:  # noqa: BLE001
            traceback.print_exc()
            results.check(False, f"{g}: exception: {e!r}")
            if desk:
                break
    if desk:
        results.check(desk.alive(), "the desktop is still running")
        desk.stop()
    results.finish()
