"""Tiny-2.1 (github.com/WollyMonjac/Tiny-2.1, MIT; Wib&Wob copy in ~/Repos/tiny-ww) fine-tuned to write
nano command programs. Char-level causal transformer, 8-bit weights: the line `request\\nprogram\\n`.

    uv run --with torch --with numpy --with httpx python tiny21.py train MINUTES OUT.pt [--from START.pt] [--layers N]
    uv run ... python tiny21.py export OUT.pt OUT.bin
    uv run ... python tiny21.py eval OUT.pt --api http://127.0.0.1:8393 [--set eval|para|both] [--extra rewordings.jsonl]
    uv run ... python tiny21.py ask OUT.pt "open a cube window"

Programs are packed into a short code (see PACK) so request + program fits CTX characters.
"""
from __future__ import annotations

import json
import math
import os
import random
import re
import struct
import sys
import time
from pathlib import Path

import numpy as np
import torch
import torch.nn as nn
import torch.nn.functional as F

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "eval")]
START = Path.home() / "Repos/tiny-ww/training/tiny2.pt"
VOCAB, OLD_CTX = 97, 128
CTX = int(os.environ.get("T21_CTX", "256"))


def encode(s: str) -> list[int]:
    return [1 if c == "\n" else min(max(ord(c) - 30, 2), 96) for c in s]


def decode(ids) -> str:
    return "".join("\n" if i == 1 else chr(i + 30) for i in ids if i > 0)


# ---------------------------------------------------------------- program code
PACK = {"open": "O", "title": "T", "write": "W", "replace": "R", "figlet": "F", "reverse": "V", "copy": "C",
        "close": "X", "keep": "K", "focus": "Z", "layout": "L", "in": "I", "tile": "tile", "cascade": "casc",
        "fill": "fill", "put": "put", "size": "S", "move": "M", "type": "ty", "front": "fr", "only": "only",
        "all": "all", "text": "tx", "narrower": "nw", "wider": "wd", "text_editor": "ed", "test_pattern": "tp",
        "gradient": "grad", "orbit": "orb"}
UNPACK = {v: k for k, v in PACK.items()}
TOK = re.compile(r'"[^"]*"|\S+')


def pack(prog: str) -> str:
    out = []
    for t in TOK.findall(prog.replace(";", " ; ")):
        if t.startswith('"'):
            out.append('"' + t[1:-1].strip() + '"')
        elif t.startswith("$"):
            out.append(t[1:])
        else:
            out.append(PACK.get(t, t))
    return " ".join(out).replace(" ; ", ";")


def unpack(code: str) -> str:
    out = []
    for t in TOK.findall(code.replace(";", " ; ")):
        if t.startswith('"'):
            out.append('" ' + t[1:-1].strip() + ' "')
        elif len(t) == 1 and t in "abcdefgh":
            out.append("$" + t)
        else:
            out.append(UNPACK.get(t, t))
    return " ".join(out)


# ---------------------------------------------------------------- model (Tiny-2.1)
class Cfg:
    def __init__(self, D=96, L=4, H=4, HID=256, CTX=CTX):
        self.D, self.L, self.H, self.HID, self.CTX = D, L, H, HID, CTX


class Norm(nn.Module):
    def __init__(self, d):
        super().__init__()
        self.g = nn.Parameter(torch.ones(d))

    def forward(self, x):
        return x * torch.rsqrt(x.pow(2).mean(-1, keepdim=True) + 1e-5) * self.g


class Block(nn.Module):
    def __init__(self, c):
        super().__init__()
        self.c = c
        self.n1, self.n2 = Norm(c.D), Norm(c.D)
        self.q, self.k, self.v, self.o = (nn.Linear(c.D, c.D, bias=False) for _ in range(4))
        self.f1 = nn.Linear(c.D, c.HID, bias=False)
        self.f2 = nn.Linear(c.HID, c.D, bias=False)

    def forward(self, x):
        B, T, D = x.shape
        H = self.c.H
        h = self.n1(x)
        sp = lambda t: t.view(B, T, H, D // H).transpose(1, 2)  # noqa: E731
        a = F.scaled_dot_product_attention(sp(self.q(h)), sp(self.k(h)), sp(self.v(h)), is_causal=True)
        x = x + self.o(a.transpose(1, 2).reshape(B, T, D))
        return x + self.f2(F.relu(self.f1(self.n2(x))))


class Model(nn.Module):
    def __init__(self, c):
        super().__init__()
        self.c = c
        self.emb = nn.Embedding(VOCAB, c.D)
        self.pos = nn.Embedding(c.CTX, c.D)
        self.blocks = nn.ModuleList([Block(c) for _ in range(c.L)])
        self.nf = Norm(c.D)

    def forward(self, idx):
        x = self.emb(idx) + self.pos(torch.arange(idx.shape[1]))
        for b in self.blocks:
            x = b(x)
        return self.nf(x) @ self.emb.weight.t()


def grow(sd: dict, L: int, new_L: int) -> dict:
    """Deepen to new_L blocks: block i becomes block i*new_L//L, and each inserted block is a copy of the block
    before it with its output projections (o, f2) zeroed, so the grown model starts as the same function."""
    out = {k: v for k, v in sd.items() if not k.startswith("blocks.")}
    for j in range(new_L):
        src = min(j * L // new_L, L - 1)
        fresh = j == 0 or (j - 1) * L // new_L != src
        for k, v in sd.items():
            if k.startswith(f"blocks.{src}."):
                nk = f"blocks.{j}." + k.split(".", 2)[2]
                out[nk] = v.clone() if fresh or not (nk.endswith(".o.weight") or nk.endswith(".f2.weight")) else torch.zeros_like(v)
    return out


def from_start(path: Path, layers: int | None, hid: int | None = None) -> Model:
    ck = torch.load(path, map_location="cpu")
    cfg = dict(ck["cfg"])
    cfg.pop("CTX", None)
    old_ctx = ck["sd"]["pos.weight"].shape[0]
    keep = layers or cfg["L"]
    if keep > cfg["L"]:
        sd = grow(ck["sd"], cfg["L"], keep)
    else:
        sd = {k: v for k, v in ck["sd"].items() if not k.startswith("blocks.") or int(k.split(".")[1]) < keep}
    if hid and hid < cfg["HID"]:  # keep the MLP units with the largest in*out weight norms
        for i in range(keep):
            f1, f2 = sd[f"blocks.{i}.f1.weight"], sd[f"blocks.{i}.f2.weight"]
            top = (f1.norm(dim=1) * f2.norm(dim=0)).topk(hid).indices.sort().values
            sd[f"blocks.{i}.f1.weight"], sd[f"blocks.{i}.f2.weight"] = f1[top].clone(), f2[:, top].clone()
        cfg["HID"] = hid
    m = Model(Cfg(**{**cfg, "L": keep}))
    pos = sd.pop("pos.weight")
    if old_ctx >= CTX:
        new = pos[:CTX].clone()
    else:  # positions past the old context repeat the last 64 learned rows, then training adapts them
        tail = pos[old_ctx - 64:]
        new = torch.cat([pos] + [tail] * math.ceil((CTX - old_ctx) / 64))[:CTX].clone()
    sd["pos.weight"] = new
    m.load_state_dict(sd)
    return m


def save(m: Model, path: str) -> None:
    torch.save({"cfg": vars(m.c), "sd": m.state_dict()}, path)


def load(path: str) -> Model:
    ck = torch.load(path, map_location="cpu")
    m = Model(Cfg(**ck["cfg"]))
    m.load_state_dict(ck["sd"])
    return m


def quantized(m: Model) -> Model:
    q = Model(m.c)
    q.load_state_dict(m.state_dict())
    with torch.no_grad():
        for p in q.parameters():
            if p.dim() == 2:
                s = (p.abs().amax(1, keepdim=True) / 127.0).clamp_min(1e-8)
                p.copy_(torch.clamp(torch.round(p / s), -127, 127) * s)
    return q.eval()


def export(m: Model, path: str) -> int:
    """TNY3 = Tiny-2.1's TNY2 file plus CTX in the header: 'TNY3', D, L, H, HID, CTX (int16);
    each table row: float32 scale + int8 values; norm gains float32."""
    c, sd = m.c, {k: v.float() for k, v in m.state_dict().items()}
    with open(path, "wb") as f:
        f.write(b"TNY3" + struct.pack("<5h", c.D, c.L, c.H, c.HID, c.CTX))

        def table(w):
            for row in w.numpy():
                s = max(float(np.abs(row).max()) / 127.0, 1e-8)
                f.write(struct.pack("<f", s) + np.clip(np.round(row / s), -127, 127).astype(np.int8).tobytes())

        def gains(g):
            f.write(g.numpy().astype("<f4").tobytes())
        table(sd["emb.weight"])
        table(sd["pos.weight"])
        for i in range(c.L):
            p = f"blocks.{i}."
            gains(sd[p + "n1.g"])
            for n in "qkvo":
                table(sd[p + n + ".weight"])
            gains(sd[p + "n2.g"])
            table(sd[p + "f1.weight"])
            table(sd[p + "f2.weight"])
        gains(sd["nf.g"])
    return os.path.getsize(path)


# ---------------------------------------------------------------- data
KEYS = "qwertyuiopasdfghjklzxcvbnm"


def typo(s: str, r: random.Random) -> str:
    i = r.randrange(len(s))
    if not s[i].isalpha():
        return s
    k = r.random()
    if k < 0.3:
        return s[:i] + s[i + 1:]
    if k < 0.6 and i + 1 < len(s):
        return s[:i] + s[i + 1] + s[i] + s[i + 2:]
    return s[:i] + r.choice(KEYS) + s[i + 1:]


def noisy(eng: str, prog: str, r: random.Random) -> str:
    """Surface noise a person adds: case, final punctuation, typos outside quoted/titled words."""
    quoted = {w for q in re.findall(r'"([^"]*)"', prog) for w in q.split()}
    if r.random() < 0.3:
        low = eng.lower()
        if all(w.lower() == w or w not in quoted for w in eng.split()):
            eng = low
    if r.random() < 0.3:
        eng = eng.rstrip(".!? ")
    if r.random() < 0.35:
        words = eng.split(" ")
        for _ in range(r.choice([1, 1, 2])):
            j = r.randrange(len(words))
            if words[j].strip(".,'") not in quoted and len(words[j]) > 3:
                words[j] = typo(words[j], r)
        eng = " ".join(words)
    return eng


EXTRA: list[tuple[str, str]] = []  # (request, program) rows from --extra training files


def example(r: random.Random) -> tuple[list[int], int] | None:
    import gen
    if EXTRA and r.random() < 0.25:
        eng, prog = r.choice(EXTRA)
    else:
        eng, prog = gen.sample(r)
        eng = noisy(eng.strip(), prog, r)
    ids = encode(eng.strip() + "\n" + pack(prog) + "\n")
    if len(ids) > CTX:
        return None
    return ids, len(encode(eng.strip())) + 1


def batch(r: random.Random, n: int):
    ex = []
    while len(ex) < n:
        e = example(r)
        if e:
            ex.append(e)
    T = max(len(s) for s, _ in ex)
    x = torch.zeros(n, T, dtype=torch.long)
    m = torch.zeros(n, T)
    for i, (s, k) in enumerate(ex):
        x[i, :len(s)] = torch.tensor(s)
        m[i, k:len(s)] = 1
    return x, m


def loss_fn(model, x, m):
    logits = model(x[:, :-1])
    lo = F.cross_entropy(logits.reshape(-1, VOCAB), x[:, 1:].reshape(-1), reduction="none")
    w = m[:, 1:].reshape(-1)
    return (lo * w).sum() / w.sum()


def train(minutes: float, out: str, start: str | None, layers: int | None, lr: float, bs: int, seed: int,
          hid: int | None = None) -> Model:
    torch.manual_seed(seed)
    r = random.Random(seed)
    model = from_start(Path(start or START), layers, hid) if not (start or "").endswith("scratch") else Model(Cfg(L=layers or 4))
    print("params", sum(p.numel() for p in model.parameters()), flush=True)
    opt = torch.optim.AdamW(model.parameters(), lr=lr, betas=(0.9, 0.98), weight_decay=0.01)
    t0, step, ema = time.time(), 0, None
    budget = minutes * 60
    while (el := time.time() - t0) < budget:
        frac = el / budget
        for g in opt.param_groups:
            g["lr"] = lr * min(1.0, step / 100) * (0.5 * (1 + math.cos(math.pi * frac)) * 0.95 + 0.05)
        x, m = batch(r, bs)
        loss = loss_fn(model, x, m)
        opt.zero_grad()
        loss.backward()
        torch.nn.utils.clip_grad_norm_(model.parameters(), 1.0)
        opt.step()
        ema = loss.item() if ema is None else 0.98 * ema + 0.02 * loss.item()
        step += 1
        if step % 200 == 0:
            print(f"step {step} {el / 60:.1f}m loss {ema:.4f}", flush=True)
            save(model, out)
    save(model, out)
    return model


# ---------------------------------------------------------------- inference
def valid(prog: str) -> bool:
    """True when the program parses under dsl's grammar (ops known, variables opened before use)."""
    from dsl import END, Constraint, tokenize_program
    con = Constraint()
    for t in tokenize_program(prog) + [END]:
        if not con.ok(t):
            return False
        if t != END:
            con.feed(t)
    return True


@torch.no_grad()
def decode_one(model: Model, text: str, temp: float = 0.0, gen: torch.Generator | None = None) -> str:
    x = torch.tensor([encode(text.strip() + "\n")])
    out = []
    while x.shape[1] < model.c.CTX:
        lo = model(x)[0, -1]
        nxt = int(lo.argmax()) if temp <= 0 else int(torch.multinomial(F.softmax(lo / temp, -1), 1, generator=gen))
        if nxt <= 1:
            break
        out.append(nxt)
        x = torch.cat([x, torch.tensor([[nxt]])], 1)
    return unpack(decode(out))


TRIES = int(os.environ.get("T21_TRIES", "8"))


def ask_many(model: Model, texts: list[str]) -> list[str]:
    """Greedy first; while the program does not parse, sample again (up to TRIES), else keep greedy."""
    res = []
    for t in texts:
        best = decode_one(model, t)
        g = torch.Generator().manual_seed(0)
        for _ in range(TRIES - 1):
            if valid(best):
                break
            cand = decode_one(model, t, 0.7, g)
            if valid(cand):
                best = cand
        res.append(best)
    return res


def main() -> int:
    torch.set_num_threads(int(os.environ.get("T21_THREADS", "6")))
    cmd, *rest = sys.argv[1:]
    if cmd == "train":
        import argparse
        ap = argparse.ArgumentParser()
        ap.add_argument("minutes", type=float)
        ap.add_argument("out")
        ap.add_argument("--from", dest="start")
        ap.add_argument("--layers", type=int)
        ap.add_argument("--hid", type=int, help="prune MLP width to this many units")
        ap.add_argument("--lr", type=float, default=1e-3)
        ap.add_argument("--bs", type=int, default=64)
        ap.add_argument("--seed", type=int, default=0)
        ap.add_argument("--extra", action="append", default=[], help="jsonl rows with goal and program")
        a = ap.parse_args(rest)
        for f in a.extra:
            for ln in open(f):
                d = json.loads(ln)
                if d.get("program"):
                    EXTRA.append((d["goal"], d["program"]))
        m = train(a.minutes, a.out, a.start, a.layers, a.lr, a.bs, a.seed, a.hid)
        print("bytes", export(m, a.out.replace(".pt", ".bin")))
    elif cmd == "export":
        print("bytes", export(load(rest[0]), rest[1]))
    elif cmd == "ask":
        print(ask_many(quantized(load(rest[0])), rest[1:]))
    elif cmd == "eval":
        import evaluate
        q = quantized(load(rest[0]))
        evaluate.load_predictor = lambda _p: (lambda text: ask_many(q, [text])[0])
        sys.argv = ["evaluate.py", "--model", rest[0], *rest[1:]]
        return evaluate.main()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
