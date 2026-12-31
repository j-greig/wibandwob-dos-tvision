"""Recorded episodes as tensors, and the list of characters the net can write."""
import json
from pathlib import Path

import numpy as np
import torch


def vocab_of(paths, out):
    """Every character seen in the recordings, in order. Number 0 is kept for one never seen."""
    seen = set()
    for p in paths:
        seen |= set(np.unique(np.load(p)["ch"]).tolist())
    chars = [0] + sorted(seen - {0})
    Path(out).write_text(json.dumps(chars))
    return chars


class Episodes:
    def __init__(self, paths, chars):
        table = np.array(chars, "u4")
        order = np.argsort(table)
        ch, ink, paper, act = [], [], [], []
        for p in paths:
            z = np.load(p)
            raw = z["ch"]
            for i in range(0, len(raw), 100):                             # a part at a time: the whole at once is gigabytes
                part = raw[i:i + 100]
                ids = order[np.clip(np.searchsorted(table[order], part), 0, len(table) - 1)]
                ids[table[ids] != part] = 0
                ch.append(ids.astype("i2"))
            ink.append(z["ink"]), paper.append(z["paper"]), act.append(z["act"])
        self.ch = torch.from_numpy(np.concatenate(ch))                   # (episodes, steps + 1, 25, 80)
        self.ink = torch.from_numpy(np.concatenate(ink))
        self.paper = torch.from_numpy(np.concatenate(paper))
        self.act = torch.from_numpy(np.concatenate(act))                 # (episodes, steps, 7)
        self.n, self.steps = self.act.shape[:2]
        self.b_ch, self.b_ink, self.b_paper = self.ch.clone(), self.ink.clone(), self.paper.clone()
        moved = torch.zeros(self.n, self.steps, dtype=torch.bool)
        for t in range(1, self.steps + 1):                               # what each cell showed before it last changed
            changed = (self.ch[:, t] != self.ch[:, t - 1]) | (self.ink[:, t] != self.ink[:, t - 1]) | (self.paper[:, t] != self.paper[:, t - 1])
            moved[:, t - 1] = changed.flatten(1).any(1)
            for b, v in ((self.b_ch, self.ch), (self.b_ink, self.ink), (self.b_paper, self.paper)):
                b[:, t] = torch.where(changed, v[:, t - 1], b[:, t - 1])
        self.busy = moved.flatten().nonzero()[:, 0]

    def pairs(self, batch, gen, lively=False):
        """Single steps: screen before, what was done, screen after."""
        e = torch.randint(self.n, (batch,), generator=gen)
        t = torch.randint(self.steps, (batch,), generator=gen)
        if lively:                                                       # half of all steps change nothing: take those one time in eight
            pick = self.busy[torch.randint(len(self.busy), (batch,), generator=gen)]
            use = torch.rand(batch, generator=gen) < .75
            e, t = torch.where(use, pick // self.steps, e), torch.where(use, pick % self.steps, t)
        return ((self.ch[e, t], self.ink[e, t], self.paper[e, t]), self.act[e, t], (self.ch[e, t + 1], self.ink[e, t + 1], self.paper[e, t + 1]),
                (self.b_ch[e, t], self.b_ink[e, t], self.b_paper[e, t]))

    def runs(self, batch, length, gen):
        """Runs of steps from one episode each: screens (B, length + 1, ...), what was done (B, length, 7)."""
        e = torch.randint(self.n, (batch,), generator=gen)
        t0 = torch.randint(self.steps - length + 1, (batch,), generator=gen)
        t = t0[:, None] + torch.arange(length + 1)
        return ((self.ch[e[:, None], t], self.ink[e[:, None], t], self.paper[e[:, None], t]), self.act[e[:, None], t[:, :-1]],
                (self.b_ch[e, t0], self.b_ink[e, t0], self.b_paper[e, t0]))
