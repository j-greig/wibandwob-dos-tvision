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
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def rex(server, *args, check=True):
    cmd = ["rex"] + (["-S", server] if server else []) + list(args)
    r = subprocess.run(cmd, capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=20)
    if check and r.returncode:
        sys.exit(f"rex {' '.join(args)}: {r.stderr.strip() or r.stdout.strip()}")
    return r.stdout


def blocks(server, session):
    return json.loads(rex(server, "block", "ls", "-s", session, "--json"))["blocks"]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("name")
    ap.add_argument("-S", "--server", help="Rex server the desk runs on (a host label or address)")
    ap.add_argument("--repo", default=ROOT, help="the tvision checkout on that server (default: this one's path)")
    ap.add_argument("--api-port", type=int, default=8089, help="port the API listens on, over there")
    ap.add_argument("--local-port", type=int, default=8089, help="port to reach it on, here")
    ap.add_argument("--no-api", action="store_true")
    ap.add_argument("--no-socket", action="store_true")
    a = ap.parse_args()
    if not shutil.which("rex"):
        sys.exit("rex is not on PATH")
    session = f"wwdos-{a.name}"
    sock = f"/tmp/wibwob_{a.name}.sock"
    have = blocks(a.server, session)

    forwards = []
    if not a.no_socket:
        if os.path.exists(sock) and not a.server:
            print(f"{sock} is the desk itself (same machine): not forwarding the socket")
        else:
            if os.path.exists(sock):
                sys.exit(f"{sock} exists here: a local desk has that name. Stop it or pick another.")
            forwards += ["-L", f"{sock}:{sock}"]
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
    p = subprocess.Popen(cmd, stdin=subprocess.DEVNULL)
    base = f"http://127.0.0.1:{a.local_port}"
    if not a.no_api:
        import urllib.request
        for _ in range(60):
            try:
                urllib.request.urlopen(base + "/health", timeout=1).read()
                break
            except OSError:
                if p.poll() is not None:
                    sys.exit("rex forward new stopped")
                time.sleep(0.25)
        print(f"API      {base}/state")
        print(f"events   {base}/events")
        print(f"tr808    {base}/tr808/state")
    if "-L" in forwards and f"{sock}:{sock}" in forwards:
        print(f"socket   {sock}   (WIBWOB_INSTANCE={a.name})")
    print("Ctrl-C closes the tunnels.", flush=True)
    signal.signal(signal.SIGTERM, lambda *_: p.terminate())
    try:
        p.wait()
    except KeyboardInterrupt:
        p.terminate()
        p.wait()


if __name__ == "__main__":
    main()
