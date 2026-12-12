"""Fetch recent Ethereum mainnet blocks from a public node and write web/blocks.js for the demo's Block tab.

    python3 tools/local_agent/nano/web/fetch_blocks.py [N=12]

Per block it keeps what the page turns into requests: number, hash, time, transaction count, how full it was,
base fee, total ETH moved, the called methods by name (openchain signature lookup), the called contracts by
token name or symbol (eth_call name()/symbol()), and any readable text found in transaction input.
No API key: ethereum-rpc.publicnode.com and api.openchain.xyz are public.
"""
from __future__ import annotations

import json
import sys
import urllib.request
from collections import Counter
from pathlib import Path

RPC = "https://ethereum-rpc.publicnode.com"
SIG = "https://api.openchain.xyz/signature-database/v1/lookup?filter=true&function="


def post(method, params):
    body = json.dumps({"jsonrpc": "2.0", "id": 1, "method": method, "params": params}).encode()
    req = urllib.request.Request(RPC, body, {"content-type": "application/json", "user-agent": "nano-demo"})
    return json.load(urllib.request.urlopen(req, timeout=30)).get("result")


def get(url):
    return json.load(urllib.request.urlopen(urllib.request.Request(url, headers={"user-agent": "nano-demo"}), timeout=30))


def abi_string(hexs: str | None) -> str:
    if not hexs or hexs == "0x" or len(hexs) < 130:
        if hexs and len(hexs) == 66:   # bytes32 symbol (old tokens)
            return bytes.fromhex(hexs[2:]).rstrip(b"\0").decode("utf8", "ignore")
        return ""
    b = bytes.fromhex(hexs[2:])
    try:
        n = int.from_bytes(b[32:64], "big")
        return b[64:64 + n].decode("utf8", "ignore")
    except Exception:
        return ""


def readable(inp: str) -> str:
    """Text a person wrote into a transaction's input: printable UTF-8, letters, at least 4 characters."""
    if not inp or len(inp) < 10:
        return ""
    try:
        s = bytes.fromhex(inp[2:]).decode("utf8")
    except Exception:
        return ""
    s = s.strip("\0").strip()
    if len(s) >= 4 and s.isprintable() and sum(c.isalpha() for c in s) >= len(s) * 0.5:
        return s[:120]
    return ""


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 12
    head = int(post("eth_blockNumber", []), 16)
    blocks, names, sigs = [], {}, {}
    for num in range(head - n + 1, head + 1):
        b = post("eth_getBlockByNumber", [hex(num), True])
        txs = b["transactions"]
        methods, contracts, texts, value = Counter(), Counter(), [], 0
        for t in txs:
            value += int(t["value"], 16)
            inp = t.get("input") or "0x"
            txt = readable(inp)
            if txt:
                texts.append(txt)
            elif len(inp) >= 10 and t.get("to"):
                methods[inp[:10]] += 1
                contracts[t["to"].lower()] += 1
        blocks.append({"number": num, "hash": b["hash"], "time": int(b["timestamp"], 16), "txs": len(txs),
                       "full": round(int(b["gasUsed"], 16) / int(b["gasLimit"], 16), 3),
                       "baseFeeGwei": round(int(b.get("baseFeePerGas", "0x0"), 16) / 1e9, 3),
                       "eth": round(value / 1e18, 3), "_m": methods.most_common(8), "_c": contracts.most_common(8),
                       "texts": texts[:6]})
    want = sorted({s for b in blocks for s, _ in b["_m"]})
    for i in range(0, len(want), 40):
        res = get(SIG + ",".join(want[i:i + 40]))["result"]["function"]
        for s, v in res.items():
            if v:
                sigs[s] = v[0]["name"].split("(")[0]
    for addr in sorted({a for b in blocks for a, _ in b["_c"]}):
        nm = ""
        for sel in ("0x95d89b41", "0x06fdde03"):   # symbol(), name()
            try:
                nm = abi_string(post("eth_call", [{"to": addr, "data": sel}, "latest"]))
            except Exception:
                nm = ""
            nm = "".join(c for c in nm if c.isprintable()).strip()
            if nm:
                break
        names[addr] = nm
    for b in blocks:
        b["methods"] = [[sigs.get(s, s), k] for s, k in b.pop("_m")]
        b["contracts"] = [[names.get(a) or a[:8], k] for a, k in b.pop("_c")]
    out = Path(__file__).with_name("blocks.js")
    out.write_text("// Recent Ethereum mainnet blocks for the Block tab (fetch_blocks.py).\nwindow.BLOCKS = "
                   + json.dumps(blocks, indent=0) + ";\n")
    print(f"{out}: {len(blocks)} blocks, {head - n + 1}..{head}")


if __name__ == "__main__":
    main()
