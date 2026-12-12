"""Fetch whole Ethereum blocks for the demo's Lenses tab and write web/rich.js.

    python3 tools/local_agent/nano/web/fetch_rich.py [N=6]

Per block: every transaction as [from, to, eth, gasK, tipGwei, method, ok] (from/to index the block's entity
table), the token transfers from the receipts' logs as [token, from, to], the entity table [label, isContract],
and readable words people wrote into inputs. Public node and openchain signature lookup; no API key.
"""
from __future__ import annotations

import json
import sys
import urllib.request
from collections import Counter
from pathlib import Path

RPC = "https://ethereum-rpc.publicnode.com"
SIG = "https://api.openchain.xyz/signature-database/v1/lookup?filter=true&function="
TRANSFER = "0xddf252ad1be2c89b69c2b068fc378daa952ba7f163c4a11628f55a4df523b3ef"


def post(method, params):
    body = json.dumps({"jsonrpc": "2.0", "id": 1, "method": method, "params": params}).encode()
    req = urllib.request.Request(RPC, body, {"content-type": "application/json", "user-agent": "nano-demo"})
    return json.load(urllib.request.urlopen(req, timeout=40)).get("result")


def get(url):
    return json.load(urllib.request.urlopen(urllib.request.Request(url, headers={"user-agent": "nano-demo"}), timeout=40))


def abi_string(hexs):
    if not hexs or hexs == "0x":
        return ""
    b = bytes.fromhex(hexs[2:])
    try:
        if len(b) == 32:
            return b.rstrip(b"\0").decode("utf8", "ignore")
        n = int.from_bytes(b[32:64], "big")
        return b[64:64 + n].decode("utf8", "ignore")
    except Exception:
        return ""


def readable(inp):
    if not inp or len(inp) < 10:
        return ""
    try:
        s = bytes.fromhex(inp[2:]).decode("utf8")
    except Exception:
        return ""
    s = s.strip("\0").strip()
    if len(s) >= 4 and s.isprintable() and sum(c.isalpha() for c in s) >= len(s) * 0.5:
        return s[:160]
    return ""


def symbol(addr):
    for sel in ("0x95d89b41", "0x06fdde03"):
        try:
            nm = abi_string(post("eth_call", [{"to": addr, "data": sel}, "latest"]))
        except Exception:
            nm = ""
        nm = "".join(c for c in nm if c.isprintable() and ord(c) < 127).strip()
        if nm:
            return nm[:14]
    return ""


def extra_text(h):
    """The builder's tag in extraData, when it is printable text."""
    s = "".join(chr(c) if 32 <= c < 127 else " " for c in bytes.fromhex((h or "0x")[2:]))
    s = " ".join(s.split())
    return s[:32] if sum(c.isalpha() for c in s) >= 3 else ""


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 6
    # optional second argument: the first block number (re-fetch a recorded run); default: the last n blocks
    first = int(sys.argv[2]) if len(sys.argv) > 2 else int(post("eth_blockNumber", []), 16) - n + 1
    out, sig_want = [], set()
    for num in range(first, first + n):
        b = post("eth_getBlockByNumber", [hex(num), True])
        rc = {r["transactionHash"]: r for r in (post("eth_getBlockReceipts", [hex(num)]) or [])}
        base = int(b.get("baseFeePerGas", "0x0"), 16)
        ents, idx = [], {}

        def ent(a):
            a = (a or "0x0").lower()
            if a not in idx:
                idx[a] = len(ents); ents.append([a, 0])
            return idx[a]

        txs, xfers, texts, called, txh = [], [], [], Counter(), []
        miner = ent(b.get("miner"))
        for t in b["transactions"]:
            txh.append(t["hash"])
            r = rc.get(t["hash"], {})
            inp = t.get("input") or "0x"
            txt = readable(inp)
            if txt:
                texts.append(txt)
            m = inp[:10] if len(inp) >= 10 and not txt else ""
            if m:
                sig_want.add(m)
            f, to = ent(t["from"]), ent(t.get("to") or "0xcreate")
            if m:
                ents[to][1] = 1; called[to] += 1
            tip = max(0, int(r.get("effectiveGasPrice", t.get("gasPrice", "0x0")), 16) - base) / 1e9
            txs.append([f, to, round(int(t["value"], 16) / 1e18, 4), int(r.get("gasUsed", "0x0"), 16) // 1000,
                        round(tip, 3), m, 1 if r.get("status", "0x1") == "0x1" else 0])
            for lg in r.get("logs", []):
                tp = lg.get("topics") or []
                if len(tp) == 3 and tp[0] == TRANSFER and len(xfers) < 400:
                    tok = ent(lg["address"]); ents[tok][1] = 1; called[tok] += 1
                    xfers.append([tok, ent("0x" + tp[1][26:]), ent("0x" + tp[2][26:])])
        for i, _ in called.most_common(14):
            s = symbol(ents[i][0])
            if s:
                ents[i].append(s)
        out.append({"number": num, "hash": b["hash"], "time": int(b["timestamp"], 16),
                    "full": round(int(b["gasUsed"], 16) / int(b["gasLimit"], 16), 3), "baseFeeGwei": round(base / 1e9, 3),
                    "txs": txs, "xfers": xfers, "texts": texts[:10],
                    "txh": txh, "miner": miner, "extra": extra_text(b.get("extraData")), "parent": b.get("parentHash"),
                    "stateRoot": b.get("stateRoot"), "addrs": [e[0] for e in ents],
                    "ents": [[e[2] if len(e) > 2 else e[0][:6] + "…" + e[0][-2:], e[1], 1 if len(e) > 2 else 0] for e in ents]})
        print(num, len(txs), "txs", len(xfers), "transfers", len(ents), "entities", flush=True)
    names, want = {}, sorted(sig_want)
    for i in range(0, len(want), 40):
        for s, v in get(SIG + ",".join(want[i:i + 40]))["result"]["function"].items():
            if v:
                names[s] = v[0]["name"].split("(")[0]
    for b in out:
        for t in b["txs"]:
            t[5] = names.get(t[5], t[5][:6] if t[5] else "")
    p = Path(__file__).with_name("rich.js")
    p.write_text("// Whole recent Ethereum blocks for the Lenses tab (fetch_rich.py).\nwindow.RICH = "
                 + json.dumps(out, separators=(",", ":")) + ";\n")
    print(p, p.stat().st_size)


if __name__ == "__main__":
    main()
