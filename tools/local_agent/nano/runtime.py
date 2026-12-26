"""int8 export of a trained nano model, and a numpy-only runtime for it (no torch at inference).

    python3 tools/local_agent/nano/runtime.py export /tmp/nano/nano.pt /tmp/nano/nano.bin
    python3 tools/local_agent/nano/runtime.py run /tmp/nano/nano.bin "open two editors side by side"

File: b"NANO1", u32 header length, header (config, vocabularies, tensor table), then the tensors.
The header is zlib-compressed JSON.
Matrices are int8 with one float16 scale per output row; vectors (biases, norms) are float16.
"""
from __future__ import annotations

import json
import struct
import sys
import zlib
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from tok import tokenize  # noqa: E402

DSL_WORDS = None  # filled from the header


def export(pt: str, out: str) -> int:
    import torch
    ck = torch.load(pt, map_location="cpu")
    table, blobs, off = {}, [], 0
    for name, t in ck["state"].items():
        a = t.float().numpy()
        if a.ndim == 2:
            scale = np.abs(a).max(1, keepdims=True) / 127.0
            scale[scale == 0] = 1.0
            q = np.clip(np.round(a / scale), -127, 127).astype(np.int8)
            b = q.tobytes() + scale.astype(np.float16).tobytes()
            table[name] = {"kind": "q8", "shape": list(a.shape), "off": off, "len": len(b)}
        else:
            b = a.astype(np.float16).tobytes()
            table[name] = {"kind": "f16", "shape": list(a.shape), "off": off, "len": len(b)}
        blobs.append(b); off += len(b)
    sys.path.insert(0, str(HERE))
    from train import DSL
    head = zlib.compress(json.dumps({"cfg": ck["cfg"], "vin": ck["vin"], "vout": ck["vout"], "dsl": DSL, "t": table},
                                    separators=(",", ":")).encode(), 9)
    data = b"NANO1" + struct.pack("<I", len(head)) + head + b"".join(blobs)
    Path(out).write_bytes(data)
    return len(data)


def copy_pos(toks: list[str], w: str, last: int) -> int:
    """Source position a copied word came from: its first occurrence after the last copied word, else its
    first occurrence (so 'the cat sat on the mat' walks forward through both 'the's)."""
    pos = [i for i, t in enumerate(toks) if t == w]
    if not pos:
        return -1
    after = [i for i in pos if i > last]
    return after[0] if after else pos[0]


def _ln(x, w, b, eps=1e-5):
    m = x.mean(-1, keepdims=True)
    v = ((x - m) ** 2).mean(-1, keepdims=True)
    return (x - m) / np.sqrt(v + eps) * w + b


def _softmax(x):
    x = x - x.max(-1, keepdims=True)
    e = np.exp(x)
    return e / e.sum(-1, keepdims=True)


class NanoRuntime:
    def __init__(self, path: str):
        data = Path(path).read_bytes()
        assert data[:5] == b"NANO1"
        n = struct.unpack("<I", data[5:9])[0]
        h = json.loads(zlib.decompress(data[9:9 + n]))
        base = 9 + n
        self.cfg, self.vin, self.vout = h["cfg"], h["vin"], h["vout"]
        self.dsl = set(h["dsl"])
        self.sin = {w: i for i, w in enumerate(self.vin)}
        self.sout = {w: i for i, w in enumerate(self.vout)}
        self.W = {}
        for name, e in h["t"].items():
            raw = data[base + e["off"]: base + e["off"] + e["len"]]
            if e["kind"] == "q8":
                r, c = e["shape"]
                q = np.frombuffer(raw[: r * c], dtype=np.int8).reshape(r, c).astype(np.float32)
                s = np.frombuffer(raw[r * c:], dtype=np.float16).astype(np.float32).reshape(r, 1)
                self.W[name] = q * s
            else:
                self.W[name] = np.frombuffer(raw, dtype=np.float16).astype(np.float32).reshape(e["shape"])
        self.d, self.heads = self.cfg["d"], self.cfg["heads"]

    def _mha(self, p, q_in, kv_in, mask=None):
        W = self.W
        d, H = self.d, self.heads
        if p + "in_proj_weight" in W:
            wq, wk, wv = np.split(W[p + "in_proj_weight"], 3)
            bq, bk, bv = np.split(W[p + "in_proj_bias"], 3)
        q = q_in @ wq.T + bq
        k = kv_in @ wk.T + bk
        v = kv_in @ wv.T + bv
        hd = d // H
        q = q.reshape(-1, H, hd).transpose(1, 0, 2)
        k = k.reshape(-1, H, hd).transpose(1, 0, 2)
        v = v.reshape(-1, H, hd).transpose(1, 0, 2)
        s = q @ k.transpose(0, 2, 1) / np.sqrt(hd)
        if mask is not None:
            s = np.where(mask, -1e9, s)
        o = (_softmax(s) @ v).transpose(1, 0, 2).reshape(-1, d)
        return o @ W[p + "out_proj.weight"].T + W[p + "out_proj.bias"]

    def _ff(self, p, x):
        W = self.W
        hdn = np.maximum(0, x @ W[p + "linear1.weight"].T + W[p + "linear1.bias"])
        return hdn @ W[p + "linear2.weight"].T + W[p + "linear2.bias"]

    def encode(self, toks):
        from model import shape
        W = self.W
        ids = [self.sin.get(t.lower(), self.sin["<unk>"]) for t in toks]
        x = W["in_emb.weight"][ids] + W["shape_emb.weight"][[shape(t) for t in toks]] + W["in_pos.weight"][: len(toks)]
        for i in range(self.cfg["enc_layers"]):
            p = f"enc.layers.{i}."
            h = _ln(x, W[p + "norm1.weight"], W[p + "norm1.bias"])
            x = x + self._mha(p + "self_attn.", h, h)
            x = x + self._ff(p, _ln(x, W[p + "norm2.weight"], W[p + "norm2.bias"]))
        return x

    def program(self, text: str, max_len=110, constrain=True) -> str:
        from dsl import Constraint
        W = self.W
        con = Constraint() if constrain else None
        toks = tokenize(text)[: self.cfg["max_in"]]
        mem = self.encode(toks)
        V = len(self.vout)
        out, embs = [], []
        prev_id, prev_cp, last_cp = self.sout["<s>"], -1, -1
        for step in range(min(max_len, self.cfg["max_out"] - 1)):
            e = (mem[prev_cp] @ W["copy_in.weight"].T) if prev_cp >= 0 else W["out_emb.weight"][prev_id]
            embs.append(e + W["out_pos.weight"][step])
            x = np.stack(embs)
            T = len(embs)
            causal = np.triu(np.ones((T, T), dtype=bool), 1)[None]
            for i in range(self.cfg["dec_layers"]):
                p = f"dec.layers.{i}."
                h = _ln(x, W[p + "norm1.weight"], W[p + "norm1.bias"])
                x = x + self._mha(p + "self_attn.", h, h, causal)
                h = _ln(x, W[p + "norm2.weight"], W[p + "norm2.bias"])
                x = x + self._mha(p + "multihead_attn.", h, mem)
                x = x + self._ff(p, _ln(x, W[p + "norm3.weight"], W[p + "norm3.bias"]))
            hl = _ln(x[-1], W["norm.weight"], W["norm.bias"])
            gen = W["out_emb.weight"] @ hl
            ptr = mem @ (W["ptr_q.weight"] @ hl) / np.sqrt(self.d)
            scores = np.concatenate([gen, ptr])
            if con is not None:
                cand = self.vout + toks
                mask = np.array([con.ok(w) for w in cand])
                if mask.any():
                    scores = np.where(mask, scores, -1e9)
            k = int(np.argmax(scores))
            src = -1
            if k < V:
                w = self.vout[k]
                if w == "</s>":
                    break
            else:
                w = toks[k - V]
                src = k - V
            if con is not None:
                con.feed(w)
            out.append(w)
            prev_id = self.sout.get(w, self.sout["<unk>"])
            if w in self.dsl:
                prev_cp = -1
            else:
                prev_cp = src if src >= 0 else copy_pos(toks, w, last_cp)
            if prev_cp >= 0:
                last_cp = prev_cp
        return " ".join(out)


if __name__ == "__main__":
    if sys.argv[1] == "export":
        n = export(sys.argv[2], sys.argv[3])
        print(f"{sys.argv[3]}: {n} bytes ({n / 1024:.1f} KB)")
    else:
        rt = NanoRuntime(sys.argv[2])
        print(rt.program(" ".join(sys.argv[3:])))
