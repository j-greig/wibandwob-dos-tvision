"""The nano model: a small encoder-decoder transformer that writes a dsl.py program for a request, word by
word. Each output step either picks a word from a fixed output vocabulary or points at a word of the request
(copy), so titles, quoted text and numbers need no vocabulary of their own.

Input words are embedded from a small lowercase vocabulary (the rest share an UNK row) plus a shape feature
(capitalised, all caps, number, quote mark, other), which is what lets an unknown word be copied correctly.
"""
from __future__ import annotations

import json
import math

import torch
import torch.nn as nn
import torch.nn.functional as F

PAD, BOS, EOS, UNK = "<pad>", "<s>", "</s>", "<unk>"


def shape(t: str) -> int:
    if t.isdigit():
        return 1
    if t.isupper() and len(t) > 1:
        return 2
    if t[:1].isupper():
        return 3
    if t in ("'", '"'):
        return 4
    if not t[:1].isalnum():
        return 5
    return 0


N_SHAPES = 6


class Vocab:
    def __init__(self, words: list[str]):
        self.itos = list(words)
        self.stoi = {w: i for i, w in enumerate(self.itos)}

    def __len__(self):
        return len(self.itos)

    def get(self, w: str, default: int) -> int:
        return self.stoi.get(w, default)

    def to_json(self):
        return self.itos


class Nano(nn.Module):
    def __init__(self, n_in: int, n_out: int, d=64, heads=4, ff=128, enc_layers=3, dec_layers=2, max_in=72, max_out=110):
        super().__init__()
        self.cfg = dict(n_in=n_in, n_out=n_out, d=d, heads=heads, ff=ff, enc_layers=enc_layers, dec_layers=dec_layers,
                        max_in=max_in, max_out=max_out)
        self.in_emb = nn.Embedding(n_in, d)
        self.shape_emb = nn.Embedding(N_SHAPES, d)
        self.in_pos = nn.Embedding(max_in, d)
        self.out_emb = nn.Embedding(n_out, d)
        self.out_pos = nn.Embedding(max_out, d)
        self.copy_in = nn.Linear(d, d, bias=False)  # previous output token was a copy: its source word's encoding
        el = nn.TransformerEncoderLayer(d, heads, ff, dropout=0.1, batch_first=True, norm_first=True)
        dl = nn.TransformerDecoderLayer(d, heads, ff, dropout=0.1, batch_first=True, norm_first=True)
        self.enc = nn.TransformerEncoder(el, enc_layers, enable_nested_tensor=False)
        self.dec = nn.TransformerDecoder(dl, dec_layers)
        self.norm = nn.LayerNorm(d)
        self.ptr_q = nn.Linear(d, d, bias=False)

    def encode(self, src, src_shape, src_pad):
        pos = torch.arange(src.size(1), device=src.device)
        x = self.in_emb(src) + self.shape_emb(src_shape) + self.in_pos(pos)[None]
        return self.enc(x, src_key_padding_mask=src_pad)

    def embed_out(self, tgt, tgt_copy, mem):
        """tgt: output vocab ids (copied steps hold the copied word's id or UNK); tgt_copy: source position the
        previous token was copied from, or -1. A copied token is embedded from its encoder state."""
        pos = torch.arange(tgt.size(1), device=tgt.device)
        e = self.out_emb(tgt)
        idx = tgt_copy.clamp(min=0)
        src_vec = torch.gather(mem, 1, idx[..., None].expand(-1, -1, mem.size(-1)))
        e = torch.where((tgt_copy >= 0)[..., None], self.copy_in(src_vec), e)
        return e + self.out_pos(pos)[None]

    def logits(self, mem, src_pad, tgt, tgt_copy):
        T = tgt.size(1)
        causal = torch.triu(torch.ones(T, T, dtype=torch.bool, device=tgt.device), 1)
        h = self.dec(self.embed_out(tgt, tgt_copy, mem), mem, tgt_mask=causal, memory_key_padding_mask=src_pad)
        h = self.norm(h)
        gen = h @ self.out_emb.weight.T                                   # (B,T,V)
        ptr = (self.ptr_q(h) @ mem.transpose(1, 2)) / math.sqrt(h.size(-1))  # (B,T,S)
        ptr = ptr.masked_fill(src_pad[:, None, :], -1e9)
        return torch.cat([gen, ptr], -1)                                  # (B,T,V+S)


def loss_fn(logits, valid):
    """valid: bool (B,T,V+S) marking every index that produces the right token; padded steps have none."""
    lse = torch.logsumexp(logits, -1)
    good = torch.logsumexp(logits.masked_fill(~valid, -1e9), -1)
    has = valid.any(-1)
    return ((lse - good) * has).sum() / has.sum().clamp(min=1)


def save(model: Nano, vin: Vocab, vout: Vocab, path):
    torch.save({"cfg": model.cfg, "state": model.state_dict(), "vin": vin.itos, "vout": vout.itos}, path)


def load(path) -> tuple[Nano, Vocab, Vocab]:
    ck = torch.load(path, map_location="cpu")
    m = Nano(**ck["cfg"])
    m.load_state_dict(ck["state"])
    m.eval()
    return m, Vocab(ck["vin"]), Vocab(ck["vout"])


def encode_src(tokens: list[str], vin: Vocab):
    ids = [vin.get(t.lower(), vin.stoi[UNK]) for t in tokens]
    sh = [shape(t) for t in tokens]
    return ids, sh


@torch.no_grad()
def generate(model: Nano, vin: Vocab, vout: Vocab, tokens: list[str], max_len=110, dsl=frozenset()) -> list[str]:
    tokens = tokens[: model.cfg["max_in"]]
    ids, sh = encode_src(tokens, vin)
    src = torch.tensor([ids]); ssh = torch.tensor([sh]); pad = torch.zeros_like(src, dtype=torch.bool)
    mem = model.encode(src, ssh, pad)
    V = len(vout)
    tgt, cp, out = [vout.stoi[BOS]], [-1], []
    for _ in range(min(max_len, model.cfg["max_out"] - 1)):
        lg = model.logits(mem, pad, torch.tensor([tgt]), torch.tensor([cp]))[0, -1]
        k = int(lg.argmax())
        if k < V:
            w = vout.itos[k]
            if w == EOS:
                break
        else:
            w = tokens[k - V]
        out.append(w)
        tgt.append(vout.get(w, vout.stoi[UNK]))
        cp.append(tokens.index(w) if (w not in dsl and w in tokens) else -1)
    return out
