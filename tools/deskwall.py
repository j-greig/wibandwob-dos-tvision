"""Several real desks as one picture, each with a time, a season and a state of its own.

    with DeskWall(cols=4, rows=2, w=80, h=45) as wall:      # eight desks of 80 x 45 cells, 320 x 90 together
        wall[0].do("desk_clock", wall="03:00")
        wall.behind(3, 4000)                                # the fourth lives four seconds behind the others
        for _ in range(100):
            ch, ink, paper = wall.step()                    # every desk moves on by one frame, all at once
        wall.agree(over=2000)                               # and they fall in step

wall.step(rates=[...]) gives each desk its own pace for that frame. A thing passes from one desk to the next when both are
told where it is in world cells: wall.at(i) is the cell of the picture where desk i begins. Example: eight towns, each with
its own noon, and a train of windows that crosses them.
"""
from concurrent.futures import ThreadPoolExecutor

import numpy as np

from cells_paint import read_cells
from deskstep import SteppedDesk


class DeskWall:
    def __init__(self, cols=2, rows=1, w=80, h=45, name="wall", fps=25, **kw):
        self.cols, self.rows, self.w, self.h, self.ms = cols, rows, w, h, 1000 / fps
        self.pool = ThreadPoolExecutor(cols * rows)
        made = [self.pool.submit(SteppedDesk, f"{name}{i}", cols=w, rows=h, fps=fps, seed=i + 1, **kw) for i in range(cols * rows)]
        self.desks = [m.result() for m in made if not m.exception()]
        if len(self.desks) < len(made):
            self.close()
            raise next(m.exception() for m in made if m.exception())
        self.late = [0.0] * len(made)       # ms behind the desk that is furthest on

    def __getitem__(self, i):
        return self.desks[i]

    def __len__(self):
        return len(self.desks)

    def each(self, do):
        """do(i, desk) for every desk at once; their answers in order."""
        return list(self.pool.map(lambda i: do(i, self.desks[i]), range(len(self))))

    def at(self, i):
        return i % self.cols * self.w, i // self.cols * self.h

    def behind(self, i, ms):
        """Desk i lives ms behind where it was among the others: they all go on by that much, and it waits."""
        self.late[i] += ms
        self.each(lambda k, d: None if k == i else d.do("desk_step", ms=ms))

    def agree(self, over=2000):
        """Every desk catches up with the one that is furthest on, on the way through the next `over` ms."""
        least = min(self.late)
        self.each(lambda k, d: self.late[k] > least and d.do("desk_clock", catch=round(self.late[k] - least), over=over))
        self.late = [0.0] * len(self)

    def step(self, rates=None):
        """One frame on. The whole wall as (ch, ink, paper)."""
        def one(i, d):
            r = 1 if rates is None else rates[i]
            self.late[i] += (1 - r) * self.ms
            ms = max(0.01, r * self.ms)     # a desk that stands still still has to say what it shows
            d.do("desk_step", ms=ms, file=f"{d.dir}/f")
            return read_cells(f"{d.dir}/f")
        got = self.each(one)
        return tuple(np.vstack([np.hstack([got[r * self.cols + c][k] for c in range(self.cols)]) for r in range(self.rows)]) for k in range(3))

    def close(self):
        for d in self.desks:
            d.close()
        self.pool.shutdown()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()
