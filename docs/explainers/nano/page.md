# NANO

A model small enough for a floppy disk that runs WibWob-DOS from plain English. You type a request; the
model writes a short command program in about 20 ms on a laptop CPU; the desk runs it. It was trained from
scratch for this one job, and the 288 KB version gets 89% of test requests right, against 95% for a
2.5 GB general model doing the same job.

::: panel
**Try it in a browser:** `dist-web/nano-desk.html` is one file with the desk, both models and a request box.
It needs no server. Pick a model, type a request, and watch the desk.

**Build that page, or run the model against a desk from the command line:**

```
cd ~/Repos/wibandwob-dos-tvision
# the browser page (add --big PATH/nano-big.bin for the second model)
python3 tools/local_agent/nano/web/build_demo.py
# print the program only
uv run tools/local_agent/nano/run.py --dry "close everything but Notes"
# run it on a desk whose API is on :8089
uv run tools/local_agent/nano/run.py "three life windows in a column"
```
:::

## In short

- You write what you want on the desk in ordinary words: "a text editor called Plan with a cube beside it".
- A model of 288 KB (or 1.17 MB) turns those words into a short program of desk commands.
- A fixed executor runs the program against the live desk: windows open, fill with text, and line up.

## What WibWob-DOS is

{{include ../blocks/wibwob-dos.md}}

## How it works

```
 "a text editor titled Plan with       nano model                      program
  the lines one and two, and a   -->   read the words, then write  --> open $a text_editor title "Plan"
  cube beside it"                      one token at a time: a          open $b cube
                                       command word, or a word         write $a "one / two"
                                       copied from the request         layout $a $b
                                                                            |
                                       executor (dsl.py): reads the desk's  v
                                       state, works out every rectangle, calls the API  -->  the desk
```

- **The model says what, never where.** The program names windows, words and arrangements (`layout $a $b`
  means side by side). The executor in `tools/local_agent/nano/dsl.py` reads the desk's current state and
  works out the rectangles, so the model never does arithmetic. That is why it can be this small.
- **A small command language.** About twenty statements: `open`, `write`, `figlet`, `layout`, `keep`,
  `close`, `focus`, `fill`, `put` and a few more, plus selectors such as `[ title " Notes " ]` for windows
  already on the desk. The language is complete enough that hand-written programs pass all 107 test goals
  (`tools/local_agent/nano/gold.py`).
- **Copy or pick.** At each step the model either picks one of about 150 command words or points at a word
  in the request and copies it. Titles, quoted text and numbers come through by copying, so the model needs
  no vocabulary for them. Its input vocabulary is 700 lowercase words plus a shape mark for numbers,
  capitals, quotes and punctuation.
- **Every program parses.** Decoding follows the language's grammar, so the model cannot write a broken
  program or use a window before opening it (`tools/local_agent/nano/runtime.py`).
- **Tiny weights.** Weights are stored as 8-bit integers with one scale per row. The runtime needs only
  numpy; the browser page carries a JavaScript port of the same runtime.

## How it was trained

```
 templates + word lists        (request, program) pairs         encoder-decoder transformer
 gen.py draws a scene,   -->   400,000 to 600,000 of them,  --> trained from scratch, then
 writes it as a program        with typing slips and odd         stored as int8 (runtime.py)
 and as English, many ways     wording mixed in                          |
                                                                         v
 a live headless desk  <--  request -> program -> executor -> check the desk's state (eval/checks.py)
```

- **No hand-labelled data.** `tools/local_agent/nano/gen.py` draws a small scene (some windows, some words,
  an arrangement, or a change to windows already open) and writes it twice: once as a program and once as an
  English request, from many templates and synonyms. Titles and quoted words come from lists the tests do not
  use, so the model has to copy them rather than remember them.
- **Noise makes it robust.** Typing slips, dropped words and unusual phrasing in the generated requests
  raised the score on reworded requests from 59% to 80% (version 3 to version 4).
- **A big model as teacher and yardstick.** Qwen3.5-4B, a general 2.5 GB model, runs the same desk through
  tool calls (`tools/local_agent/loop.py`) and passes 95% of the held-out goals. It also wrote 447 rewordings
  of the test goals, which are kept for testing only.
- **Scored on the real desk.** `tools/local_agent/nano/evaluate.py` sends every request through model,
  program and executor to a running headless desk, then checks the desk's state. A request counts only when
  the windows really are where the request asked.
- **The small model on a CPU, the bigger one on a rented GPU.** `nano.bin` trained in about 100 minutes on
  a CPU. nano-big trained in 33 minutes on one L4 GPU, for well under a dollar.

## The two models

{{include ../blocks/two-models.md}}

nano-big's file is not in the repo. The browser page includes it when built with `--big`.

## Results

All scores are end to end on a live desk. "Test" is the 107 test goals as written, "hand rewordings" is 76
rewordings written by a person, and "4B rewordings" is 447 rewordings written by Qwen3.5-4B. The model never
trained on any of them.

| model | size | test | hand rewordings | 4B rewordings |
|---|---|---|---|---|
| Qwen3.5-4B with tool calls (yardstick) | about 2.5 GB | 95% (held-out set) | | |
| **nano-big** | 1.17 MB | **92%** | **95%** | **83%** |
| **nano** (`nano.bin`) | 288 KB | **89%** | **87%** | **80%** |
| nano version 3 (no typing noise) | 292 KB | 84% | 79% | 59% |
| nano version 2 | 291 KB | 77% | 75% | 60% |
| Tiny-2.1, an existing character model, fine-tuned and grown to 8 layers | 754 KB | 81% | 78% | 63% |
| Tiny-2.1 fine-tuned, 3 layers | 295 KB | 72% | 58% | 46% |

- **Where it fails.** Requests with several separate parts ("open Left with alpha and Right with beta") and
  hard goals that depend on reading what is already in windows.
- **What it cannot do.** It writes no new prose: a poem is put together from template lines around a topic
  word. It knows nothing of the private art library (primers).

## Examples

Each example is a request typed into the browser page, the program each model wrote, and the desk after the
program ran. Every desk starts from the same opening desk with four art windows. Times are in the browser in a
headless test machine, slower than the CPU times above; the first request of a page is the slowest.

{{include examples.md}}

{{include ../blocks/desk-pictures.md}}

## Where to read more

Click any file name on this page to read it here.

| file | covers |
|---|---|
| `tools/local_agent/nano/README.md` | the model, its results and how to train and score it |
| `tools/local_agent/nano/dsl.py` | the command language and the executor |
| `tools/local_agent/nano/gen.py` | how training pairs are generated |
| `tools/local_agent/nano/model.py` | the transformer, with the copy step |
| `tools/local_agent/nano/runtime.py` | the int8 file and the numpy runtime with grammar-constrained decoding |
| `tools/local_agent/nano/evaluate.py` | scoring on a live desk |
| `tools/local_agent/nano/paraphrases.jsonl` | the hand rewordings used for testing |
| `tools/local_agent/eval/goals.jsonl` | the test goals |
| `tools/local_agent/nano/web/build_demo.py` | the one-file browser page |
| `docs/explainers/nano/shots.json` | the requests behind the examples on this page |

## README

The nano folder's own README, with the commands to train and score.

+++ Read the full README
{{include ../../../tools/local_agent/nano/README.md}}
+++
