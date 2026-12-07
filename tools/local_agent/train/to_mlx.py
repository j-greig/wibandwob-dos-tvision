"""Convert verified OpenAI chat trajectories to assistant-turn MLX SFT rows."""

import argparse
import hashlib
import json
from collections import defaultdict
from pathlib import Path
import sys


def trajectories(path):
    start = None
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.strip():
            continue
        row = json.loads(line)
        if row.get("event") == "start":
            start = row
        elif row.get("event") == "end":
            yield {**(start or {}), **row}
            start = None
        elif "messages" in row and row.get("event") != "step":
            yield row


def examples(row):
    tools = row.get("tools")
    messages = row.get("messages")
    if row.get("verified") is not True:
        raise ValueError("no explicit verifier pass")
    if not isinstance(tools, list) or not tools or not isinstance(messages, list):
        raise ValueError("missing full messages or tool schemas")
    tools_by_turn = row.get("tools_by_turn")
    if not messages or messages[0]["role"] != "system":
        raise ValueError("missing system message")

    history, samples = [], []
    pending = set()
    for message in messages:
        role = message["role"]
        if role not in {"system", "user", "assistant", "tool"}:
            raise ValueError(f"unsupported role {role}")
        if role == "tool":
            pending.remove(message["tool_call_id"])
        elif pending:
            raise ValueError("missing tool results before next message")
        normalized = {key: message[key] for key in ("role", "content", "tool_call_id", "name")
                      if key in message}
        if role == "assistant":
            turn_tools = tools
            if tools_by_turn is not None:
                if len(samples) >= len(tools_by_turn):
                    raise ValueError("missing per-turn tool schemas")
                turn_tools = tools_by_turn[len(samples)]
            tool_names = {tool["function"]["name"] for tool in turn_tools}
            normalized["content"] = normalized.get("content") or ""
            calls = []
            for call in message.get("tool_calls") or []:
                call_id = call["id"]
                function = call["function"]
                args = function["arguments"]
                args = json.loads(args) if isinstance(args, str) else args
                if (not call_id or call_id in pending or function["name"] not in tool_names
                        or not isinstance(args, dict)):
                    raise ValueError("invalid tool call")
                pending.add(call_id)
                calls.append({**call, "function": {**function, "arguments": args}})
            if calls:
                normalized["tool_calls"] = calls
            elif not normalized["content"]:
                raise ValueError("empty assistant turn")
        history.append(normalized)
        if role == "assistant":
            samples.append({"messages": history.copy(), "tools": turn_tools})
    if pending or not samples:
        raise ValueError("incomplete chat trajectory")
    if tools_by_turn is not None and len(tools_by_turn) != len(samples):
        raise ValueError("extra per-turn tool schemas")
    return samples


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inputs", nargs="+", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--seed", type=int, default=42)
    args = parser.parse_args()
    groups = defaultdict(list)
    seen = set()
    accepted = skipped = 0
    for path in args.inputs:
        for index, row in enumerate(trajectories(path), 1):
            try:
                samples = examples(row)
                goal = " ".join(row["goal"].casefold().split())
                if not goal:
                    raise ValueError("empty goal")
                # Use the family when provided so paraphrases stay together.
                group = row.get("group") or goal
            except (ValueError, KeyError, TypeError, AttributeError) as exc:
                print(f"{path} trajectory {index}: {exc}", file=sys.stderr)
                skipped += 1
                continue
            fingerprint = json.dumps(samples[-1], sort_keys=True)
            if fingerprint not in seen:
                groups[group].extend(samples)
                seen.add(fingerprint)
                accepted += 1

    print(f"{accepted} accepted trajectories, {skipped} skipped")
    if not groups:
        parser.exit(1, "No verified chat trajectories; no split files written.\n")
    ordered = sorted(groups, key=lambda group: hashlib.sha256(
        f"{args.seed}:{group}".encode()).digest())
    holdout = max(1, round(len(ordered) * 0.1))
    splits = {"train": ordered, "valid": [], "test": []}
    if len(ordered) >= 3:
        splits = {"train": ordered[:-2 * holdout], "valid": ordered[-2 * holdout:-holdout],
                  "test": ordered[-holdout:]}
    elif len(ordered) == 2:
        splits = {"train": ordered[:1], "valid": ordered[1:], "test": []}

    args.out.mkdir(parents=True, exist_ok=True)
    for name, keys in splits.items():
        path = args.out / f"{name}.jsonl"
        with path.open("w", encoding="utf-8") as output:
            for key in keys:
                for sample in groups[key]:
                    output.write(json.dumps(sample, ensure_ascii=False) + "\n")
        print(f"{name}: {len(keys)} groups, {sum(len(groups[key]) for key in keys)} turns")


if __name__ == "__main__":
    main()
