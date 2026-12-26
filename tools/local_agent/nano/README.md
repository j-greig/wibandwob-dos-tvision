# nano: the model inside the desk

A sentence becomes a short program; the desk does it (`docs/ask.md`). This folder makes the model. The desk runs `nano.bin` itself, in C++.

| file | what |
|---|---|
| `grammar.py` | the language, as a table: verbs, sets of words, and which word may come next |
| `gen.py` | made-up pairs of a request and its program, from templates and word lists |
| `rewordings-train.jsonl` | requests in other people's words, to train on |
| `paraphrases.jsonl` | 76 rewordings by hand, never trained on |
| `tok.py` | words and what they look like |
| `model.py`, `train.py` | the network and its training (torch) |
| `runtime.py` | writes `nano.bin` (int8), and runs it with numpy; `app/nano/model.cpp` gives the same answers, word for word |

    python3 tools/local_agent/nano/train.py --n 400000 --steps 24000 --d 96 --ff 192 --in-vocab 900 \
        --extra tools/local_agent/nano/rewordings-train.jsonl --exclude tools/local_agent/nano/paraphrases.jsonl --out nano.pt     # about two hours on 2 cores
    python3 tools/local_agent/nano/runtime.py export nano.pt tools/local_agent/nano/nano.bin
    cmake --build build --target wwdos && python3 tests/resident/test_ask.py

A new verb: a line in `VERBS`, a generator in `gen.py`, a branch in `Doer::step` and one in `saying` (`app/ask.cpp`), and training again.

## Results

| model | size | asked | reworded |
|---|---|---|---|
| this one, d 96 | 608 KB | 94 of 107, 88% | 68 of 76, 89% |
| December, v5, d 64 | 288 KB | 88% | 86% |
| December, nano-big, d 128 | 1.17 MB | 92% | 95% |

Trained for 24,000 steps, then 3,500 more from that checkpoint (`--start-from nano.pt --steps 3500 --lr 6e-4 --seed 7`) after `g_place` was added:
the data never had one new window put on one side, and "open a cube on the left" opened two. That cost one "asked" goal and gained one reworded.

"Asked" is the 107 goals of `../eval/goals.jsonl` that are not about drawings; "reworded" is `paraphrases.jsonl`. Both are judged by what is on a live desk
afterwards (`../eval/checks.py`). Earlier models knew 8 kinds of window and 18 verbs; this one knows 24 and 27.
