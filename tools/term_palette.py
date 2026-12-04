#!/usr/bin/env python3
"""Print the 16 ANSI colours of the terminal this runs in, as rrggbb,rrggbb,... (ANSI order 0-15).

    export WWDOS_TERM_PALETTE=$(python3 tools/term_palette.py)

Asks the terminal with OSC 4 on /dev/tty and waits up to 1 s. Prints nothing and exits 1 when there is no
terminal or it does not answer all 16. docs/desk-sprites.md says what the app does with the value.
"""
import os, re, select, sys, termios, time, tty


def main():
    try:
        fd = os.open("/dev/tty", os.O_RDWR | os.O_NOCTTY)
    except OSError:
        return 1
    old = termios.tcgetattr(fd)
    got = {}
    try:
        tty.setraw(fd)
        os.write(fd, "".join(f"\033]4;{i};?\033\\" for i in range(16)).encode())
        buf, end = b"", time.time() + 1.0
        while len(got) < 16 and time.time() < end:
            if select.select([fd], [], [], 0.1)[0]:
                buf += os.read(fd, 4096)
                for m in re.finditer(rb"\]4;(\d+);rgb:([0-9a-fA-F]+)/([0-9a-fA-F]+)/([0-9a-fA-F]+)", buf):
                    got[int(m.group(1))] = "".join(g.decode()[:2].ljust(2, "0") for g in m.groups()[1:])
    finally:
        termios.tcsetattr(fd, termios.TCSANOW, old)
        os.close(fd)
    if len(got) < 16:
        return 1
    print(",".join(got[i] for i in range(16)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
