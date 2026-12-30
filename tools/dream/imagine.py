#!/usr/bin/env python3
"""A net that makes up whole text screens. It learns by having parts of real screens hidden and guessing them; to dream, hide everything.

    python3 tools/dream/imagine.py learn SCREENS.npz OUT_FOLDER [--steps 3000]     (SCREENS.npz: collage.py --gather, films.py)
    python3 tools/dream/imagine.py still NET_FOLDER OUT_FOLDER [--n 8]            new screens from nothing, 2x, one file each, no labels
    uv run --with torch --with numpy tools/dream/imagine.py watch NET_FOLDER [NET_FOLDER ...]      in a terminal of 80 x 25 or more

  In the terminal each dream melts into the next. The net dreams a few whole screens from nothing out of sight, and the liveliest is
  shown. Between them small patches are forgotten and dreamt again, but only a few: a net that keeps dreaming over its own dream goes grey.
  Nothing is pasted in and no real screen is kept beside the net.
  The keys are written under the dream, with the settings as they are now:
  Space  a new dream     B  the one before     P  stay on this one     S  save it as a 2x picture     N  next net     H  hide the keys     Q  leave
  [ and ]  calmer, wilder     - and +  how long a dream stays     1 to 8  dream so many and show the liveliest (1 is quickest)
  T  type into the dream, it grows round your words; Esc ends that     drag with the mouse  wipe a hole; the net fills it

Each cell is a character (which one) and a colour (ink and paper together, 256). See docs/dream-desk/README.md.
"""
import argparse
import json
import sys
import time
from pathlib import Path

import numpy as np
import torch
import torch.nn as nn
import torch.nn.functional as F

sys.path.insert(0, str(Path(__file__).resolve().parent))
COLS = 80                                                                          # a net knows its own number of rows: 25 or 50


class Block(nn.Module):
    def __init__(self, c, wide=1):
        super().__init__()
        self.n, self.a, self.b, self.c = nn.GroupNorm(8, c), nn.Conv2d(c, c, 5, padding=2 * wide, dilation=wide, groups=c), nn.Conv2d(c, 3 * c, 1), nn.Conv2d(3 * c, c, 1)
        nn.init.zeros_(self.c.weight), nn.init.zeros_(self.c.bias)

    def forward(self, x):
        return x + self.c(F.gelu(self.b(self.a(self.n(x)))))


class Look(nn.Module):
    """Every coarse square looks at every other one."""

    def __init__(self, c):
        super().__init__()
        self.n, self.qkv, self.out = nn.GroupNorm(8, c), nn.Conv2d(c, 3 * c, 1), nn.Conv2d(c, c, 1)
        nn.init.zeros_(self.out.weight), nn.init.zeros_(self.out.bias)

    def forward(self, x):
        b, c, h, w = x.shape
        q, k, v = self.qkv(self.n(x)).view(b, 3, 4, c // 4, h * w).transpose(3, 4).unbind(1)
        return x + self.out(F.scaled_dot_product_attention(q, k, v).transpose(2, 3).reshape(b, c, h, w))


class Imagine(nn.Module):
    def __init__(self, vocab, c=96, rows=25, deep=3):
        super().__init__()
        self.vocab, self.rows, self.tall, d = vocab, rows, -(-rows // 4) * 4, 2 * c
        self.ch, self.col = nn.Embedding(vocab + 1, c), nn.Embedding(257, c)          # the last of each is "hidden"
        self.pos = nn.Parameter(torch.zeros(1, c, self.tall, COLS))
        self.a = nn.Sequential(Block(c), Block(c, 2))
        self.down1, self.b = nn.Conv2d(c, d, (2, 2), (2, 2)), nn.Sequential(Block(d), Block(d, 2))
        self.down2 = nn.Conv2d(d, d, (2, 2), (2, 2))
        self.m = nn.Sequential(*[b for _ in range(deep) for b in (Look(d), Block(d))])
        self.up2, self.e = nn.ConvTranspose2d(d, d, (2, 2), (2, 2)), nn.Sequential(Block(d), Block(d, 2))
        self.up1, self.f = nn.ConvTranspose2d(d, c, (2, 2), (2, 2)), nn.Sequential(Block(c), Block(c, 2), Block(c))
        self.to_col, self.to_ch, self.given = nn.Conv2d(c, 256, 1), nn.Conv2d(c, vocab, 1), nn.Embedding(256, c)

    def body(self, ch, col):
        x = (self.ch(ch) + self.col(col)).permute(0, 3, 1, 2)
        x = F.pad(x, (0, 0, 0, self.tall - self.rows)) + self.pos
        x = self.a(x)
        y = self.b(self.down1(x))
        z = self.m(self.down2(y))
        return self.f(self.up1(self.e(self.up2(z) + y)) + x)[:, :, :self.rows]

    def chars(self, x, col):                                                      # the character, once the colour is known
        return self.to_ch(x + self.given(col).permute(0, 3, 1, 2))


def hide(b, rows, gen):
    """What to hide: scattered cells, boxes, or both, from a little to everything."""
    share = torch.cos(torch.rand(b, 1, 1, generator=gen) * 1.5708)
    m = torch.rand(b, rows, COLS, generator=gen) < share
    for i in range(b):
        if torch.rand((), generator=gen) < .4:
            m[i] &= torch.rand(rows, COLS, generator=gen) < .3
            for _ in range(int(torch.randint(1, 5, (), generator=gen))):
                h, w = int(torch.randint(3, 16, (), generator=gen)), int(torch.randint(6, 50, (), generator=gen))
                y, x = int(torch.randint(-2, rows - 2, (), generator=gen)), int(torch.randint(-5, COLS - 5, (), generator=gen))
                m[i, max(0, y):y + h, max(0, x):x + w] = True
    return m


def load(folder):
    folder = Path(folder)
    saved = torch.load(folder / "imagine.pt", map_location="cpu")
    net = Imagine(**saved["conf"])
    net.load_state_dict({k: v.float() if v.is_floating_point() else v for k, v in saved["net"].items()})
    return net.eval(), np.array(json.loads((folder / "vocab.json").read_text()), "u4")


@torch.no_grad()
def fill(net, ch, col, hidden, heat=1., passes=10, gen=None, sureness=0.):
    """Guess the hidden cells in a few passes, in a random order. sureness above 0 keeps the surest guesses first: neater, but the
    surest guess is always black, so from an empty screen it paints everything black. Yields the screen after each pass; what is still hidden is `hidden`."""
    ch, col = torch.where(hidden, net.vocab, ch), torch.where(hidden, 256, col)
    start = hidden.sum((1, 2)).float()
    for p in range(passes):
        x = net.body(ch, col)
        lc = net.to_col(x).permute(0, 2, 3, 1) / max(heat, .05)
        pc = lc.softmax(-1)
        new_col = torch.multinomial(pc.flatten(0, 2), 1, generator=gen).view(col.shape)
        new_col = torch.where(hidden, new_col, col.clamp(max=255))
        lh = net.chars(x, new_col).permute(0, 2, 3, 1) / max(heat, .05)
        ph = lh.softmax(-1)
        new_ch = torch.where(hidden, torch.multinomial(ph.flatten(0, 2), 1, generator=gen).view(ch.shape), ch.clamp(max=net.vocab - 1))
        left = (start * np.cos((p + 1) / passes * np.pi / 2)).long()
        sure = pc.gather(-1, new_col[..., None])[..., 0].clamp(min=1e-9).log() + ph.gather(-1, new_ch[..., None])[..., 0].clamp(min=1e-9).log()
        sure = sureness * sure - torch.empty_like(sure).exponential_(generator=gen).log()
        sure = sure.masked_fill(~hidden, 1e9).flatten(1)
        rank = sure.argsort(1).argsort(1).view(hidden.shape)
        still = hidden & (rank < left[:, None, None])
        ch, col = torch.where(still, net.vocab, new_ch), torch.where(still, 256, new_col)
        hidden = still
        yield ch, col, hidden


def cells(chars, ch, col, hidden=None):
    """One screen as (characters, ink, paper); what is still hidden is black."""
    ch, col = ch.numpy(), col.numpy()
    gone = ch >= len(chars)
    return np.where(gone, 32, chars[np.minimum(ch, len(chars) - 1)]), np.where(gone, 0, col & 15).astype("u1"), np.where(gone, 0, col >> 4 & 15).astype("u1")


def learn(a):
    z = dict(np.load(a.screens))
    if a.rows and a.rows < z["ch"].shape[1]:                                     # tall screens cut into wide ones, top to bottom
        n = z["ch"].shape[1] // a.rows
        for k in ("ch", "ink", "paper"):
            z[k] = z[k][:, :n * a.rows].reshape(-1, a.rows, COLS)
        z["names"] = np.repeat(z["names"], n)
    names = [str(n) for n in z["names"]]
    seen, count = np.unique(z["ch"], return_counts=True)
    chars = seen[count >= 3]
    chars = np.unique(np.concatenate([chars, np.arange(32, 127)])).astype("u4")
    begun = torch.load(Path(a.start) / "imagine.pt", map_location="cpu") if a.start else None
    if begun:                                                                    # carry on from a net: its characters, its size
        chars = np.array(json.loads((Path(a.start) / "vocab.json").read_text()), dtype="u4")
    at = np.minimum(np.searchsorted(chars, z["ch"]), len(chars) - 1)
    at = np.where(chars[at] == z["ch"], at, int(np.searchsorted(chars, 32)))
    ch, col = torch.tensor(at.astype("i2")), torch.tensor(z["paper"].astype("i2") * 16 + z["ink"])
    films = sorted(set(names))
    apart = set(films[::25]) if len(films) > 200 else set()                      # films kept out of the lessons, to see if it learns or only remembers
    test = torch.tensor([i for i, n in enumerate(names) if n in apart], dtype=torch.long)
    many = dict(zip(*np.unique(names, return_counts=True)))
    lively = [1. if a.lively == 0 else (.25 + max(0., richness(p.astype("i8") * 16))) ** a.lively for p in z["paper"]]      # colourful screens are shown more often
    weight = torch.tensor([0. if n in apart else (a.dos if "/original/" in n else 1.) * v / many[n] ** .5 for n, v in zip(names, lively)])
    more = None
    if a.extra:                                                                  # screens made for one lesson, shown in --extra-share of every batch and never slid about, so nothing on them is cut
        e = np.load(a.extra)
        q = np.minimum(np.searchsorted(chars, e["ch"]), len(chars) - 1)
        q = np.where(chars[q] == e["ch"], q, int(np.searchsorted(chars, 32)))
        more = (len(ch), len(q))
        ch, col = torch.cat([ch, torch.tensor(q.astype("i2"))]), torch.cat([col, torch.tensor(e["paper"].astype("i2") * 16 + e["ink"])])
        print(len(q), "extra screens,", f"{a.extra_share:.0%} of the lessons", flush=True)
    rows, out, gen = ch.shape[1], Path(a.out), torch.Generator().manual_seed(a.seed)
    gpu = "cuda" if torch.cuda.is_available() else "cpu"
    out.mkdir(parents=True, exist_ok=True)
    torch.manual_seed(a.seed)
    conf = begun["conf"] if begun else dict(vocab=len(chars), c=a.c, rows=rows, deep=a.deep)
    net = Imagine(**conf).to(gpu)
    if begun:
        net.load_state_dict({k: v.float() if v.is_floating_point() else v for k, v in begun["net"].items()})

    def pick(g):
        n = round(a.batch * a.extra_share) if more else 0
        i = torch.multinomial(weight, a.batch - n, True, generator=g)
        return torch.cat([i, more[0] + torch.randint(more[1], (n,), generator=g)]) if n else i
    soft = {k: v.clone() for k, v in net.state_dict().items()}                   # a slow average of the net dreams better than the net
    print(len(ch), "screens,", len(test), "kept apart,", len(chars), "characters,", sum(p.numel() for p in net.parameters()), "weights,", gpu, flush=True)
    opt, t0 = torch.optim.AdamW(net.parameters(), lr=a.lr, weight_decay=.02), time.time()

    def loss_of(i, gen, mistakes):
        c, k = ch[i].long(), col[i].long()
        for j in range(len(i)):                                                  # slide a screen about, so a thing is not tied to one place
            if mistakes and torch.rand((), generator=gen) < .5 and not (more and i[j] >= more[0]):
                dy, dx = int(torch.randint(-6, 7, (), generator=gen)), int(torch.randint(-20, 21, (), generator=gen))
                c[j], k[j] = c[j].roll((dy, dx), (0, 1)), k[j].roll((dy, dx), (0, 1))
        m = hide(len(i), rows, gen)
        wrong = ~m & (torch.rand(m.shape, generator=gen) < .05 * mistakes)       # some of what it can see is a mistake, to be put right
        other = torch.randint(len(i), (len(i),), generator=gen)
        ci, ki, want = torch.where(wrong, c[other], c), torch.where(wrong, k[other], k), m | wrong
        ci, ki, want, c, k = (v.to(gpu, non_blocking=True) for v in (torch.where(m, len(chars), ci), torch.where(m, 256, ki), want, c, k))
        with torch.autocast(gpu, torch.bfloat16, enabled=gpu == "cuda"):
            x = net.body(ci, ki)
            lk, lh = net.to_col(x), net.chars(x, k)
        lk, lh = F.cross_entropy(lk.float(), k, reduction="none"), F.cross_entropy(lh.float(), c, reduction="none")
        return ((lk + lh) * want).sum() / want.sum()
    step, share = 0, 0.
    while share < 1:
        step += 1
        share = max(step / a.steps, (time.time() - t0) / (60 * a.minutes) if a.minutes else 0)      # stops at whichever comes first
        for g in opt.param_groups:
            g["lr"] = a.lr * min(1, step / 100, max(.01, (1 - share) / .3))
        loss = loss_of(pick(gen), gen, 1)
        opt.zero_grad(), loss.backward()
        nn.utils.clip_grad_norm_(net.parameters(), 1.)
        opt.step()
        with torch.no_grad():
            r = min(.998, step / (step + 20))
            for n, v in net.state_dict().items():
                soft[n].lerp_(v, 1 - r)
        if step % 25 == 0:
            print(step, f"loss {loss.item():.3f} {time.time() - t0:.0f}s", flush=True)
        if step % a.keep == 0 or share >= 1:
            d = out / f"{step:05}"
            d.mkdir(exist_ok=True)
            torch.save({"net": {k: v.half().cpu() for k, v in soft.items()}, "conf": conf, "step": step}, d / "imagine.pt")
            (d / "vocab.json").write_text(json.dumps([int(v) for v in chars]))
            if len(test):
                now = {k: v.clone() for k, v in net.state_dict().items()}
                net.load_state_dict(soft)
                g = torch.Generator().manual_seed(7)
                with torch.no_grad():
                    t = [loss_of(test[torch.randint(len(test), (a.batch,), generator=g)], g, 0).item() for _ in range(4)]
                    l = [loss_of(pick(g), g, 0).item() for _ in range(4)]
                net.load_state_dict(now)
                print(step, f"on films it has not seen {sum(t) / 4:.3f}, on films it has {sum(l) / 4:.3f}", flush=True)


def dreams(net, n, heat, passes, seed):
    gen = torch.Generator().manual_seed(seed)
    none = torch.zeros(n, net.rows, COLS, dtype=torch.long)
    for ch, col, _ in fill(net, none, none, torch.ones(n, net.rows, COLS, dtype=torch.bool), heat, passes, gen):
        pass
    return ch, col


def richness(col):
    """How many colours share the screen, less for a screen that is mostly black."""
    p = np.bincount((col >> 4).ravel(), minlength=16) / col.size
    return -(p[p > 0] * np.log(p[p > 0])).sum() - 1.2 * max(0, p[0] - .3)


def liveliest(net, n, heat, passes, gen, job=None):
    """Dream n screens, keep the best by colour and writing. Every stage of it: [(characters, colours, still hidden)].
    `job` tells how far it is (job["at"], 0 to 1) and can end it early (job["stop"])."""
    none, stages = torch.zeros(n, net.rows, COLS, dtype=torch.long), []
    for stage in fill(net, none, none, torch.ones(n, net.rows, COLS, dtype=torch.bool), heat, passes, gen):
        stages.append(stage)
        if job is not None:
            job["at"] = len(stages) / passes
            if job["stop"]:
                return None
    ch, col, _ = stages[-1]
    blank = ch.mode(1)[0].mode(1)[0][:, None, None]
    score = [richness(col[i].numpy()) + 2 * min(.25, float((ch[i] != blank[i]).float().mean())) for i in range(n)]
    i = int(np.argmax(score))
    return [(c[i:i + 1], k[i:i + 1], h[i:i + 1]) for c, k, h in stages]


def still(a):
    from still import save
    net, chars = load(a.net)
    ch, col = dreams(net, a.n, a.heat, a.passes, a.seed)
    Path(a.out).mkdir(parents=True, exist_ok=True)
    for i in range(a.n):
        save(cells(chars, ch[i], col[i]), Path(a.out) / f"imagined-{a.seed}-{i + 1}.png")


def keys(*pairs):
    """A line of keys as a DOS program shows them: the key in red, what it does in black, on grey."""
    out, n = "\x1b[48;2;170;170;170m", 0
    for k, what in pairs:
        n += len(k) + len(what) + 3
        out += f" \x1b[38;2;170;0;0m{k}\x1b[38;2;0;0;0m {what} "
    return out + " " * max(0, COLS - n)


def watch(a):
    import os
    import random
    import termios
    import tty
    from play import events, paint
    from concurrent.futures import ThreadPoolExecutor
    nets, which = [load(n) for n in a.nets], 0
    net, chars = nets[0]
    seeds, rnd, heat, pool, hold = random.Random(a.seed), random.Random(a.seed), a.heat, a.pool, a.hold
    fd = sys.stdin.fileno()
    old = termios.tcgetattr(fd)
    sys.stdout.write("\x1b[?1049h\x1b[?25l\x1b[?1002h\x1b[?1006h\x1b[2J")
    back, job = ThreadPoolExecutor(1), dict(at=0., stop=False)

    def ahead():
        """Begin on the next dream out of sight; one that is being made with older settings is dropped."""
        nonlocal job
        job["stop"], job = True, dict(at=0., stop=False)
        return back.submit(liveliest, net, pool, heat, a.passes, torch.Generator().manual_seed(seeds.randrange(1 << 30)), job)

    def black():
        return torch.full((1, net.rows, COLS), int(np.searchsorted(chars, 32))), torch.zeros(1, net.rows, COLS, dtype=torch.long)

    def melt(stages, under):
        """The next dream coming up through the last one."""
        for c, k, h in stages:
            yield torch.where(h, under[0], c), torch.where(h, under[1], k)

    def mend(hole, base):
        gen = torch.Generator().manual_seed(seeds.randrange(1 << 30))
        for c, k, h in fill(net, *base, hole, heat, 8, gen):
            yield torch.where(h, torch.full_like(c, int(np.searchsorted(chars, 32))), c), torch.where(h, 0, k)

    def keep():
        folder = Path(a.save).expanduser()
        try:
            from still import save
            folder.mkdir(parents=True, exist_ok=True)
            f = folder / time.strftime("dream-%Y%m%d-%H%M%S.png")
            save(cells(chars, now[0][0], now[1][0]), f)
            return f"saved {f.name}"
        except Exception as e:                                                   # the dream goes on, and the person is told
            return f"not saved: {e}"[:34]

    def bar():
        if not help_:
            return ()
        if typing:
            return [keys(("TYPE", "your words go into the dream"), ("Esc", "back to the keys")), keys(("", said))]
        state = said or ("staying here" if stay else "new dream coming" if want else "")
        if not coming.done():
            state = (state + " " if want else state + ", next " if state else "next one ") + f"{job['at']:.0%}"
        return [keys(("Space", "new"), ("B", "back"), ("P", "go on" if stay else "stay"), ("S", "save"), ("T", "type"), *([("N", "net")] if len(nets) > 1 else []), ("H", "hide"), ("Q", "quit"), ("mouse", "wipe")),
                keys(("[ ]", f"heat {heat:.2f}"), ("- +", f"stays {hold:.0f}s"), ("1-8", f"best of {pool}"), ("", state[:34]))]
    now, showing, coming = black(), iter(()), ahead()
    since, patches, typed, pending = 0., 0, [0, 0], None
    past, seen, want, stay, typing, help_, said, until = [], None, True, False, False, True, "", 0.
    try:
        tty.setraw(fd)
        while True:
            step = next(showing, None)
            if step is not None:
                now = step
            elif pending is not None:                                            # a hole made while something else was showing
                showing, pending = mend(pending, now), None
                continue
            elif coming.done() and (want or (not stay and time.time() - since > hold)):
                if since:
                    past, seen = (past + [(which, now)])[-40:], None
                showing, coming, since, patches, want = melt(coming.result(), now), ahead(), time.time() + a.passes * a.every, 0, False
                continue
            elif coming.done() and since and not stay and patches < 4 and time.time() - since > (patches + 1) * hold / 5:
                hole, patches = torch.zeros(1, net.rows, COLS, dtype=torch.bool), patches + 1
                y, x = rnd.randint(0, net.rows - 4), rnd.randint(0, COLS - 10)
                hole[0, y:y + rnd.randint(2, 6), x:x + rnd.randint(8, 26)] = True
                showing = mend(hole, now)
                continue
            if said and time.time() > until:
                said = ""
            paint(cells(chars, now[0][0], now[1][0]), "", bar())
            t, hole, kept, fresh = time.time() + a.every, torch.zeros(1, net.rows, COLS, dtype=torch.bool), [], False
            while True:
                for e in events(fd, max(0, t - time.time())):
                    k = e[1] if e[0] in ("key", "other") else {"again": "space", "next": "n"}.get(e[0], str(e[1]) if e[0] == "open" else "")
                    if e[0] == "quit" or (k == "q" and not typing):
                        return
                    if e[0] in ("down", "move"):
                        x, y = e[1], e[2]
                        if 0 <= y < net.rows and 0 <= x < COLS:
                            hole[0, max(0, y - 1):y + 2, max(0, x - 3):x + 4] = True
                            typed = [y, x]
                    elif typing:
                        k = " " if k == "space" else k
                        if k == "esc":
                            typing = False
                        elif len(k) == 1 and ord(k) in chars:
                            y, x = typed
                            kept.append((y, x, k))
                            typed = [y, x + 1] if x < COLS - 1 else [(y + 1) % net.rows, 0]
                    elif e[0] == "heat":
                        heat, fresh = min(2., max(.1, round(heat + e[1] / 2, 2))), True
                    elif k in ("space", "right", "enter"):
                        want, stay = True, False
                    elif k in ("b", "left"):
                        seen = (len(past) if seen is None else seen) - 1
                        if seen < 0:
                            seen, said, until = 0 if past else None, "that was the first one", time.time() + 3
                        else:
                            if seen == len(past) - 1 and since:
                                past = past + [(which, now)]                     # so the one on show is not lost
                            w, now = past[seen]
                            if w != which:
                                which, fresh = w, True
                                net, chars = nets[which]
                            showing, pending, stay = iter(()), None, True
                    elif k == "p":
                        stay, since = not stay, time.time() if since else 0.
                    elif k == "s":
                        said, until = keep(), time.time() + 4
                    elif k == "t":
                        typing, stay = True, True
                    elif k == "h":
                        help_ = not help_
                    elif k == "n" and len(nets) > 1:
                        which, fresh, want, now, showing, pending, since = (which + 1) % len(nets), True, True, None, iter(()), None, 0.
                        net, chars = nets[which]
                        now, said, until = black(), Path(a.nets[which]).name, time.time() + 4
                    elif k in ("-", "=", "+"):
                        hold = min(120., max(2., hold + (-2 if k == "-" else 2)))
                    elif k in "12345678" and k:
                        pool, fresh = int(k), True
                if fresh:
                    coming, fresh = ahead(), False
                if time.time() >= t:
                    break
            if hole.any() or kept:                                               # touched: stay with this dream a while
                since = time.time() + 8
                now = now[0].clone(), now[1].clone()
                for y, x, letter in kept:
                    hole[0, max(0, y - 1):y + 2, max(0, x - 6):x + 10] = True
                for y, x, letter in kept:                                        # what was typed stays; what is near it is dreamt again
                    now[0][0, y, x], now[1][0, y, x], hole[0, y, x] = int(np.searchsorted(chars, ord(letter))), 0x1F, False
                now[0][hole], now[1][hole] = int(np.searchsorted(chars, 32)), 0
                showing, pending = iter(()), hole if pending is None else hole | pending
    finally:
        job["stop"] = True
        coming.cancel()
        back.shutdown(wait=False)
        termios.tcsetattr(fd, termios.TCSADRAIN, old)
        sys.stdout.write("\x1b[?1006l\x1b[?1002l\x1b[?25h\x1b[?1049l")
        sys.stdout.flush()


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="do", required=True)
    p = sub.add_parser("learn")
    p.add_argument("screens"), p.add_argument("out")
    p.add_argument("--steps", type=int, default=3000), p.add_argument("--batch", type=int, default=8), p.add_argument("--lr", type=float, default=1e-3)
    p.add_argument("--c", type=int, default=96), p.add_argument("--deep", type=int, default=3), p.add_argument("--minutes", type=float, default=0, help="stop after this long"), p.add_argument("--keep", type=int, default=250), p.add_argument("--seed", type=int, default=1)
    p.add_argument("--start", help="a net to carry on from"), p.add_argument("--extra", help="more screens, made for one lesson"), p.add_argument("--extra-share", type=float, default=.5)
    p.add_argument("--rows", type=int, default=0, help="25 cuts 80 x 50 screens into 80 x 25; left out, the net is as tall as the screens")
    p.add_argument("--lively", type=float, default=1., help="how strongly to prefer colourful screens; 0 for not at all")
    p.add_argument("--dos", type=float, default=5., help="how much more often a real DOS program is shown than our own screens")
    p = sub.add_parser("still")
    p.add_argument("net"), p.add_argument("out")
    p.add_argument("--n", type=int, default=8), p.add_argument("--seed", type=int, default=1), p.add_argument("--heat", type=float, default=.88), p.add_argument("--passes", type=int, default=16)
    p = sub.add_parser("watch")
    p.add_argument("nets", nargs="+"), p.add_argument("--heat", type=float, default=.88), p.add_argument("--every", type=float, default=.12), p.add_argument("--seed", type=int)
    p.add_argument("--pool", type=int, default=8, help="screens dreamt for each one shown"), p.add_argument("--passes", type=int, default=16)
    p.add_argument("--hold", type=float, default=6., help="seconds a dream stays")
    p.add_argument("--save", default="~/Desktop/dreams", help="where S puts its pictures")
    a = ap.parse_args()
    {"learn": learn, "still": still, "watch": watch}[a.do](a)


if __name__ == "__main__":
    main()
