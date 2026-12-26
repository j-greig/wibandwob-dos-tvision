"""The desk's socket, in one place: a command line out, one reply back, and the app hangs up.

    import deskipc
    deskipc.call("/tmp/wibwob_pan.sock", "move_window", id="w1", x=4, y=2)     # -> "ok"
    deskipc.send(sock, "cmd:get_state")                                        # a line already written

Used by the API server, the door, the rooms, the Rex tools, the desk scripts and the tests. Standard library only.
"""
import base64
import glob
import os
import socket
from urllib.parse import quote


def encode(v):
    """One value, percent-encoded: the app splits a line at its blanks."""
    return quote(str(v), safe="")


def line(cmd, /, **kv):
    """One command line; every value is percent-encoded, so it may hold anything."""
    return " ".join([f"cmd:{cmd}"] + [f"{k}={encode(v)}" for k, v in kv.items()])


def api_line(cmd, kv=None, percent=False):
    """The API server's form of a line: only blanks and line ends are escaped, and `content` with blanks travels
    as base64. percent=True escapes % too, so text that holds a %20 of its own survives."""
    parts = [f"cmd:{cmd}"]
    for k, v in (kv or {}).items():
        v = str(v)
        if k == "content" and any(c in v for c in "\n\r "):
            v = "base64:" + base64.b64encode(v.encode("utf-8")).decode("ascii")
        else:
            v = v.replace("%", "%25") if percent else v
            v = v.replace(" ", "%20").replace("\n", "%0A").replace("\r", "%0D")
        parts.append(f"{k}={v}")
    return " ".join(parts)


def connect(sock, timeout=5.0):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.settimeout(timeout)
    try:
        s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 65536)
        s.connect(sock)
    except BaseException:
        s.close()
        raise
    return s


def send(sock, text, timeout=5.0, partial=False, one_line=False, greet=None, errors="replace"):
    """Send one line and return the reply, stripped. Raises OSError when nobody answers.

    partial    a silence of `timeout` ends the reply instead of raising
    one_line   stop at a line end, for a server that keeps the connection open
    greet      called with the socket before the line is sent; a false answer makes the reply None"""
    with connect(sock, timeout) as s:
        if greet and not greet(s):
            return None
        s.sendall((text.rstrip("\n") + "\n").encode())
        got = []
        while True:
            try:
                b = s.recv(65536)
            except socket.timeout:
                if partial:
                    break
                raise
            if not b:
                break
            got.append(b)
            if one_line and b.endswith(b"\n"):
                break
    return b"".join(got).decode("utf-8", errors).strip()


def call(sock, cmd, /, timeout=5.0, partial=False, **kv):
    return send(sock, line(cmd, **kv), timeout=timeout, partial=partial)


def alive(sock, timeout=0.5):
    """True when something listens on the socket."""
    try:
        connect(sock, timeout).close()
        return True
    except OSError:
        return False


def sockets():
    """The socket files of every desk on this machine, dead ones included."""
    return [p for p in ["/tmp/wwdos.sock"] if os.path.exists(p)] + sorted(glob.glob("/tmp/wibwob_*.sock"))


def find():
    """The socket to use when nobody named one: WWDOS_SOCKET, else WIBWOB_INSTANCE's, else the first live desk's, else /tmp/wwdos.sock."""
    if os.environ.get("WWDOS_SOCKET"):
        return os.environ["WWDOS_SOCKET"]
    name = os.environ.get("WIBWOB_INSTANCE")
    if name:
        return f"/tmp/wibwob_{name}.sock"
    return next((p for p in glob.glob("/tmp/wibwob_*.sock") if alive(p)), "/tmp/wwdos.sock")
