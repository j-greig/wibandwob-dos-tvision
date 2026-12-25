#!/usr/bin/env python3
"""Send one command to a WibWob-DOS desk's socket: desk_send.py SOCK CMD [k=v ...]. Prints the reply.

Used by tools/rex/wibwob_relay.lua (Rex Lua has no sockets) and handy from any shell.
Values are percent-encoded here, so they may hold spaces.
"""
import os
import sys

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import deskipc  # noqa: E402


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    sock, cmd = argv[0], argv[1]
    try:
        out = deskipc.send(sock, deskipc.line(cmd, **dict(a.partition("=")[::2] for a in argv[2:])), timeout=3)
    except OSError as e:
        print(f"no desk on {sock}: {e}", file=sys.stderr)
        return 1
    print(out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
