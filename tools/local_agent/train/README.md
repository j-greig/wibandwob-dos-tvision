# Local agent training

Run these commands from the repository root. Generation uses the live WibWob-DOS API and Claude Code with a subscription login or `CLAUDE_CODE_OAUTH_TOKEN`. Use a dedicated desktop instance. The generator closes all windows before each task and leaves the final desktop visible.

```sh
# Preview seeded tasks without contacting Claude or the desktop.
uv run --offline --no-python-downloads tools/local_agent/train/gen_teacher.py --count 8

# Collect verified trajectories.
uv run --offline --no-python-downloads tools/local_agent/train/gen_teacher.py \
  --dedicated-desktop --api http://127.0.0.1:8089 --count 40 \
  --out /tmp/wwdos-teacher

# If uv lacks a cached httpx environment, use the existing API venv.
# tools/api_server/venv/bin/python -B tools/local_agent/train/gen_teacher.py ...

python3 tools/local_agent/train/to_mlx.py /tmp/wwdos-teacher/*.jsonl \
  --out /tmp/wwdos-mlx

tools/local_agent/train/train_lora.sh /path/to/local-mlx-4bit-base \
  /tmp/wwdos-mlx /tmp/wwdos-adapter
```

The driver runs `claude -p --model sonnet` once per action with the system prompt from the student harness, chat history and current tool schemas. It reads a structured tool call from Claude's JSON output and executes it through the harness. The Claude process runs without API-key credentials or built-in tools. Each accepted run records the OpenAI chat messages, schemas and raw API state before and after each action. Acceptance requires a successful `look` immediately before `done`, successful tool calls and a final layout that matches the requested types and order. When `eval/checks.py` is present, its `run_check` also verifies the final state. Use `--checks PATH` to select an alternate module with that interface.

The starter generator covers rows, columns, grids and horizontal splits on the live canvas. Each task starts with an empty desktop. Content and repair tasks, varied starting states, recovery sampling, held-out tool-argument BPB and GRPO are outside this first scaffold.

The converter accepts JSONL records with `goal`, `verified: true`, `messages` and `tools`. Fields can also appear on the `start` and `end` records of a run. Provide `tools_by_turn` when the schemas change between assistant turns. MLX gets one chat prefix ending at each assistant turn, with the exact tools for that turn. With prompt masking enabled, only the last assistant reply in each prefix contributes to loss. Tool arguments are parsed from OpenAI's JSON strings to objects for the tokenizer template. Splits approximate 80/10/10 by group, with at least one group per split when three or more exist. A `group` keeps a task family together. Without it, the normalized goal is the grouping key.

The older files in `logs/local_agent/` have flattened step summaries, truncated results and no explicit verifier pass. The converter reports these as skipped. If every record is skipped, it exits with status 1 before writing any splits.

The launcher uses cached MLX-LM packages and a local 4-bit MLX base. Start with a 2B model on the 16 GB M1. Defaults are batch 1, gradient accumulation 4, gradient checkpointing, rank 8 on 16 layers, learning rate 1e-5 and 400 iterations. Set `ITERS` or `MAX_SEQ_LENGTH` to override the defaults. Check that the selected tokenizer renders a sample with tool calls, results and state messages the same way as the student runtime. Inspect tokenized lengths before training so final assistant targets fit the sequence limit.

## Self-rollouts: rejection-sampled SFT from the student's own runs

`rollouts.py` runs the student K times per goal (temperature 1.0) in the real harness and scores each run with
`eval/checks.py`. It records the exact request at every turn (loop.py compacts old state, so each turn's prompt is
the recorded one, not the previous prompt plus a message). Reward: 0 unless the check passes and `finish_task` was
accepted, else 1 + 0.1 * clip(1 - tool_calls / 15, 0, 1), the Hugging Face harness-adapter formula.

```sh
# 8 runs per goal on a dedicated desktop; writes rollouts.jsonl and profile.jsonl
uv run tools/local_agent/train/rollouts.py sample --llm http://127.0.0.1:8180 --api http://127.0.0.1:8195 \
  --k 8 --out /tmp/wwdos-rollouts

# passing runs only, fewest tool calls first, eval goals excluded; then train as above
uv run tools/local_agent/train/rollouts.py select /tmp/wwdos-rollouts/rollouts.jsonl --out /tmp/wwdos-rft \
  --per-goal 2 --holdout tools/local_agent/eval/holdout.txt
tools/local_agent/train/train_lora.sh /path/to/local-mlx-4bit-base /tmp/wwdos-rft /tmp/wwdos-adapter
```

`profile.jsonl` bands each goal: `solved` (K/K), `mixed` or `never`. Only mixed goals carry a learning signal;
send never goals to the teacher. `eval/holdout.txt` lists the 35 goals kept out of training. Test without a desk or
model: `uv run --with httpx tools/local_agent/train/test_rollouts.py`.

## Rollouts on Hugging Face hardware

`hf_job/job.sh` builds wwdos inside a Hugging Face Job (image `vllm/vllm-openai`), starts 12 private desks with an
API each, serves Qwen3.5-4B with vLLM, and runs `rollouts.py sample` across all desks (`--api` takes a comma list;
one worker per desk) on the 57 goals in `train_goals.txt`. `hf_job/submit.py` packs the tracked source
(no modules-private), syncs it to the account's private jobs-artifacts bucket and starts the job:

```sh
hf auth login                                           # once, a token with Jobs access
uv run tools/local_agent/train/hf_job/submit.py run     # l4x1, $0.80/h, 2 h timeout
hf jobs logs <job id>
uv run tools/local_agent/train/hf_job/submit.py fetch   # results to ~/wwdos-rollouts/hf
```

`~/.config/uv/uv.toml` pins `exclude-newer`; run these with `uv run --exclude-newer <recent date>` when uv cannot
resolve `huggingface_hub>=2.7`. `pack` ships the working tree of tracked files only: `git add` a new file first.

`--phases` runs one or more steps in one job (default `sample`); with more than one, each writes its own folder:

| phase | does | writes |
|---|---|---|
| `sample` | K runs per training goal | `train/` |
| `holdout` | `EVAL_K` (4) runs per `eval/holdout.txt` goal at `EVAL_TEMP` (0.7) | `holdout-base/` |
| `sft` | `rollouts.py select` on `train/` plus `--prior` files, LoRA SFT (`sft.py`), merge, serve the merged model | `sft-data/`, `sft.log`, `adapter/` |
| `tuned` | holdout and training goals again on the merged model (`TUNED_TRAIN=0` skips training goals) | `holdout-tuned/`, `train-tuned/` |

```sh
uv run tools/local_agent/train/hf_job/submit.py run --steps 16 --timeout 4h --to ~/wwdos-rollouts/hf-run2 \
  --phases "sample holdout sft tuned" --prior ~/wwdos-rollouts/hf/rollouts.jsonl --env EPOCHS=2
```

Give each concurrent job its own `--to`: `fetch` reads the job id from `LAST_JOB` in that folder.

Dry run without a GPU on any Ubuntu box with the build deps:
`uv run tools/local_agent/train/hf_job/submit.py pack`, then
`SRC=~/.cache/wwdos-hf-job OUT=/tmp/jobout WORK=/tmp/jobwork FAKE_LLM=1 SKIP_APT=1 DESKS=4 K=2 bash ~/.cache/wwdos-hf-job/job.sh`
(`fake_llm.py` opens the window the goal names, reads the screen and finishes).
vLLM serves the bf16 weights, not the Q4_K_M GGUF the Mac runs, so pass rates can differ a little from the Air's.
