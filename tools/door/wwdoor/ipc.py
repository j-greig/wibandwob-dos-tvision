"""The desk's socket: one newline-terminated command per connection, one reply."""
from __future__ import annotations

import json
import socket
import urllib.parse


def call(sock_path: str, cmd: str, timeout: float = 3.0, **params) -> dict | str:
    parts = [f"cmd:{cmd}"] + [f"{k}={urllib.parse.quote(str(v), safe='')}" for k, v in params.items()]
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.settimeout(timeout)
    try:
        s.connect(sock_path)
        s.sendall((" ".join(parts) + "\n").encode())
        buf = b""
        while True:
            chunk = s.recv(65536)
            if not chunk:
                break
            buf += chunk
            if buf.endswith(b"\n"):
                break
    finally:
        s.close()
    txt = buf.decode("utf-8", errors="replace").strip()
    try:
        return json.loads(txt)
    except json.JSONDecodeError:
        return txt


class LiveDesk:
    """Reads the live desk without touching it: the screen as text and what changed for one reader."""

    def __init__(self, sock_path: str):
        self.sock = sock_path

    def alive(self) -> bool:
        try:
            return bool(call(self.sock, "get_canvas_size", timeout=1.0))
        except OSError:
            return False

    def screen(self) -> list[str]:
        size = call(self.sock, "get_canvas_size")
        w = int(size.get("width", 80)) if isinstance(size, dict) else 80
        h = int(size.get("height", 25)) if isinstance(size, dict) else 25
        h = min(h, 20000 // max(1, w))
        r = call(self.sock, "look_study", x=0, y=0, w=w, h=h, screen=1, actor="door", source="visitor")
        if not isinstance(r, dict):
            return []
        return [row.get("text", "").rstrip() for row in r.get("rows", [])]

    def glance(self, reader: str) -> dict:
        r = call(self.sock, "look_glance", reader=reader, actor="door", source="visitor")
        return r if isinstance(r, dict) else {}

    def changes(self, reader: str, limit: int = 20) -> list[dict]:
        """What changed on the desk since this reader last looked, as sit events. The first look only sets the
        reader's starting point and reports nothing."""
        r = call(self.sock, "look_changes", reader=reader, actor="door", source="visitor")
        if not isinstance(r, dict) or r.get("first"):
            return []
        out = []
        for key in ("opened", "closed", "moved", "retitled", "content"):
            for w in r.get(key, []) or []:
                if isinstance(w, dict):
                    name = w.get("title") or w.get("type") or w.get("id", "")
                    out.append({"event": f"desk: {key} {name}".strip()})
        f = r.get("focus")
        if isinstance(f, dict) and f.get("to") and f.get("to") != f.get("from"):
            out.append({"event": f"desk: focus moved to {f['to']}"})
        return out[:limit]

    def sign_guestbook(self, name: str, text: str) -> dict | str:
        return call(self.sock, "guestbook_sign", actor=name, source="visitor", name=name, text=text)
