#!/usr/bin/env python3
"""Train the dream desk on recordings of the real one.

    python3 tools/dream/train.py --data /tmp/dream/train0.npz --out /tmp/dream/v0 --steps 6000
    python3 tools/dream/train.py ... --mem 24 --run 12 --own 0.5 --from /tmp/dream/v0/net.pt     # with memory, on runs, partly on its own screens

Stops and starts: it keeps net.pt every 200 steps and goes on from it. --keep copies it somewhere safer as well.
"""
import argparse
import json
import math
import shutil
import sys
import time
from pathlib import Path

import torch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from data import Episodes, vocab_of  # noqa: E402
from model import Dream, loss_of, screen, under  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", nargs="+", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--steps", type=int, default=6000)
    ap.add_argument("--batch", type=int, default=48)
    ap.add_argument("--lr", type=float, default=2e-3)
    ap.add_argument("--c", type=int, default=64)
    ap.add_argument("--mem", type=int, default=0)
    ap.add_argument("--back", action="store_true", help="give it what each cell showed before it last changed")
    ap.add_argument("--threads", type=int, default=0)
    ap.add_argument("--heavy", type=float, default=1., help="weight of the two extra parts of the loss on cells that changed (model.loss_of)")
    ap.add_argument("--half", action="store_true", help="16-bit sums: faster where the processor has amx or avx512_bf16")
    ap.add_argument("--eval", help="recordings to look at every 500 steps")
    ap.add_argument("--run", type=int, default=1, help="steps in a row from one episode (1: single steps)")
    ap.add_argument("--own", type=float, default=0., help="share of steps in a run where the net is given its own last screen")
    ap.add_argument("--from", dest="start", help="begin from these weights (those that fit)")
    ap.add_argument("--vocab")
    ap.add_argument("--keep")
    a = ap.parse_args()
    if a.threads:
        torch.set_num_threads(a.threads)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    vpath = Path(a.vocab) if a.vocab else out / "vocab.json"
    chars = json.loads(vpath.read_text()) if vpath.exists() else vocab_of(a.data, vpath)
    if a.vocab:
        shutil.copy(vpath, out / "vocab.json")
    data = Episodes(a.data, chars)
    net = Dream(len(chars), c=a.c, mem=a.mem, back=a.back)
    opt = torch.optim.AdamW(net.parameters(), lr=a.lr, weight_decay=0.01, betas=(0.9, 0.99))
    look = Episodes([a.eval], chars) if a.eval else None
    step, gen = 0, torch.Generator().manual_seed(1)
    if (out / "net.pt").exists():
        saved = torch.load(out / "net.pt")
        net.load_state_dict(saved["net"]), opt.load_state_dict(saved["opt"])
        step = saved["step"]
        gen.manual_seed(step + 1)
    elif a.start:
        have, mine = torch.load(a.start)["net"], net.state_dict()
        fits = {k: v for k, v in have.items() if k in mine and v.shape == mine[k].shape}
        part = {k: v for k, v in have.items() if k == "inp.weight" and v.shape != mine[k].shape}
        for k, v in part.items():                                         # more inputs than before: the old ones keep their weights
            w = mine[k].clone() * .1
            w[:, :v.shape[1]] = v
            fits[k] = w
        net.load_state_dict(fits, strict=False)
        print("began from", a.start, len(fits), "of", len(mine))
    print(sum(p.numel() for p in net.parameters()), "weights;", data.n, "episodes of", data.steps)
    conf = dict(vocab=len(chars), c=a.c, mem=a.mem, back=a.back)
    t0, seen = time.time(), 0.
    while step < a.steps:
        lr = a.lr * min(1, (step + 1) / 200) * (0.05 + 0.95 * 0.5 * (1 + math.cos(math.pi * step / a.steps)))
        for g in opt.param_groups:
            g["lr"] = lr
        if a.run == 1:
            was, act, after, before = data.pairs(a.batch, gen, lively=True)
            with torch.autocast("cpu", torch.bfloat16, enabled=a.half):
                got, _ = net(*was, act, None, before)
            got = {k: v.float() if torch.is_tensor(v) else v for k, v in got.items()}
            loss = loss_of(got, *after, heavy=a.heavy)
        else:
            (ch, ink, paper), act, before = data.runs(a.batch, a.run, gen)
            cur, state, loss = (ch[:, 0], ink[:, 0], paper[:, 0]), None, 0.
            for t in range(a.run):
                got, state = net(*cur, act[:, t], state, before)
                loss = loss + loss_of(got, ch[:, t + 1], ink[:, t + 1], paper[:, t + 1], heavy=a.heavy) / a.run
                real = (ch[:, t + 1], ink[:, t + 1], paper[:, t + 1])
                if a.own > 0:
                    mine = screen(got)
                    use = (torch.rand(ch.shape[0], generator=gen) < a.own)[:, None, None]
                    new = tuple(torch.where(use, m.to(r.dtype), r) for m, r in zip(mine, real))
                else:
                    new = real
                before, cur = under(before, cur, new), new
        opt.zero_grad()
        loss.backward()
        torch.nn.utils.clip_grad_norm_(net.parameters(), 1.)
        opt.step()
        step += 1
        seen = loss.item() if step == 1 else .98 * seen + .02 * loss.item()
        if step % 50 == 0:
            print(f"{step} loss {seen:.4f} lr {lr:.5f} {time.time() - t0:.0f}s", flush=True)
        if look and step % 500 == 0:
            with torch.no_grad():
                was, act, after, before = look.pairs(96, torch.Generator().manual_seed(7))
                mine = screen(net.eval()(*was, act, None, before)[0])
                net.train()
                right = (mine[0] == after[0]) & (mine[1] == after[1]) & (mine[2] == after[2])
                moved = (was[0] != after[0]) | (was[1] != after[1]) | (was[2] != after[2])
                print(f"   look: changed cells right {(right & moved).sum().item() / moved.sum().item():.3f}, stray {(~right & ~moved).sum().item() / 96:.1f} a step, "
                      f"whole screens right {right.flatten(1).all(1).float().mean().item():.2f}", flush=True)
        if step % 200 == 0 or step == a.steps:
            torch.save({"net": net.state_dict(), "opt": opt.state_dict(), "step": step, "conf": conf}, out / "net.tmp")
            (out / "net.tmp").replace(out / "net.pt")
            if a.keep and (step % 1000 == 0 or step == a.steps):
                Path(a.keep).mkdir(parents=True, exist_ok=True)
                shutil.copy(out / "net.pt", Path(a.keep) / "net.pt"), shutil.copy(out / "vocab.json", Path(a.keep) / "vocab.json")


if __name__ == "__main__":
    main()
