#!/usr/bin/env bash
# Runs inside a Hugging Face Job (image vllm/vllm-openai) or, for a dry run, on any Ubuntu box:
# builds wwdos from the source tarball, starts DESKS private desktops with an API each, serves the model
# with vLLM (or fake_llm.py when FAKE_LLM=1), and runs rollouts.py sample across all desks into $OUT.
#
# Inputs (env): SRC (dir holding wwdos-src.tar.gz, default /src), OUT (results dir, default /out/<job id>),
#   DESKS (default 12), ROLLOUT_K (default 8; HF Jobs refuses one-letter env names), MODEL (default Qwen/Qwen3.5-4B), ONLY_FILE (goal ids, default
#   train/train_goals.txt in the tarball), STEPS (default 12), TEMPERATURE (default 1.0), FAKE_LLM=1 (no GPU),
#   WORK (build dir, default /work), SKIP_APT=1 (build deps already installed).
set -euo pipefail
SRC=${SRC:-/src}
JOB=${HF_JOB_ID:-local-$(date +%s)}
OUT=${OUT:-/out/$JOB}
DESKS=${DESKS:-12}
K=${ROLLOUT_K:-${K:-8}}
MODEL=${MODEL:-Qwen/Qwen3.5-4B}
STEPS=${STEPS:-12}
TEMPERATURE=${TEMPERATURE:-1.0}
WORK=${WORK:-/work}
LLM_PORT=8000
mkdir -p "$OUT" "$WORK"
exec > >(tee -a "$OUT/job.log") 2>&1
echo "job $JOB: $DESKS desks, K=$K, model $MODEL, out $OUT ($(date -u +%FT%TZ))"

if [[ ${SKIP_APT:-0} != 1 ]]; then
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq cmake g++ make libncurses-dev libssl-dev tmux curl locales >/dev/null
fi
command -v uv >/dev/null || pip install -q uv

tar xzf "$SRC/wwdos-src.tar.gz" -C "$WORK"
cd "$WORK"
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build --target wwdos -j"$(nproc)" 2>&1 | tail -2
uv venv -q --clear /opt/apivenv
uv pip install -q -p /opt/apivenv -r tools/api_server/requirements.txt httpx

if [[ ${FAKE_LLM:-0} == 1 ]]; then
  python3 tools/local_agent/train/hf_job/fake_llm.py $LLM_PORT &
  TAG=fake
else
  # thinking off by default (loop.py also sends enable_thinking per request); 16k context fits the harness
  vllm serve "$MODEL" --port $LLM_PORT --max-model-len 16384 --enable-auto-tool-choice \
    --tool-call-parser qwen3_coder --reasoning-parser qwen3 \
    --default-chat-template-kwargs '{"enable_thinking": false}' > "$OUT/vllm.log" 2>&1 &
  TAG="$(basename "$MODEL")-vllm"
fi

apis=()
for i in $(seq 1 "$DESKS"); do
  tmux -L desks new-session -d -s "d$i" -x 160 -y 50 \
    "WIBWOB_INSTANCE=job$i WWDOS_HOME=/tmp/wwdos-home$i WWDOS_BOOT=0 WWDOS_SLEEP_MS=0 WWDOS_RESTORE=0 \
     WWDOS_MIDI=off WWDOS_SOUND_OUT=null TERM=xterm-256color build/app/wwdos 2>/tmp/wwdos$i.log"
  sleep 0.5
  WIBWOB_INSTANCE=job$i /opt/apivenv/bin/python -m tools.api_server.main --port=$((8300 + i)) >/tmp/api$i.log 2>&1 &
  apis+=("http://127.0.0.1:$((8300 + i))")
done

for _ in $(seq 1 180); do  # model download and load can take several minutes
  curl -sf -m2 localhost:$LLM_PORT/health >/dev/null && break
  sleep 5
done
curl -sf -m2 localhost:$LLM_PORT/health >/dev/null || { echo "model server never came up"; tail -40 "$OUT/vllm.log" || true; exit 1; }
for u in "${apis[@]}"; do
  for _ in $(seq 1 30); do curl -sf -m2 "$u/state" >/dev/null && break; sleep 1; done
done
echo "servers up ($(date -u +%FT%TZ))"

ONLY_FILE=${ONLY_FILE:-tools/local_agent/train/train_goals.txt}
IFS=,; API_LIST="${apis[*]}"; unset IFS
/opt/apivenv/bin/python tools/local_agent/train/rollouts.py sample --llm http://127.0.0.1:$LLM_PORT \
  --api "$API_LIST" --only-file "$ONLY_FILE" --k "$K" --steps "$STEPS" --temperature "$TEMPERATURE" \
  --model-tag "$TAG" --out "$OUT" 2>&1 | tee "$OUT/sample.log"
echo "done ($(date -u +%FT%TZ))"
tmux -L desks kill-server || true
