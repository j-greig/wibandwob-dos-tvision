#!/usr/bin/env bash
# Runs inside a Hugging Face Job (image vllm/vllm-openai) or, for a dry run, on any Ubuntu box. Stages, each
# turned on by its env vars, all writing under $OUT:
#   SELECT_FROM  rollouts.jsonl paths (space separated): rollouts.py select -> $OUT/rft (passing runs, holdout out)
#   TRAIN=1      train_sft.py on $OUT/rft -> $OUT/sft/{adapter,merged}
#   NANO_ARGS    train.py arguments: train the nano model on the GPU, export $OUT/nano.bin, and stop
#   EVALS        "tag=model=goals=k ..." : for each, serve model with vLLM as <tag> and sample the goals into
#                $OUT/<tag>/ (model "sft" means $OUT/sft/merged; goals train|holdout|all|<file>)
# Without SELECT_FROM/TRAIN/EVALS it does what the first job did: EVALS="base=$MODEL=train=$ROLLOUT_K".
#
# Other inputs (env): SRC (dir holding wwdos-src.tar.gz, default /src), OUT (default /out/<job id>),
#   DESKS (12), MODEL (Qwen/Qwen3.5-4B), STEPS (12), TEMPERATURE (1.0), PER_GOAL (2), EPOCHS (2), LR (1e-4),
#   FAKE_LLM=1 (stand-in model, no GPU), WORK (/work), SKIP_APT=1 (build deps already there).
#   HF Jobs refuses one-letter env names, so K is ROLLOUT_K.
set -euo pipefail
SRC=${SRC:-/src}
JOB=${HF_JOB_ID:-local-$(date +%s)}
OUT=${OUT:-/out/$JOB}
DESKS=${DESKS:-12}
MODEL=${MODEL:-Qwen/Qwen3.5-4B}
STEPS=${STEPS:-12}
TEMPERATURE=${TEMPERATURE:-1.0}
WORK=${WORK:-/work}
LLM_PORT=8000
EVALS=${EVALS:-}
if [[ -z "$EVALS" && -z "${SELECT_FROM:-}" && ${TRAIN:-0} != 1 ]]; then
  EVALS="base=$MODEL=train=${ROLLOUT_K:-${K:-8}}"
fi
mkdir -p "$OUT" "$WORK"
exec > >(tee -a "$OUT/job.log") 2>&1
echo "job $JOB: out $OUT, select '${SELECT_FROM:-}', train ${TRAIN:-0}, evals '$EVALS' ($(date -u +%FT%TZ))"

if [[ -n "${NANO_ARGS:-}" ]]; then
  # train the nano model (tools/local_agent/nano) on the job's GPU and export its int8 file; nothing else
  tar xzf "$SRC/wwdos-src.tar.gz" -C "$WORK"
  cd "$WORK"
  # shellcheck disable=SC2086
  python3 tools/local_agent/nano/train.py $NANO_ARGS --out "$OUT/nano.pt" 2>&1 | tee "$OUT/nano-train.log"
  python3 tools/local_agent/nano/runtime.py export "$OUT/nano.pt" "$OUT/nano.bin"
  echo "done ($(date -u +%FT%TZ))"
  exit 0
fi

if [[ ${SKIP_APT:-0} != 1 ]]; then
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq cmake g++ make libncurses-dev libssl-dev tmux curl locales >/dev/null
fi
command -v uv >/dev/null || pip install -q uv
tar xzf "$SRC/wwdos-src.tar.gz" -C "$WORK"
cd "$WORK"
uv venv -q --clear /opt/apivenv
uv pip install -q -p /opt/apivenv -r tools/api_server/requirements.txt httpx
PY=/opt/apivenv/bin/python
T=tools/local_agent/train

if [[ -n "${SELECT_FROM:-}" ]]; then
  # shellcheck disable=SC2086
  $PY $T/rollouts.py select $SELECT_FROM --out "$OUT/rft" --per-goal "${PER_GOAL:-2}" \
    --holdout tools/local_agent/eval/holdout.txt
fi

if [[ ${TRAIN:-0} == 1 ]]; then
  if [[ ${FAKE_LLM:-0} == 1 ]]; then
    echo "FAKE_LLM: skipping training"
  else
    pip install -q peft flash-linear-attention 2>&1 | tail -2 || true
    python3 $T/hf_job/train_sft.py --data "$OUT/rft" --base "$MODEL" --out "$OUT/sft" \
      --epochs "${EPOCHS:-2}" --lr "${LR:-1e-4}" 2>&1 | tee "$OUT/train.log"
  fi
fi

[[ -z "$EVALS" ]] && { echo "done ($(date -u +%FT%TZ))"; exit 0; }

cmake -B build -S . -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build --target wwdos -j"$(nproc)" 2>&1 | tail -1
apis=()
for i in $(seq 1 "$DESKS"); do
  tmux -L desks new-session -d -s "d$i" -x 160 -y 50 \
    "WIBWOB_INSTANCE=job$i WWDOS_HOME=/tmp/wwdos-home$i WWDOS_BOOT=0 WWDOS_SLEEP_MS=0 WWDOS_RESTORE=0 \
     WWDOS_MIDI=off WWDOS_SOUND_OUT=null TERM=xterm-256color build/app/wwdos 2>/tmp/wwdos$i.log"
  sleep 0.5
  WIBWOB_INSTANCE=job$i $PY -m tools.api_server.main --port=$((8300 + i)) >/tmp/api$i.log 2>&1 &
  apis+=("http://127.0.0.1:$((8300 + i))")
done
for u in "${apis[@]}"; do
  for _ in $(seq 1 30); do curl -sf -m2 "$u/state" >/dev/null && break; sleep 1; done
done
IFS=,; API_LIST="${apis[*]}"; unset IFS

for spec in $EVALS; do
  IFS='=' read -r tag model goals k <<<"$spec"
  [[ "$model" == sft ]] && model="$OUT/sft/merged"
  case "$goals" in
    train) gfile=$T/train_goals.txt ;;
    holdout) gfile=tools/local_agent/eval/holdout.txt ;;
    all) gfile="" ;;
    *) gfile="$goals" ;;
  esac
  echo "eval $tag: model $model, goals $goals, k=$k ($(date -u +%FT%TZ))"
  if [[ ${FAKE_LLM:-0} == 1 ]]; then
    python3 $T/hf_job/fake_llm.py $LLM_PORT & srv=$!
  else
    vllm serve "$model" --served-model-name "$tag" --port $LLM_PORT --max-model-len 16384 \
      --enable-auto-tool-choice --tool-call-parser qwen3_coder --reasoning-parser qwen3 \
      --default-chat-template-kwargs '{"enable_thinking": false}' > "$OUT/vllm-$tag.log" 2>&1 & srv=$!
  fi
  for _ in $(seq 1 180); do curl -sf -m2 localhost:$LLM_PORT/health >/dev/null && break; sleep 5; done
  if ! curl -sf -m2 localhost:$LLM_PORT/health >/dev/null; then
    echo "model server for $tag never came up"; tail -40 "$OUT/vllm-$tag.log" || true; kill $srv || true; continue
  fi
  only=()
  [[ -n "$gfile" ]] && only=(--only-file "$gfile")
  $PY $T/rollouts.py sample --llm http://127.0.0.1:$LLM_PORT --llm-model "$tag" --api "$API_LIST" "${only[@]}" \
    --k "$k" --steps "$STEPS" --temperature "$TEMPERATURE" --model-tag "$tag" --out "$OUT/$tag" \
    2>&1 | tee "$OUT/sample-$tag.log" | grep -v -E '^(PASS|fail) ' || true
  kill $srv || true; wait $srv 2>/dev/null || true
  sleep 5
done
echo "done ($(date -u +%FT%TZ))"
tmux -L desks kill-server || true
