# /// script
# requires-python = ">=3.11"
# dependencies = ["httpx", "numpy"]
# ///
"""Drive WibWob-DOS with the nano model: request -> program -> executor. numpy only, no torch, no server.

    uv run tools/local_agent/nano/run.py "open two editors side by side"          # runs it on the desk
    uv run tools/local_agent/nano/run.py --dry "close everything but Notes"        # prints the program only
    uv run tools/local_agent/nano/run.py -i                                        # type requests, one per line
"""
from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("request", nargs="*")
    ap.add_argument("--model", default=str(HERE / "nano.bin"))
    ap.add_argument("--api", default="http://127.0.0.1:8089")
    ap.add_argument("--dry", action="store_true")
    ap.add_argument("-i", action="store_true", help="read requests from stdin")
    a = ap.parse_args()
    from runtime import NanoRuntime
    rt = NanoRuntime(a.model)
    api = None
    if not a.dry:
        import httpx
        from dsl import run_program
        api = httpx.Client(base_url=a.api, timeout=30)
    reqs = [" ".join(a.request)] if a.request else []
    if a.i or not reqs:
        reqs = (ln.strip() for ln in sys.stdin)
    for req in reqs:
        if not req:
            continue
        t0 = time.time()
        prog = rt.program(req)
        print(f"{prog}    ({(time.time() - t0) * 1000:.0f} ms)")
        if api is not None:
            ok, why = run_program(api, prog)
            if not ok:
                print(f"  failed: {why}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
