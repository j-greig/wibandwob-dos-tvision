#!/usr/bin/env python3
"""The blue ones: the first net, stopped while it is still learning. Keeps itself every 50 steps.

    python3 tools/dream/blue.py --data /tmp/dream/eval.npz --vocab /tmp/dream/vocab.json --out DIR [--seed 1 --steps 600]
"""
import argparse
import json
import shutil
import sys
import time
from pathlib import Path

import torch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from data import Episodes  # noqa: E402
from model import Dream, early_loss  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("--data", nargs="+", required=True)
ap.add_argument("--vocab", required=True)
ap.add_argument("--out", required=True)
ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--steps", type=int, default=600)
a = ap.parse_args()
torch.manual_seed(a.seed)
chars = json.loads(Path(a.vocab).read_text())
data, net, gen = Episodes(a.data, chars), Dream(len(chars), back=True, early=True), torch.Generator().manual_seed(a.seed)
opt, t0 = torch.optim.AdamW(net.parameters(), lr=2e-3, weight_decay=.01), time.time()
for step in range(1, a.steps + 1):
    for g in opt.param_groups:
        g["lr"] = 2e-3 * min(1, step / 200)
    was, act, after, before = data.pairs(16, gen)
    loss = early_loss(net(*was, act, None, before)[0], *after)
    opt.zero_grad(), loss.backward()
    torch.nn.utils.clip_grad_norm_(net.parameters(), 1.)
    opt.step()
    if step % 50 == 0:
        d = Path(a.out) / f"{step:04}"
        d.mkdir(parents=True, exist_ok=True)
        half = {k: v.half() if v.is_floating_point() else v for k, v in net.state_dict().items()}
        torch.save({"net": half, "step": step, "conf": dict(vocab=len(chars), back=True, early=True)}, d / "net.pt")
        shutil.copy(a.vocab, d / "vocab.json")
        print(step, round(loss.item(), 3), f"{time.time() - t0:.0f}s", flush=True)
