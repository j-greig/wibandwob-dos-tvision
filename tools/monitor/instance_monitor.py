#!/usr/bin/env python3
"""WibWob-DOS Instance Monitor — tmux sidebar companion.

Discovers all active WibWob IPC sockets, polls get_state on each,
and renders a compact ANSI dashboard. Zero external dependencies.

Usage:
    python3 tools/monitor/instance_monitor.py [poll_interval_seconds]
"""

import json
import os
import socket
import sys
import time

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import deskipc  # noqa: E402


def probe_instance(sock_path, timeout=2.0):
    """Send get_state to one socket, return parsed dict or error string."""
    try:
        return json.loads(deskipc.send(sock_path, "cmd:get_state", timeout=timeout))
    except (ConnectionRefusedError, FileNotFoundError):
        return "DEAD"
    except socket.timeout:
        return "TIMEOUT"
    except Exception as e:
        return f"ERROR: {e}"


def render_dashboard(states, term_width=42):
    """Render ANSI dashboard to stdout."""
    print("\033[2J\033[H", end="")
    print(" WibWob Instance Monitor")
    print(" " + "=" * min(term_width, 40))
    print()

    if not states:
        print("  No WibWob sockets found in /tmp/")
        print("  Waiting...")
        print()
        print(f"  Last check: {time.strftime('%H:%M:%S')}")
        return

    for sock_path, state in states.items():
        name = os.path.basename(sock_path).replace(".sock", "")

        if isinstance(state, str):
            print(f"  [{name}] {sock_path}")
            print(f"      Status: {state}")
            print()
            continue

        windows = state.get("windows", [])
        win_count = len(windows)
        print(f"  [{name}] {sock_path}")
        print(f"      Status: \033[32mLIVE\033[0m  | Windows: {win_count}")

        for w in windows[:3]:
            title = w.get("title", "?")[:25]
            print(f"        - {title}")
        if win_count > 3:
            print(f"        ... +{win_count - 3} more")
        print()

    print(f"  Last refresh: {time.strftime('%H:%M:%S')}")


def main():
    interval = float(sys.argv[1]) if len(sys.argv) > 1 else 2.0
    try:
        while True:
            socks = deskipc.sockets()
            states = {sp: probe_instance(sp) for sp in socks}
            render_dashboard(states)
            time.sleep(interval)
    except KeyboardInterrupt:
        print("\n  Monitor stopped.")


if __name__ == "__main__":
    main()
