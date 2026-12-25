"""The API server's calls to the app: tools/deskipc.py with the server's own line format, a cached socket path and
one log line per call."""
from __future__ import annotations

import json
import os
from typing import Dict, Optional

from .. import deskipc

_SOCK_PATH_CACHE: Optional[str] = None


def get_sock_path() -> str:
    """Lazy-resolve and cache the socket path."""
    global _SOCK_PATH_CACHE
    if _SOCK_PATH_CACHE is None:
        _SOCK_PATH_CACHE = deskipc.find()
    return _SOCK_PATH_CACHE


def reset_sock_path():
    """Force re-discovery (e.g. after connection failure)."""
    global _SOCK_PATH_CACHE
    _SOCK_PATH_CACHE = None


def _shown(k: str, v: str) -> str:
    """One parameter as the log shows it."""
    if k == "content":
        cut = f"... ({len(v)} chars total)" if len(v) > 50 else ""
        return "content='" + v[:50].replace("\n", "\\n") + cut + "'"
    if k == "path":
        v = os.path.basename(v) or "?"
    return f"{k}={v}" if k in ("type", "path", "id", "font", "gradient") else f"{k}={v[:30]}"


def _outcome(cmd: str, resp: str) -> str:
    if resp.startswith("err"):
        return f"✗ {cmd} FAILED: {resp}"
    if resp == "ok":
        return f"✓ {cmd} succeeded"
    try:
        data = json.loads(resp) if resp.startswith("{") else None
    except json.JSONDecodeError:
        data = None
    if data is None:
        return f"✓ {cmd} → {resp[:80]}"
    if "windows" in data:
        return f"✓ {cmd} → {len(data['windows'])} windows"
    if "width" in data and "height" in data:
        return f"✓ {cmd} → {data['width']}×{data['height']}"
    return f"✓ {cmd} → " + (f"id={data['id']}" if "id" in data else f"JSON ({len(resp)} bytes)")


def send_cmd(cmd: str, kv: Optional[Dict[str, str]] = None) -> Optional[str]:
    """Run one command in the app; None when no app listens (the next call then looks for the socket again)."""
    # A notebook's text is a resident's own (docs/leave-and-notebook.md): the log says only that there was some.
    private = (kv or {}).get("name") == "notebook"
    shown = ", ".join("text=(a resident's own)" if private and k == "text" else _shown(k, v) for k, v in (kv or {}).items())
    print(f"[IPC] → {cmd}({shown or '(no params)'})")
    try:
        resp = deskipc.send(get_sock_path(), deskipc.api_line(cmd, kv), errors="ignore")
    except (FileNotFoundError, ConnectionRefusedError) as e:
        reset_sock_path()
        print(f"[IPC] ✗ socket unavailable: {e}")
        return None
    except Exception as e:
        print(f"[IPC] ERROR: {e}")
        raise
    print(f"[IPC] {_outcome(cmd, resp)}")
    return resp
