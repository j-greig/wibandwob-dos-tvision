"""The dream desk's net: last screen + what was done -> next screen (docs/dream-desk/IDEAS.md).

A screen is 25 x 80 cells; a cell is a character, an ink and a paper. For each cell the net says where its next value
comes from: keep (the same cell as before), move (the cell the drag carried here), write (spell a new one), or, with
back=True, back (what this cell showed before it last changed: a memory one layer deep, kept by rule, see under()).
With mem > 0 it also carries a small learned state per cell from frame to frame.
"""
import torch
import torch.nn as nn
import torch.nn.functional as F

ROWS, COLS = 25, 80
TICK, KEY, CLICK, DRAG, OPEN = range(5)
N_KEYS, N_KINDS = 40, 8                       # room for record.KEYS and record.KINDS


def carried(x, dx, dy, fill=0):
    """x (B, ..., 25, 80) moved by (dx, dy) for each of the batch; cells from outside the screen are fill. Also the mask of real cells."""
    B = x.shape[0]
    ys = torch.arange(ROWS, device=x.device)[None, :, None] - dy[:, None, None]
    xs = torch.arange(COLS, device=x.device)[None, None, :] - dx[:, None, None]
    ok = (ys >= 0) & (ys < ROWS) & (xs >= 0) & (xs < COLS)
    flat = (ys.clamp(0, ROWS - 1) * COLS + xs.clamp(0, COLS - 1)).expand(B, ROWS, COLS).reshape(B, -1)
    if x.dim() == 3:
        out = x.reshape(B, -1).gather(1, flat).reshape(B, ROWS, COLS)
        return torch.where(ok, out, torch.full_like(out, fill)), ok
    C = x.shape[1]
    out = x.reshape(B, C, -1).gather(2, flat[:, None].expand(B, C, -1)).reshape(B, C, ROWS, COLS)
    return out * ok[:, None], ok


class Block(nn.Module):
    def __init__(self, c, d):
        super().__init__()
        self.a = nn.Conv2d(c, c, 3, padding=d, dilation=d)
        self.n = nn.GroupNorm(8, c)
        self.b = nn.Conv2d(c, c, 1)

    def forward(self, x):
        return x + self.b(F.gelu(self.n(self.a(x))))


class Lines(nn.Module):
    """Lets every cell look along its own row and its own column. Windows are rectangles, so this is how a cell finds the frame
    it sits in and whether the pointer is inside the same one. What is under the pointer is also told to every cell."""

    def __init__(self, c, heads=4):
        super().__init__()
        self.at_row, self.at_col = nn.Parameter(torch.zeros(1, c, ROWS, 1)), nn.Parameter(torch.zeros(1, c, 1, COLS))
        self.n1, self.n2, self.n3 = nn.GroupNorm(8, c), nn.GroupNorm(8, c), nn.GroupNorm(8, c)
        self.along = nn.MultiheadAttention(c, heads, batch_first=True)
        self.down = nn.MultiheadAttention(c, heads, batch_first=True)
        self.point = nn.Linear(2 * c, c)
        self.mix = nn.Sequential(nn.Conv2d(c, 2 * c, 1), nn.GELU(), nn.Conv2d(2 * c, c, 1))

    def forward(self, x, at1, at2):
        B, C = x.shape[:2]
        flat = x.reshape(B, C, -1)
        under = torch.cat([flat.gather(2, at1[:, None, None].expand(B, C, 1)), flat.gather(2, at2[:, None, None].expand(B, C, 1))], 1)[:, :, 0]
        x = x + self.point(under)[:, :, None, None]
        h = self.n1(x) + self.at_row + self.at_col
        r = h.permute(0, 2, 3, 1).reshape(B * ROWS, COLS, C)
        x = x + self.along(r, r, r, need_weights=False)[0].reshape(B, ROWS, COLS, C).permute(0, 3, 1, 2)
        h = self.n2(x) + self.at_row + self.at_col
        c = h.permute(0, 3, 2, 1).reshape(B * COLS, ROWS, C)
        x = x + self.down(c, c, c, need_weights=False)[0].reshape(B, COLS, ROWS, C).permute(0, 3, 2, 1)
        return x + self.mix(self.n3(x))


class Whole(nn.Module):
    """The middle of the first net (early=True): patches of 5 x 5 cells talk to each other, so it paints in blocks. It is what makes
    the blue slabs that James likes when it is stopped after a few hundred steps."""

    def __init__(self, c, d=128, layers=2):
        super().__init__()
        self.down = nn.Conv2d(c, d, 5, stride=5)
        self.pos = nn.Parameter(torch.zeros(1, (ROWS // 5) * (COLS // 5), d))
        self.point = nn.Linear(2 * c, d)
        layer = nn.TransformerEncoderLayer(d, 4, 2 * d, dropout=0., batch_first=True, norm_first=True)
        self.talk = nn.TransformerEncoder(layer, layers, enable_nested_tensor=False)
        self.up = nn.Conv2d(d, c, 1)
        self.said = nn.Linear(d, c)

    def forward(self, x, at1, at2):
        B, C = x.shape[:2]
        flat = x.reshape(B, C, -1)
        under = torch.cat([flat.gather(2, at1[:, None, None].expand(B, C, 1)), flat.gather(2, at2[:, None, None].expand(B, C, 1))], 1)[:, :, 0]
        t = self.down(x).flatten(2).transpose(1, 2) + self.pos
        t = self.talk(torch.cat([self.point(under)[:, None], t], 1))
        grid = t[:, 1:].transpose(1, 2).reshape(B, -1, ROWS // 5, COLS // 5)
        return x + self.up(F.interpolate(grid, scale_factor=5, mode="nearest")) + self.said(t[:, 0])[:, :, None, None]


class Dream(nn.Module):
    def __init__(self, vocab, c=64, mem=0, back=False, early=False):
        super().__init__()
        self.early = early
        blocks, middle = ((1, 2, 4, 1, 2, 4), {i: Whole for i in (2, 5)}) if early else ((1, 2, 1, 2, 1), {i: Lines for i in range(4)})
        self.vocab, self.c, self.mem, self.back = vocab, c, mem, back
        self.ch, self.ink, self.paper = nn.Embedding(vocab, 24), nn.Embedding(16, 8), nn.Embedding(16, 8)
        self.what, self.key, self.kind = nn.Embedding(5, 8), nn.Embedding(N_KEYS, 16), nn.Embedding(N_KINDS, 8)
        self.row, self.col = nn.Embedding(ROWS, 8), nn.Embedding(COLS, 8)
        self.from_x, self.from_y = nn.Embedding(2 * COLS - 1, 8), nn.Embedding(2 * ROWS - 1, 8)     # how far a cell is from where the pointer went down
        self.to_x, self.to_y = nn.Embedding(2 * COLS - 1, 8), nn.Embedding(2 * ROWS - 1, 8)         # and from where it came up (or a new window's far corner)
        n_in = 40 + 40 + 1 + 3 + 32 + 16 + 32 * (not early) + 2 * mem + 40 * back
        self.inp = nn.Conv2d(n_in, c, 1)
        self.blocks = nn.ModuleList([Block(c, d) for d in blocks])
        self.lines = nn.ModuleDict({str(i): M(c) for i, M in middle.items()})
        self.mid = nn.Sequential(nn.Conv2d(c, 2 * c, 1), nn.GELU())
        self.source = nn.Conv2d(2 * c, 3 + back, 1)
        self.o_ch, self.o_ink, self.o_paper = nn.Conv2d(2 * c, vocab, 1), nn.Conv2d(2 * c, 16, 1), nn.Conv2d(2 * c, 16, 1)
        if mem:
            self.m_gate, self.m_new = nn.Conv2d(c + mem, mem, 3, padding=1), nn.Conv2d(c + mem, mem, 3, padding=1)
            nn.init.constant_(self.m_gate.bias, -2.)

    def cells(self, ch, ink, paper):
        return torch.cat([self.ch(ch.long()), self.ink(ink.long()), self.paper(paper.long())], -1).permute(0, 3, 1, 2)

    def forward(self, ch, ink, paper, act, state=None, before=None):
        """ch, ink, paper (B, 25, 80); act (B, 7): what, key, kind, x1, y1, x2, y2; before: three like the screen, what each cell
        showed before it last changed (for back=True). Gives what a loss or a screen needs, and the new state."""
        B = ch.shape[0]
        what, key, kind, x1, y1, x2, y2 = act.long().unbind(1)
        y1, y2 = (y1 + 1).clamp(max=ROWS - 1), (y2 + 1).clamp(max=ROWS - 1)      # the desk counts rows from under the menu bar
        drag = what == DRAG
        dx, dy = (x2 - x1) * drag, (y2 - y1) * drag
        moved = [carried(v, dx, dy)[0] for v in (ch, ink, paper)]
        real = carried(torch.ones_like(ch), dx, dy)[0].float()[:, None] * drag[:, None, None, None]
        ys, xs = torch.arange(ROWS, device=ch.device)[None, :, None], torch.arange(COLS, device=ch.device)[None, None, :]
        pointed = (what == CLICK) | drag | (what == OPEN)
        p1 = ((ys == y1[:, None, None]) & (xs == x1[:, None, None]) & pointed[:, None, None]).float()
        p2 = ((ys == y2[:, None, None]) & (xs == x2[:, None, None]) & drag[:, None, None]).float()
        box = ((ys >= y1[:, None, None]) & (ys <= y2[:, None, None]) & (xs >= x1[:, None, None]) & (xs <= x2[:, None, None]) & (what == OPEN)[:, None, None]).float()
        done = torch.cat([self.what(what), self.key(key), self.kind(kind)], 1)[:, :, None, None].expand(B, 32, ROWS, COLS)
        place = torch.cat([self.row.weight.t()[None, :, :, None].expand(B, 8, ROWS, COLS), self.col.weight.t()[None, :, None, :].expand(B, 8, ROWS, COLS)], 1)
        two = (drag | (what == OPEN))[:, None, None, None]
        far = torch.cat([self.from_x(xs - x1[:, None, None] + COLS - 1).expand(B, ROWS, COLS, 8), self.from_y(ys - y1[:, None, None] + ROWS - 1).expand(B, ROWS, COLS, 8)], -1).permute(0, 3, 1, 2) * pointed[:, None, None, None]
        far2 = torch.cat([self.to_x(xs - x2[:, None, None] + COLS - 1).expand(B, ROWS, COLS, 8), self.to_y(ys - y2[:, None, None] + ROWS - 1).expand(B, ROWS, COLS, 8)], -1).permute(0, 3, 1, 2) * two
        parts = [self.cells(ch, ink, paper), self.cells(*moved) * real, real, p1[:, None], p2[:, None], box[:, None], done, place] + ([] if self.early else [far, far2])
        if self.mem:
            if state is None:
                state = torch.zeros(B, self.mem, ROWS, COLS, device=ch.device)
            parts += [state, carried(state, dx, dy)[0]]
        if self.back:
            parts.append(self.cells(*before))
        x = self.inp(torch.cat(parts, 1))
        at1, at2 = (y1 * COLS + x1) * pointed, (y2 * COLS + x2) * drag
        for i, b in enumerate(self.blocks):
            x = b(x)
            if str(i) in self.lines:
                x = self.lines[str(i)](x, at1, at2)
        if self.mem:
            both = torch.cat([x, state], 1)
            g = torch.sigmoid(self.m_gate(both))
            state = (1 - g) * state + g * torch.tanh(self.m_new(both))
        m = self.mid(x)
        src = self.source(m)
        src = torch.where((real < .5).expand(B, 1, ROWS, COLS) & (torch.arange(src.shape[1], device=ch.device) == 1)[None, :, None, None], torch.full_like(src, -1e4), src)
        return {"source": src, "ch": self.o_ch(m), "ink": self.o_ink(m), "paper": self.o_paper(m), "kept": (ch, ink, paper), "moved": moved,
                "before": before if self.back else None}, state


def under(before, old, new):
    """The memory kept by rule: where a cell has just changed, remember what it showed. before, old, new: three tensors each."""
    changed = (old[0] != new[0]) | (old[1] != new[1]) | (old[2] != new[2])
    return tuple(torch.where(changed, o.to(b.dtype), b) for b, o in zip(before, old))


def spread(out):
    """For each cell, how likely each character, ink and paper is next: three of (B, 25, 80, values)."""
    way = F.softmax(out["source"], 1)
    got = []
    for i, (name, kept, moved) in enumerate(zip(("ch", "ink", "paper"), out["kept"], out["moved"])):
        p = F.softmax(out[name], 1) * way[:, 2:3]
        p = p.scatter_add(1, kept.long()[:, None], way[:, 0:1]).scatter_add(1, moved.long()[:, None], way[:, 1:2])
        if out["before"] is not None:
            p = p.scatter_add(1, out["before"][i].long()[:, None], way[:, 3:4])
        got.append(p.permute(0, 2, 3, 1))
    return got


def loss_of(out, ch, ink, paper, heavy=1.):
    """How surprised the net is by the real next screen, in three parts added up.
    all: every cell of a screen counts the same. This alone decides whether a cell changes, so the net has no reason to scribble.
    what: on cells that did change, how well "write" spells the new value. One typed letter among 2,000 cells is learnt from here.
    where: on cells that did change, whether it reaches for a source that holds the answer (move, back or write).
    heavy scales the last two; they say nothing about keep, so they cannot make it change a cell that should stay."""
    want, kept = (ch.long(), ink.long(), paper.long()), out["kept"]
    changed = (want[0] != kept[0]) | (want[1] != kept[1]) | (want[2] != kept[2])
    total = 0.
    for p, w in zip(spread(out), want):
        total = total - torch.log(p.gather(3, w[..., None])[..., 0].clamp_min(1e-9))
    n = changed.flatten(1).sum(1)
    loss = (total.flatten(1).sum(1) / (n + 30)).mean()                     # by screen: a typed letter (2 cells) counts about as much as a new window (300)
    what = sum(F.cross_entropy(out[k], w, reduction="none") for k, w in zip(("ch", "ink", "paper"), want))
    way = F.log_softmax(out["source"][:, 1:], 1)                           # among the sources that are not keep
    holds = [torch.stack([m.long() == w for m, w in zip(out["moved"], want)]).all(0)]
    if out["before"] is not None:
        holds.insert(1, torch.stack([b.long() == w for b, w in zip(out["before"], want)]).all(0))
        holds = [holds[0], torch.ones_like(changed), holds[1]]            # order in source: move, write, back
    else:
        holds.append(torch.ones_like(changed))
    ok = torch.stack(holds, 1)
    where = -torch.logsumexp(way.masked_fill(~ok, -1e4), 1)
    each = ((what + where) * changed).flatten(1).sum(1) / n.clamp_min(1)
    return loss + heavy * each.sum() / (n > 0).sum().clamp_min(1)


def early_loss(out, ch, ink, paper, heavy=20.):
    """The first loss: a cell that changed counts 21 times. It makes the net paint before it knows what, which is the look."""
    total, changed = 0., torch.zeros_like(ch, dtype=torch.bool)
    for p, w, kept in zip(spread(out), (ch.long(), ink.long(), paper.long()), out["kept"]):
        total = total - torch.log(p.gather(3, w[..., None])[..., 0].clamp_min(1e-9))
        changed |= w != kept
    w = 1. + heavy * changed.float()
    return (total * w).sum() / w.sum()


@torch.no_grad()
def screen(out, heat=0.):
    """The next screen. heat 0 takes the likeliest value for each cell (sober); above 0 it draws by chance (dreaming)."""
    got = []
    for p in spread(out):
        if heat <= 0:
            got.append(p.argmax(-1))
        else:
            q = (p.clamp_min(1e-9).log() / heat).softmax(-1)
            got.append(torch.multinomial(q.reshape(-1, q.shape[-1]), 1).reshape(p.shape[:-1]))
    return got
