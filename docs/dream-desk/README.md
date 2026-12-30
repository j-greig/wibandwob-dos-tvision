# The dream desk

A net that has watched WibWob-DOS and now guesses the next screen from the last screen and one action. No windows and
no desk code run under it. Why: [IDEAS.md](IDEAS.md). Carrying on: [AGENTS.md](AGENTS.md).

## Use it

    python3 tools/dream/play.py NET_FOLDER        # in a terminal of 80 x 27 or more; needs torch and numpy

- Keys go to the dream. The mouse clicks and drags. `1` to `6` open a window. `[` `]` change the heat. Ctrl-Q leaves.
- Heat 0 is its best guess. Above 0 it draws each cell by chance, and the desk drifts.
- `--watch --from SCREEN.npz NET [NET ...]`: it dreams alone, nothing on screen but the dream.
- `NET_FOLDER` holds `net.pt`, `vocab.json` and `first.npz` (one empty real screen to start from).

## Make one

    tools/cloud_setup.sh                                               # a desk and the film packages
    pip install torch --index-url https://download.pytorch.org/whl/cpu
    python3 tools/dream/record.py /tmp/dream/train.npz --episodes 2500 # 4 minutes on 4 cores
    python3 tools/dream/record.py /tmp/dream/eval.npz --episodes 200 --first 1000000
    python3 tools/dream/train.py --data /tmp/dream/train.npz --out /tmp/dream/v1 --back --steps 4000 --batch 16
    python3 tools/dream/measure.py /tmp/dream/v1 --data /tmp/dream/eval.npz
    python3 tools/dream/trials.py /tmp/dream/v1
    python3 tools/dream/show.py /tmp/dream/v1 word out.mp4             # real desk and dream side by side

## The parts

| file | what |
|---|---|
| `record.py` | a real 80 x 25 desk on a stopped clock; one action a step (key, click, drag, open, nothing); keeps every screen |
| `model.py` | the net. Each cell says where its next value comes from: keep, move (carried by the drag), write, or back (memory) |
| `train.py` | single steps, or runs where the net is fed its own screens (`--run 4 --own 0.5`) |
| `measure.py` | scores on recordings it never practised on |
| `trials.py` | Codex's three trials: a covered word, two editors, carried letters |
| `desks.py` | a real desk and a dream that take the same actions |
| `show.py` | films and stills of the two side by side |
| `still.py` | one dream screen as a picture, in the terminal films' letters: 16 x 32 pixels a cell, no labels (rules in `AGENTS.md`) |
| `blue.py` | the first net, stopped after a few hundred steps: the jaggy blue ones James likes. Heat 0; heat above 0 is only noise |
| `stages.sh` | keeps a copy of a net every 200 steps |
| `play.py` | the dream in your terminal |

## Things to know

- The desk counts rows from under the menu bar: desk row 0 is screen row 1. Actions use desk rows; `model.py` adds the one.
- A click on "Alt-X Exit" in the status line ends a real desk. `record.py` drops that episode and takes another seed.
- Two trainings at once need about 8 GB. Measuring while training makes both crawl: wait, or give each `--threads 2`.
- The typing caret is recorded (`caret=True`), so where the next letter goes is on the screen and need not be remembered.
- `--back` is a memory kept by rule, one layer deep: what each cell showed before it last changed. `--mem N` is a learned one.
