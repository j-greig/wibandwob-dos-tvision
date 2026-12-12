# nano: a WibWob-DOS model under 300 KB

A request in English becomes a short command program, and a fixed executor runs that program against the
desktop API. The model never does geometry. It names windows, words and arrangements, and `dsl.py` works out
the rectangles from the live `/state`.

```
"Open a text editor titled Plan with the lines one and two, and a cube beside it"
  -> open $a text_editor title " Plan " ; write $a " one / two " ; open $b cube ; layout $a $b
```

## Run it

```bash
uv run tools/local_agent/nano/run.py --dry "close everything but Notes"     # print the program only
uv run tools/local_agent/nano/run.py "three life windows in a column"       # run it on the desk at :8089
uv run tools/local_agent/nano/run.py -i --api http://127.0.0.1:8089         # one request per line
```

Inference needs only numpy: `runtime.py` reads the int8 file and runs about 15-20 ms per request on a laptop CPU.

## Files

| file | what |
|---|---|
| `dsl.py` | the program language, its executor, and the grammar used for constrained decoding |
| `gold.py` | hand-written programs for the 107 non-primer eval goals; proves the language can pass all of them |
| `gen.py` | synthetic (request, program) pairs from templates and word lists |
| `paraphrases.jsonl` | 78 hand-written rewordings of eval goals, never trained on |
| `model.py` | pointer-generator transformer (torch, training only) |
| `train.py` | trains on CPU |
| `runtime.py` | int8 export and the numpy runtime with grammar-constrained greedy decoding |
| `evaluate.py` | request -> program -> executor -> `eval/checks.py` on a live desk |
| `run.py` | command line for people |

## Model

Encoder-decoder transformer, d=64, 4 heads, feed-forward 128, 3 encoder and 2 decoder layers, about 275k
parameters. Input words come from a 700-word lowercase vocabulary plus a shape feature (number, Capitalised,
ALL CAPS, quote mark, punctuation). Each output step either picks one of about 150 output words (the
language's keywords, weekdays, months and so on) or points at a word in the request. That copy step is how
titles, quoted text and numbers come through without a vocabulary of their own. Weights are int8 with one
float16 scale per row, and the file header is zlib-compressed JSON.

Decoding is constrained by the grammar in `dsl.py`, so every program parses, and a window variable is always
opened before it is used.

## Train and evaluate

```bash
python3 tools/local_agent/nano/train.py --n 400000 --steps 20000 --out /tmp/nano/nano.pt   # CPU, about 100 min
python3 tools/local_agent/nano/runtime.py export /tmp/nano/nano.pt tools/local_agent/nano/nano.bin
python3 tools/local_agent/nano/evaluate.py --model tools/local_agent/nano/nano.bin --api http://127.0.0.1:8191 -v
python3 tools/local_agent/nano/gold.py --api http://127.0.0.1:8191    # language upper bound: 107/107
```

Training needs torch (CPU build is fine). Evaluation needs a desk and its API on the given port (see
`eval/README` for a headless one).

## Limits

- It writes no new prose. A poem is assembled from a dozen template lines around the topic word.
- Primer goals are not covered: the art library is private, and the generator does not know the names.
- It reads no screen. Selectors such as `[ title " Notes " ]` or `[ front ]` are resolved by the executor
  at run time, so requests about existing windows work, but a request that depends on reading window text
  works only through `reverse` and `copy`.
