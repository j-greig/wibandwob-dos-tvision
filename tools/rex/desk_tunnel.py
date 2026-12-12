#!/usr/bin/env python3
"""Reach a desk that runs on another Rex server as if it ran here.

    desk_tunnel.py NAME [-S SERVER] [--repo DIR] [--api-port 8089] [--local-port 8089] [--no-api] [--no-socket]

The desk is the one rexdesk.py started as NAME (Rex session wwdos-NAME) on SERVER. This
  * forwards its IPC socket to the same path here (/tmp/wibwob_NAME.sock), so every local
    tool (show.py, desk_send.py, rexdesk.py ipc, WIBWOB_INSTANCE=NAME scripts) drives it;
  * starts the API server beside it, in a block labelled wwdos-api in the same session,
    unless one is there already, and forwards its port: /state, /events (SSE), /tr808, the
    show endpoints, all on http://127.0.0.1:LOCAL here.

Runs until Ctrl-C; the forwards are Rex tunnel blocks and close with it. The API block stays
in the session for the next time (rex kill-block it, or rexdesk.py down NAME, to stop it).
"""
import argparse
import json
import os
import shutil
import signal
import socket
import subprocess
import sys
import time
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def rex(server, *args, check=True):
    cmd = ["rex"] + (["-S", server] if server else []) + list(args)
    r = subprocess.run(cmd, capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=20)
    if check and r.returncode:
        sys.exit(f"rex {' '.join(args)}: {r.stderr.strip() or r.stdout.strip()}")
    return r.stdout


def blocks(server, session):
    return json.loads(rex(server, "block", "ls", "-s", session, "--json"))["blocks"]


def wait_ready(process, local_socket, api, timeout):
    deadline = time.monotonic() + timeout
    error = "no reply"
    while time.monotonic() < deadline:
        if process.poll() is not None:
            sys.exit(f"rex forward new stopped with status {process.returncode}")
        try:
            if local_socket:
                with socket.socket(socket.AF_UNIX) as conn:
                    conn.settimeout(1)
                    conn.connect(local_socket)
                    conn.sendall(b"cmd:get_canvas_size\n")
                    with conn.makefile("rb") as stream:
                        canvas = json.loads(stream.readline(4096))
                    if not canvas.get("width"):
                        raise ValueError("no desk canvas")
            if api:
                with urllib.request.urlopen(api + "/state", timeout=1) as response:
                    if "windows" not in json.load(response):
                        raise ValueError("no desk state")
            if process.poll() is None:
                return
        except (OSError, ValueError) as err:
            error = str(err)
        time.sleep(.15)
    sys.exit(f"desk tunnel did not become ready in {timeout:g}s ({error})")


def forward(cmd, local_socket, api, name, timeout):
    def interrupted(*_):
        raise KeyboardInterrupt

    signal.signal(signal.SIGTERM, interrupted)
    p = subprocess.Popen(cmd, stdin=subprocess.DEVNULL)
    try:
        wait_ready(p, local_socket, api, timeout)
        if api:
            print(f"API      {api}/state")
            print(f"events   {api}/events")
            print(f"tr808    {api}/tr808/state")
        if local_socket:
            print(f"socket   {local_socket}   (WIBWOB_INSTANCE={name})")
        print("Ctrl-C closes the tunnels.", flush=True)
        return p.wait()
    except KeyboardInterrupt:
        return 0
    finally:
        if p.poll() is None:
            p.terminate()
            try:
                p.wait(timeout=5)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("name")
    ap.add_argument("-S", "--server", help="Rex server the desk runs on (a host label or address)")
    ap.add_argument("--repo", default=ROOT, help="the tvision checkout on that server (default: this one's path)")
    ap.add_argument("--api-port", type=int, default=8089, help="port the API listens on, over there")
    ap.add_argument("--local-port", type=int, default=8089, help="port to reach it on, here")
    ap.add_argument("--local-name", help="another instance name for the socket on this machine")
    ap.add_argument("--timeout", type=float, default=20, help="seconds to wait for the forwarded desk")
    ap.add_argument("--no-api", action="store_true")
    ap.add_argument("--no-socket", action="store_true")
    a = ap.parse_args()
    if not shutil.which("rex"):
        sys.exit("rex is not on PATH")
    local_name = a.local_name or a.name
    if any("/" in name or ":" in name or not name for name in (local_name, a.name)):
        ap.error("instance names must not contain / or :")
    session = f"wwdos-{a.name}"
    sock = f"/tmp/wibwob_{a.name}.sock"
    local_socket = f"/tmp/wibwob_{local_name}.sock"
    have = blocks(a.server, session)

    forwards = []
    if a.no_socket:
        local_socket = None
    elif os.path.lexists(local_socket):
        if not a.server and local_socket == sock:
            print(f"{sock} is the desk itself (same machine): not forwarding the socket")
            local_socket = None
        else:
            sys.exit(f"{local_socket} already exists. Pick a different --local-name.")
    if local_socket:
        forwards += ["-L", f"{local_socket}:{sock}"]
    if not a.no_api:
        if not any(b.get("label") == "wwdos-api" for b in have):
            rex(a.server, "run", "-s", session, "--label", "wwdos-api", "--focus=false", "--cwd", a.repo,
                "--env", f"WIBWOB_INSTANCE={a.name}", "--shell", "none", "--keep-open", "--",
                "python3", "-m", "tools.api_server.main", "--port", str(a.api_port))
            print(f"started the API in block wwdos-api of {session}")
        forwards += ["-L", f"127.0.0.1:{a.local_port}:127.0.0.1:{a.api_port}"]
    if not forwards:
        sys.exit("nothing to forward")

    cmd = ["rex"] + (["-S", a.server] if a.server else []) + ["forward", "new", "-s", session] + forwards
    base = None if a.no_api else f"http://127.0.0.1:{a.local_port}"
    return forward(cmd, local_socket, base, local_name, a.timeout)


if __name__ == "__main__":
    sys.exit(main())
