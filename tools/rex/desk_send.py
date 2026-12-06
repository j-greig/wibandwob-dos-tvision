#!/usr/bin/env python3
"""Send one command to a WibWob-DOS desk's socket: desk_send.py SOCK CMD [k=v ...]. Prints the reply.

Used by tools/rex/wibwob_relay.lua (Rex Lua has no sockets) and handy from any shell.
Values are percent-encoded here, so they may hold spaces.
"""
import socket
import sys
import urllib.parse


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    sock, cmd = argv[0], argv[1]
    parts = [f"cmd:{cmd}"]
    for a in argv[2:]:
        k, _, v = a.partition("=")
        parts.append(f"{k}={urllib.parse.quote(v, safe='')}")
    try:
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
            s.settimeout(3)
            s.connect(sock)
            s.sendall((" ".join(parts) + "\n").encode())
            out = b""
            while True:
                b = s.recv(65536)
                if not b:
                    break
                out += b
    except OSError as e:
        print(f"no desk on {sock}: {e}", file=sys.stderr)
        return 1
    print(out.decode().strip())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
