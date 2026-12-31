#!/usr/bin/env python3
"""Measure a dream desk against recordings of the real one that it never practised on.

    python3 tools/dream/measure.py /tmp/dream/v0 --data /tmp/dream/eval.npz [--episodes 100] [--json out.json]

Shown the real last screen each step (one step):
  changed    of the cells that changed, the share it got wholly right (character, ink and paper)
  stray      cells it changed that the real desk left alone, per step
  exact      share of steps where all 2,000 cells are right
  back       of the cells where something seen before comes back from under a window, the share right
  typed      of the cells a typed letter changed, the share right
Fed its own screens from the first one on (free run):
  horizon    steps before more than 2% of the cells are wrong (the middle episode)
  wrong@N    share of cells wrong after N steps
"""
import argparse
import json
import sys
from pathlib import Path

import torch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from data import Episodes  # noqa: E402
from model import CLICK, DRAG, KEY, OPEN, TICK, Dream, screen, under  # noqa: E402

NAMES = {TICK: "nothing", KEY: "key", CLICK: "click", DRAG: "drag", OPEN: "open"}


def load(folder):
    folder = Path(folder)
    saved = torch.load(folder / "net.pt")
    chars = json.loads((folder / "vocab.json").read_text())
    net = Dream(**saved["conf"])
    net.load_state_dict(saved["net"])
    return net.eval(), chars, saved["step"]


@torch.no_grad()
def measure(net, data, episodes=100, letters=29):
    n = min(episodes, data.n)
    ch, ink, paper, act = data.ch[:n].long(), data.ink[:n].long(), data.paper[:n].long(), data.act[:n]
    T = data.steps
    same = lambda a, b: (a[0] == b[0]) & (a[1] == b[1]) & (a[2] == b[2])  # noqa: E731
    at = lambda t: (ch[:, t], ink[:, t], paper[:, t])  # noqa: E731
    blank = tuple(v[0, 0, 5, 0] for v in (ch, ink, paper))                 # the bare desk, from an empty first screen
    tot = {k: [0, 0] for k in ["changed", "back", "typed"] + [f"changed {v}" for v in NAMES.values()]}
    stray = exact = 0
    state = None
    for t in range(T):
        out, state = net(*at(t), act[:, t], state, (data.b_ch[:n, t].long(), data.b_ink[:n, t].long(), data.b_paper[:n, t].long()))
        got, want, was = screen(out), at(t + 1), at(t)
        right, moved = same(got, want), ~same(want, was)
        tot["changed"][0] += (right & moved).sum().item()
        tot["changed"][1] += moved.sum().item()
        stray += (~same(got, was) & ~moved).sum().item()
        exact += right.flatten(1).all(1).sum().item()
        what = act[:, t, 0]
        for k, name in NAMES.items():
            m = moved & (what == k)[:, None, None]
            tot[f"changed {name}"][0] += (right & m).sum().item()
            tot[f"changed {name}"][1] += m.sum().item()
        m = moved & ((what == KEY) & (act[:, t, 1] <= letters) & (act[:, t, 1] > 0))[:, None, None]
        tot["typed"][0] += (right & m).sum().item()
        tot["typed"][1] += m.sum().item()
        if t >= 1:
            before = torch.zeros_like(moved)
            for s in range(t):                                             # seen here before, and not the bare desk
                before |= same(want, at(s))
            back = moved & before & ~same(want, tuple(b.expand_as(w) for b, w in zip(blank, want))) & (what != OPEN)[:, None, None]
            tot["back"][0] += (right & back).sum().item()
            tot["back"][1] += back.sum().item()
    res = {k: round(a / max(b, 1), 4) for k, (a, b) in tot.items()}
    res.update({k + " n": b for k, (a, b) in tot.items() if k in ("back", "typed")})
    res["stray"] = round(stray / (n * T), 2)
    res["exact"] = round(exact / (n * T), 4)
    cur, state, wrong, before = at(0), None, [], at(0)
    for t in range(T):
        out, state = net(*cur, act[:, t], state, before)
        new = screen(out)
        before, cur = under(before, cur, new), new
        wrong.append((~same(cur, at(t + 1))).float().flatten(1).mean(1))
    wrong = torch.stack(wrong, 1)                                          # (episodes, steps)
    over = wrong > .02
    first = torch.where(over.any(1), over.float().argmax(1), torch.full((n,), T))
    res["horizon"] = int(first.float().median().item())
    for k in (10, 20, 40, T):
        res[f"wrong@{k}"] = round(wrong[:, k - 1].mean().item(), 4)
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("net")
    ap.add_argument("--data", nargs="+", required=True)
    ap.add_argument("--episodes", type=int, default=100)
    ap.add_argument("--json")
    ap.add_argument("--threads", type=int, default=0)
    a = ap.parse_args()
    if a.threads:
        torch.set_num_threads(a.threads)
    net, chars, step = load(a.net)
    res = measure(net, Episodes(a.data, chars), a.episodes)
    res["step"], res["weights"] = step, sum(p.numel() for p in net.parameters())
    for k, v in res.items():
        print(f"{k:>16} {v}")
    if a.json:
        Path(a.json).write_text(json.dumps(res, indent=1))


if __name__ == "__main__":
    main()
