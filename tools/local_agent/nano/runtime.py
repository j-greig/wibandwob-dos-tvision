"""int8 export of a trained nano model, and a numpy-only runtime for it (no torch at inference).

    python3 tools/local_agent/nano/runtime.py export /tmp/nano/nano.pt /tmp/nano/nano.bin
    python3 tools/local_agent/nano/runtime.py run /tmp/nano/nano.bin "open two editors side by side"

File: a header of lines, then the tensors. The desk reads the same file (app/nano/model.cpp).

    NANO2 / cfg KEY NUMBER / in WORDS / out WORDS / own WORDS / set NAME WORDS / verb NAME PATTERN / q8|f16 NAME ROWS COLS OFFSET / end

q8 is int8 with one float16 scale per row after it; f16 (biases, norms) has one row.
"""
from __future__ import annotations

import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from tok import shape, tokenize  # noqa: E402


def export(pt: str, out: str) -> int:
    import torch
    ck = torch.load(pt, map_location="cpu")
    import grammar
    head, blobs, off = ["NANO2"], [], 0
    head += [f"cfg {k} {v}" for k, v in ck["cfg"].items()]
    head += ["in " + " ".join(ck["vin"]), "out " + " ".join(ck["vout"]), "own " + " ".join(grammar.WORDS)]
    head += [f"set {k} " + " ".join(v) for k, v in grammar.SETS.items()] + [f"verb {k} {v}" for k, v in grammar.VERBS.items()]
    for name, t in ck["state"].items():
        a = t.float().numpy()
        if a.ndim == 2:
            scale = np.abs(a).max(1, keepdims=True) / 127.0
            scale[scale == 0] = 1.0
            b = np.clip(np.round(a / scale), -127, 127).astype(np.int8).tobytes() + scale.astype(np.float16).tobytes()
            head.append(f"q8 {name} {a.shape[0]} {a.shape[1]} {off}")
        else:
            b = a.astype(np.float16).tobytes()
            head.append(f"f16 {name} 1 {a.shape[0]} {off}")
        blobs.append(b); off += len(b)
    data = ("\n".join(head) + "\nend\n").encode() + b"".join(blobs)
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


class Quote:
    """Words copied from inside quotation marks in the request are copied to the closing mark: the model may not stop at
    "hello" when the request says "hello from the page". A line break or a change of words in between lifts the rule."""

    def __init__(self, toks):
        self.toks, self.open, self.first, self.mark = toks, False, False, ""
        self.at = -1                                       # the word last copied, while the rule holds

    def feed(self, w, src):
        if w == '"':
            self.open = self.first = not self.open
            self.at = -1
        elif self.open:
            starts = self.first and src > 0 and self.toks[src - 1] in ('"', "'")
            if starts:
                self.mark = self.toks[src - 1]
            self.at = src if src >= 0 and (starts or (self.at >= 0 and src == self.at + 1)) else -1
            self.first = False

    def unfinished(self):
        rest = self.toks[self.at + 1:]
        return self.open and self.at >= 0 and self.mark in rest and rest[0] != self.mark


class NanoRuntime:
    def __init__(self, path: str):
        head, _, body = Path(path).read_bytes().partition(b"\nend\n")
        lines = [ln.split() for ln in head.decode().split("\n")]
        assert lines[0] == ["NANO2"], "not a model file of this kind"
        words = {ln[0]: ln[1:] for ln in lines if ln[0] in ("in", "out", "own")}
        self.cfg = {ln[1]: int(ln[2]) for ln in lines if ln[0] == "cfg"}
        self.vin, self.vout, self.dsl = words["in"], words["out"], set(words["own"])
        self.sin = {w: i for i, w in enumerate(self.vin)}
        self.sout = {w: i for i, w in enumerate(self.vout)}
        self.W = {}
        for kind, name, r, c, off in (ln for ln in lines if ln[0] in ("q8", "f16")):
            r, c, off = int(r), int(c), int(off)
            if kind == "q8":
                s = np.frombuffer(body, np.float16, r, off + r * c).astype(np.float32).reshape(r, 1)
                self.W[name] = np.frombuffer(body, np.int8, r * c, off).reshape(r, c).astype(np.float32) * s
            else:
                self.W[name] = np.frombuffer(body, np.float16, c, off).astype(np.float32)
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
        from grammar import Constraint
        W = self.W
        con = Constraint() if constrain else None
        toks = tokenize(text)[: self.cfg["max_in"]]
        mem = self.encode(toks)
        V = len(self.vout)
        out, embs = [], []
        prev_id, prev_cp, last_cp = self.sout["<s>"], -1, -1
        quote = Quote(toks)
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
                mask = np.array([con.ok(w) and not (w == '"' and quote.unfinished()) for w in cand])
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
            quote.feed(w, prev_cp)
        return " ".join(out)


if __name__ == "__main__":
    if sys.argv[1] == "export":
        n = export(sys.argv[2], sys.argv[3])
        print(f"{sys.argv[3]}: {n} bytes ({n / 1024:.1f} KB)")
    else:
        rt = NanoRuntime(sys.argv[2])
        print(rt.program(" ".join(sys.argv[3:])))
