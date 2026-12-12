# nano: a WibWob-DOS model that fits on a floppy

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

## Results (2026-12-12)

All scores are end to end on a live headless desk: request, program, executor, then `eval/checks.py`.
"Eval" is the 107 non-primer goals as written. "Hand" is the 76 hand rewordings in `paraphrases.jsonl`.
"Pictures" is the 30 hand-written picture and primer requests in `pictures_eval.py` (owls, a frog and a skull, the floppy disk primer, mixed with ordinary window requests): the art statements must match in kind, subject and count.
"4B" is 447 rewordings written by Qwen3.5-4B (primer and hard goals left out); those are test-only and
never trained on, but the generator's noise was shaped after reading some of their failures, so they are
not fully blind.

| model | file | ms/request (CPU) | eval | hand | 4B | pictures |
|---|---|---|---|---|---|---|
| Qwen3.5-4B tool-calling agent (teacher, harness) | ~2.5 GB | seconds | 95% (holdout) | | | |
| **nano-big** (d128, 3+3 layers, 1.17M params, HF L4 33 min) | 1.17 MB | 38 | **92%** | **95%** | **83%** | |
| **nano v5 = `nano.bin`** (v4 shape, adds `picture`/`primer`, HF L4 22 min) | 288 KB | 16 | 88% | 86% | 80% | **80%** |
| nano v4 = `nano-v4.bin` (d64, 3+2 layers, ~280k params, CPU 100 min) | 287 KB | 17 | 89% | 87% | 80% | 0% |
| nano v3 (no typing noise) | 292 KB | 17 | 84% | 79% | 59% | |
| nano v2 | 291 KB | 16 | 77% | 75% | 60% | |
| Tiny-2.1 char model grown to 8 layers | 754 KB | | 81% | 78% | 63% | |
| Tiny-2.1 char model fine-tuned, 4 layers | 395 KB | 71 | 71% | 63% | 47% | |
| Tiny-2.1 char model fine-tuned, 3 layers | 295 KB | | 72% | 58% | 46% | |

Both nano files fit a 1.44 MB floppy; v4 also meets the 300 KB target. The weak spots are the `hard`
goals (several steps with reading of existing windows) and `multi` requests.
nano-big's file is not in the repo; it is in Dropbox under `wibwob-brain/planning/wwdos-local-agent/nano/`.
Train it with `--n 600000 --steps 30000 --bs 256 --lr 1.5e-3 --d 128 --ff 256 --enc 3 --dec 3`.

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
| `art.py` | the artwork catalogue (Wib&Wob primers and jgs pieces) and the word picker behind `picture`/`primer` |

## Pictures

`picture $a " fish "` opens an artwork that matches the words; `primer $a " cat "` picks from the primers only, and a
primer's exact name (`primer $a " cat - classic - small "`) opens that one. `" any "` picks at random. `art.py` builds
the catalogue: the 104 primers in `modules/wibwob-2026/primers` (words from `primer-tags.json`), 129 more Wib&Wob house
primers from the larder (`~/Repos/wibandwob/studio/larder/primers`, words from each record's tldr, tags and class),
and about 1280 pieces by Joan G. Stark (jgs) of at most 64x24 cells, words from their titles and categories.
`art_words.json` freezes the words the request generator uses (`gen.art_words`), so training runs on a machine
without the larder or the jgs set; delete it and run `gen.art_words()` to rebuild it after the catalogue changes. `SYN` in `art.py` maps block and request words
to catalogue words (transfer -> mail box, swap -> fish, approve -> owl, pepe -> frog). `uv run art.py pick swap`
shows a pick; `uv run art.py js OUT.js` writes the catalogue for the web pages (`web/pictures.js` is the same picker).

On the desktop a primer opens as a primer window; on the web pages every artwork opens as an editor holding the
drawing. The Block tab of `web/index.html` and the block mode of `nano-desk.html` turn a block's method names,
token names and messages into 4 to 8 `picture` statements (`NanoArt.plan`).

The jgs pieces come from `~/Repos/symbient-skills/skills/joan-stark-ascii-art/` (a copy of the fork
github.com/j-greig/jgs of github.com/oldcompcz/jgs). The upstream repository has no licence file; each piece keeps
Joan G. Stark's `jgs` signature in the drawing and opens titled "<name> (jgs)". Pieces without the signature in the
drawing still carry it in the title.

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
uv run --with numpy --with torch --with httpx tools/local_agent/nano/pictures_eval.py --model tools/local_agent/nano/nano.bin -v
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
