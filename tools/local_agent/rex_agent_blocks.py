"""Print the ids of Rex blocks labelled Agent, read from `rex session inspect --json` on stdin.

demo-rex.sh closes them before it opens a new Agent split, so panes do not pile up.
"""
import json
import sys


def walk(node, out):
    if isinstance(node, dict):
        if node.get("label") == "Agent" and str(node.get("block_id", "")).startswith("block:"):
            out.add(node["block_id"])
        for v in node.values():
            walk(v, out)
    elif isinstance(node, list):
        for v in node:
            walk(v, out)


ids = set()
walk(json.load(sys.stdin), ids)
print(*sorted(ids))
