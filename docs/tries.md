# Many tries at once

`tools/tries.py` runs many versions of an idea, each on a real desk of its own, and lays them side by side. On a cloud machine with 4 cores, 48 tries of five seconds are on their sheets in about 7 seconds, and 48 of twenty seconds in about 13; the video takes 3 to 14 seconds more.

## Start

    tools/cloud_setup.sh                                 # not --desk: tries need the film packages. A fresh cloud machine: seconds when a kept build matches
    python3 tools/tries.py run ideas.py --each 12        # out/sheet-1.png ..., out/wall.mp4, out/tries.json
    python3 tools/tries.py run --like out:3,7 --each 24 --out out2      # children of 3 and 7
    python3 tools/tries.py film out 3 --cell 24          # number 3 at full size

## An ideas file

    import numpy as np
    from tries import a_try
    from widefilm import Pane

    @a_try                                               # or @a_try(cols=160, rows=50)
    def lamp(d, r):
        size, ink = r.whole("size", 4, 14), r.pick("ink", [7, 14, 15])
        y, x = np.mgrid[:40, :70]
        for t in d.frames(4):                            # 12 pictures a second
            near = np.hypot(x - 35 - 20 * np.sin(t), (y - 20) * 2) < size
            ch = np.where(near, ord("▒"), ord(" ")).astype("u4")
            cells = ch, np.full(ch.shape, ink, "u1"), np.zeros(ch.shape, "u1")
            d.show({"room": Pane(3, 3, cells, "Room", "blue")})        # your own drawing in a real window

- `d.open(kind, x=, y=, w=, h=)` opens any window (`tries.py kinds` lists them). `d.move(id, x, y, w, h)`, `d.do(command, ...)` when you need the answer, `d.later(command, ...)` when you don't (quicker).
- `r.pick`, `r.whole`, `r.num`: chance decides, and the sheet prints what it chose. Name everything you are not sure about; that is what gets varied and bred.
- Cells are (characters, ink, paper), as in `docs/wide-desk.md`. Colours are the 16 EGA numbers.

## Reading the result

- A sheet page has ten tries, three stills each: first, middle, last. Look at the pages before the video.
- `error`, `empty`, `still` and `like 9` mark what is not worth looking at. One broken try, or one broken file, never stops the others.
- Several people can write a file each: `run a.py b.py c.py`.

## The clock

The desks step their own clock (`docs/desk-clock.md`), so a try runs as fast as the machine can draw it, not in real time. The same number gives the same try again.

## A fresh machine

What a desk costs on a fresh cloud machine with 4 cores (27 Dec 2026), from the first command to a desk that answers:

| | before | now |
|---|---|---|
| no clone: download and start the bundle (README, "Without a clone") | 15.1 s (clone, setup, start) | 0.5 to 0.8 s |
| in a clone: `tools/cloud_setup.sh --desk me` | 13.8 s | 0.7 to 1.1 s |
| the same again | 1.6 s | about 0.35 s |
| everything films need too: `tools/cloud_setup.sh` | 13.1 s | about 2 s |
| `tools/rexdesk.py up me` | 0.6 s | 0.14 s |

- Where it went: 11 s installed Python packages and a 13 MB font package that only films use. The desk now starts without them.
- The desk itself waited 0.3 s for a terminal's colours. It now also asks a question that every terminal answers, and stops waiting at that answer.
- In the minutes after a merge, before GitHub has built the new source, `--desk` starts the newest build there is and says so. A branch that changes `app/` compiles instead (about 12 s).
- `tools/desk_bundle.sh` makes the bundle; GitHub puts a new one on the release after a change to main.

- `tools/cloud_setup.sh` takes a ready-made build when one matches HEAD's source: from `WWDOS_READY` first (default `/mnt/project-files/wibwob/dos-ready`), then from the `ready-builds` release on GitHub. With no match it compiles, with the compiler cache from the same places, so only what you changed is compiled.
- To change `app/`: `tools/cloud_setup.sh --compile` once, then `ninja -C build wwdos` after each edit.
- GitHub makes a new build a few minutes after a change to `app/` reaches main (`.github/workflows/ready-build.yml`).
- To have one sooner in our own project, run `tools/cloud_setup.sh --save` after the merge.

Test: `tests/resident/test_tries.py` (about 5 s).
