"""A screen that comes apart into something alive, made only of what was on it. For a film that draws its own sheet (docs/film-kit.md).

    from film_loose import shell, outline, thread, rope, Flock, loose

    soft = shell(40, 25, 18, 9, .7)                     a window at 0, a living cell at 1: which of the 80 x 50 cells are inside it
    for x, y, c in outline(soft, .7): ...               its edge, in box lines while it is hard, in brackets and slopes when it is soft
    for (x, y), c in zip(thread(points), "File  Edit"): the words along any curve, one letter to a cell
    bits = loose(ch, ink, paper, box)                   every mark in a box, with the place it came from
    Flock(homes, frames, leave=, back=, to=)            each mark flies in one flock, and comes home when you say

Everything is worked out from the frame's number, so a film can be made in parts. Test: python3 tests/test_film_loose.py
"""
import math

import numpy as np

W, H = 80, 50
TALL = 2.                                   # a cell is about twice as high as it is wide
HARD = {"tl": "╔", "tr": "╗", "bl": "╚", "br": "╝", "h": "═", "v": "║"}
SOFT = {"tl": "╭", "tr": "╮", "bl": "╰", "br": "╯", "h": "─", "v": "│"}


def shell(cx, cy, rx, ry, soft=1., wobble=0., t=0., w=W, h=H, lobes=3):
    """The inside of a window that is turning into a cell: soft 0 is square, 1 is round. wobble: how far its edge breathes, 0 to about .2."""
    y, x = np.mgrid[:h, :w]
    dx, dy = (x - cx) / max(rx, .5), (y - cy) / max(ry, .5)
    n = 2 + 26 * (1 - min(1, max(0, soft))) ** 2.2
    a = np.arctan2(dy, dx)
    edge = 1 + wobble * (np.sin(lobes * a + 2.1 * t) * .6 + np.sin((lobes + 2) * a - 1.3 * t) * .4)
    return (np.abs(dx) / edge) ** n + (np.abs(dy) / edge) ** n <= 1.02


def rim(inside):
    """The cells of a shape that touch what is outside it."""
    p = np.pad(inside, 1)
    return inside & ~(p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:])


def outline(inside, soft=1.):
    """[(x, y, character)] of its edge, round the clock from the left. Hard: double box lines. Soft: ( ) / \\ - and rounded corners."""
    p = np.pad(inside, 1).astype(float)
    k = np.array([1, 2, 1])
    out = []
    ys, xs = np.nonzero(rim(inside))
    if not len(ys):
        return out
    cy, cx = ys.mean(), xs.mean()
    hard = soft < .22
    T = HARD if soft < .1 else SOFT
    for y, x in zip(ys, xs):
        q = p[y:y + 3, x:x + 3]
        up, down, left, right = q[0, 1] == 0, q[2, 1] == 0, q[1, 0] == 0, q[1, 2] == 0
        if hard:
            c = T["tl"] if up and left else T["tr"] if up and right else T["bl"] if down and left else T["br"] if down and right else T["h"] if up or down else T["v"]
        else:
            gx, gy = (q[:, 2] - q[:, 0]) @ k, (q[2] - q[0]) @ k          # points into the shape
            c = "-" if abs(gx) * 1.6 < abs(gy) else ("(" if gx > 0 else ")") if abs(gy) * 1.6 < abs(gx) else ("/" if gx * gy > 0 else "\\")
            if c == "-":
                c = "'" if down and not up and (left or right) else "." if up and (left or right) else "-"
        out.append((int(x), int(y), c))
    return sorted(out, key=lambda o: math.atan2((o[1] - cy) * TALL, o[0] - cx))


def thread(points, gap=1):
    """The cells a curve passes, in order, none twice in a row. points: (x, y) at any distance from each other."""
    out = []
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        n = max(1, int(max(abs(x1 - x0), abs(y1 - y0)) * 2))
        for i in range(n + 1):
            q = round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n)
            if not out or q != out[-1]:
                out.append(q)
    return out[::gap]


def rope(points, words, start=0):
    """[(x, y, letter)]: words along a curve, again and again until it ends."""
    return [(x, y, words[(i + start) % len(words)]) for i, (x, y) in enumerate(thread(points))]


def loose(ch, ink, paper, box=None, only=None):
    """[(x, y, character, ink)] of the marks in box (x, y, w, h). only: a function of the character, such as str.isdigit."""
    x0, y0, w, h = box or (0, 0, ch.shape[1], ch.shape[0])
    return [(x, y, chr(ch[y, x]), int(ink[y, x])) for y in range(y0, y0 + h) for x in range(x0, x0 + w)
            if ch[y, x] != 32 and (only is None or only(chr(ch[y, x])))]


class Flock:
    """Marks that leave their places and fly as one flock: each keeps near its neighbours, goes their way, and does not touch them.
    homes: n places (x, y). to: the places they come back to, homes when left out. leave, back: a frame for each.
    draw(f): x, y, and how far away each is, 0 near to 1 far. pull(f): where the whole flock wants to be, (x, y), or a place for each mark: the same path a little late draws a ribbon.
    stir: a slow swirl in the air that draws the flock out into sheets and ropes, 0 to about .2. room: how far apart two keep."""

    def __init__(self, homes, frames, leave, back=None, to=None, pull=None, box=(1, 3, 78, 36), speed=.62, seed=1, scare=None, stir=0., room=2.6):
        rng = np.random.default_rng(seed)
        homes = np.asarray(homes, float)
        to = homes if to is None else np.asarray(to, float)
        n = len(homes)
        leave, back = np.asarray(leave), np.full(n, 10**9) if back is None else np.asarray(back)
        p = homes * [1, TALL]
        goal = to * [1, TALL]
        v = np.zeros((n, 2))
        z = rng.random(n)
        self.xy, self.z, self.up = np.zeros((frames, n, 2), np.float32), z, np.zeros((frames, n), bool)
        lo, hi = np.array(box[:2]) * [1, TALL], (np.array(box[:2]) + box[2:]) * [1, TALL]
        state = np.zeros(n, int)                           # 0 at home, 1 in the air, 2 on the way down, 3 home again
        for f in range(frames):
            go = (state == 0) & (f >= leave)
            if go.any():
                a = rng.uniform(-2.6, -.5, go.sum())
                v[go] = np.stack([np.cos(a), np.sin(a)], 1) * speed * 1.6
                if scare is not None:
                    away = p[go] - np.asarray(scare) * [1, TALL]
                    v[go] += away / np.maximum(1, np.linalg.norm(away, axis=1))[:, None] * speed
                state[go] = 1
            state[(state == 1) & (f >= back)] = 2
            fly = np.nonzero(state == 1)[0]
            if len(fly):
                P, V = p[fly], v[fly]
                d = P[None] - P[:, None]
                r = np.sqrt((d ** 2).sum(-1)) + 1e-6
                near = (r < 9) & (r > 1e-5)
                m = np.maximum(1, near.sum(1))[:, None]
                mid = (near[..., None] * d).sum(1) / m
                way = (near[..., None] * V[None]).sum(1) / m - V
                close = (r < room) & (r > 1e-5)
                off = -(close[..., None] * d / r[..., None] ** 1.5).sum(1)
                A = .012 * mid + .11 * way + .085 * off
                if pull is not None:
                    g = np.asarray(pull(f), float) * [1, TALL]; g = (g[fly] if g.ndim == 2 else g) - P
                    A += .0035 * g + .02 * g / np.maximum(1, np.linalg.norm(g, axis=1))[:, None]
                if stir:
                    X, Y = P.T
                    A += stir * np.stack([np.sin(Y * .11 + f * .031) + .5 * np.sin(X * .09 - f * .047), np.sin(X * .12 - f * .037) + .5 * np.cos(Y * .1 + f * .026)], 1) * speed
                A += .06 * np.maximum(0, lo + 3 - P) - .06 * np.maximum(0, P - hi + 3)
                V = V + A + rng.normal(0, .012, V.shape)
                s = np.linalg.norm(V, axis=1)[:, None]
                v[fly] = V / s * np.clip(s, speed * .7, speed * 1.5)
                p[fly] += v[fly]
            down = np.nonzero(state == 2)[0]
            if len(down):
                g = goal[down] - p[down]
                r = np.linalg.norm(g, axis=1)[:, None]
                want = g / np.maximum(r, 1e-6) * np.minimum(speed * 1.7, r * .3 + .1)
                v[down] += (want - v[down]) * .2
                p[down] += v[down]
                there = (r[:, 0] < 1.1) | (f > back[down] + 70)
                p[down[there]], v[down[there]], state[down[there]] = goal[down[there]], 0, 3
            self.xy[f] = p / [1, TALL]
            self.up[f] = (state == 1) | (state == 2)
        self.landed = np.array([np.nonzero(~self.up[:, i] & (np.arange(frames) > leave[i]))[0][:1].sum() or frames for i in range(n)])
