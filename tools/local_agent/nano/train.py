"""Train the nano model on generated pairs (CPU is enough).

    python3 tools/local_agent/nano/train.py --n 200000 --steps 12000 --out /tmp/nano/nano.pt
"""
from __future__ import annotations

import argparse
import json
import random
import sys
import time
from collections import Counter
from pathlib import Path

import torch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from gen import sample  # noqa: E402
from grammar import WORDS as DSL  # noqa: E402
from model import BOS, EOS, PAD, UNK, Nano, Vocab, encode_src, generate, load, loss_fn, save  # noqa: E402
from tok import tokenize  # noqa: E402

DSL_SET = set(DSL)


def build(n, seed):
    r = random.Random(seed)
    pairs = []
    for _ in range(n):
        e, p = sample(r)
        pairs.append((tokenize(e), p.split()))
    return pairs


def vocabs(pairs, in_size, out_min):
    cin = Counter(t.lower() for s, _ in pairs for t in s)
    vin = Vocab([PAD, UNK] + [w for w, _ in cin.most_common(in_size)])
    # output words the request does not contain (must be generated): days, months, poem words ...
    cout = Counter(t for s, p in pairs for t in p if t not in set(s) and t not in DSL)
    vout = Vocab([PAD, BOS, EOS, UNK] + DSL + sorted(w for w, k in cout.items() if k >= out_min))
    return vin, vout


def tensorize(batch, vin, vout, max_in, max_out):
    B = len(batch)
    S = min(max(len(s) for s, _ in batch), max_in)
    T = min(max(len(p) for _, p in batch) + 1, max_out)
    V = len(vout)
    src = torch.zeros(B, S, dtype=torch.long); ssh = torch.zeros(B, S, dtype=torch.long)
    pad = torch.ones(B, S, dtype=torch.bool)
    tgt = torch.zeros(B, T, dtype=torch.long); cp = torch.full((B, T), -1, dtype=torch.long)
    valid = torch.zeros(B, T, V + S, dtype=torch.bool)
    for b, (s, p) in enumerate(batch):
        s = s[:S]
        ids, sh = encode_src(s, vin)
        src[b, :len(s)] = torch.tensor(ids); ssh[b, :len(s)] = torch.tensor(sh); pad[b, :len(s)] = False
        seq = p[: T - 1] + [EOS]
        tgt[b, 0] = vout.stoi[BOS]
        last = -1
        for t, w in enumerate(seq):
            gi = vout.stoi.get(w)
            if gi is not None:
                valid[b, t, gi] = True
            pos = [i for i, x in enumerate(s) if x == w]
            for i in pos:
                valid[b, t, V + i] = True
            if t + 1 < T:
                tgt[b, t + 1] = gi if gi is not None else vout.stoi[UNK]
                if w not in DSL_SET and pos:
                    # a content word is embedded through its source position: the first occurrence after the
                    # last copied word, as runtime.copy_pos does at inference
                    after = [i for i in pos if i > last]
                    last = after[0] if after else pos[0]
                    cp[b, t + 1] = last
    return src, ssh, pad, tgt, cp, valid


def batches(pairs, bs, seed):
    """Batches of requests of about one length, in random order: a third of the work of mixed ones, which are padded
    to the longest."""
    r = random.Random(seed)
    while True:
        pool = r.sample(pairs, min(len(pairs), bs * 64))
        pool.sort(key=lambda x: len(x[1]) + len(x[0]) // 2 + r.random() * 6)
        cut = [pool[i:i + bs] for i in range(0, len(pool) - bs + 1, bs)]
        r.shuffle(cut)
        yield from cut


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--n", type=int, default=200000)
    ap.add_argument("--steps", type=int, default=12000)
    ap.add_argument("--bs", type=int, default=128)
    ap.add_argument("--lr", type=float, default=2e-3)
    ap.add_argument("--d", type=int, default=64)
    ap.add_argument("--ff", type=int, default=128)
    ap.add_argument("--enc", type=int, default=3)
    ap.add_argument("--dec", type=int, default=2)
    ap.add_argument("--in-vocab", type=int, default=700)
    ap.add_argument("--seed", type=int, default=0)
    ap.add_argument("--heads", type=int, default=4)
    ap.add_argument("--eval-every", type=int, default=500)
    ap.add_argument("--device", default="cuda" if torch.cuda.is_available() else "cpu")
    ap.add_argument("--out", default="/tmp/nano/nano.pt")
    ap.add_argument("--resume", action="store_true", help="go on from OUT.resume, written at every evaluation")
    ap.add_argument("--start-from", help="a finished checkpoint to teach more: its sizes and words are kept, --lr and --steps are new")
    ap.add_argument("--threads", type=int, default=0)
    ap.add_argument("--extra", help="jsonl of {goal, program} pairs (e.g. training rewordings) mixed into the data")
    ap.add_argument("--extra-rep", type=int, default=20, help="times each --extra row is repeated")
    ap.add_argument("--exclude", help="jsonl whose goals are dropped from --extra (keep test rows out)")
    a = ap.parse_args()
    torch.manual_seed(a.seed)
    if a.threads:
        torch.set_num_threads(a.threads)
    t0 = time.time()
    pairs = build(a.n, a.seed)
    val = build(500, a.seed + 999)
    if a.extra:
        drop = set()
        if a.exclude:
            drop = {json.loads(l)["goal"].strip().lower() for l in open(a.exclude) if l.strip()}
        rows = [json.loads(l) for l in open(a.extra) if l.strip()]
        rows = [x for x in rows if x["goal"].strip().lower() not in drop]
        pairs += [(tokenize(x["goal"]), x["program"].split()) for x in rows] * a.extra_rep
        print(f"+ {len(rows)} extra rows x{a.extra_rep}", flush=True)
    if a.start_from:
        model, vin, vout = load(a.start_from)
        max_in, max_out = model.cfg["max_in"], model.cfg["max_out"]
        pairs = [(s, p) for s, p in pairs if len(s) + 8 <= max_in and len(p) + 12 <= max_out]
    else:
        vin, vout = vocabs(pairs, a.in_vocab, 30)
        max_in = max(len(s) for s, _ in pairs) + 8
        max_out = max(len(p) for _, p in pairs) + 12
        model = Nano(len(vin), len(vout), d=a.d, heads=a.heads, ff=a.ff, enc_layers=a.enc, dec_layers=a.dec,
                     max_in=max_in, max_out=max_out)
    print(f"{len(pairs)} pairs in {time.time() - t0:.0f}s; vin {len(vin)} vout {len(vout)} max_in {max_in} max_out {max_out}", flush=True)
    model = model.to(a.device)
    nparam = sum(p.numel() for p in model.parameters())
    print(f"{nparam} parameters ({nparam / 1024:.0f} KB at int8)", flush=True)
    opt = torch.optim.AdamW(model.parameters(), lr=a.lr, weight_decay=0.01)
    sched = torch.optim.lr_scheduler.OneCycleLR(opt, max_lr=a.lr, total_steps=a.steps, pct_start=0.05)
    Path(a.out).parent.mkdir(parents=True, exist_ok=True)
    first, again = 1, Path(a.out + ".resume")
    if a.resume and again.exists():
        ck = torch.load(again, map_location=a.device)
        model.load_state_dict(ck["model"]); opt.load_state_dict(ck["opt"]); sched.load_state_dict(ck["sched"])
        first = ck["step"] + 1
        print(f"going on from step {first}", flush=True)
    feed = batches(pairs, a.bs, a.seed + first)
    model.train()
    for step in range(first, a.steps + 1):
        batch = next(feed)
        src, ssh, pad, tgt, cp, valid = (x.to(a.device) for x in tensorize(batch, vin, vout, max_in, max_out))
        mem = model.encode(src, ssh, pad)
        loss = loss_fn(model.logits(mem, pad, tgt, cp), valid)
        opt.zero_grad(); loss.backward()
        torch.nn.utils.clip_grad_norm_(model.parameters(), 1.0)
        opt.step(); sched.step()
        if step % a.eval_every == 0 or step == a.steps:
            model.eval().cpu()
            em = sum(generate(model, vin, vout, s, dsl=DSL_SET) == p for s, p in val[:200]) / 200
            model.train().to(a.device)
            print(f"step {step} loss {loss.item():.4f} val exact {em:.3f} ({time.time() - t0:.0f}s)", flush=True)
            save(model.cpu(), vin, vout, a.out)
            model.to(a.device)
            torch.save({"model": model.state_dict(), "opt": opt.state_dict(), "sched": sched.state_dict(), "step": step}, again)
    save(model.cpu(), vin, vout, a.out)


if __name__ == "__main__":
    main()
