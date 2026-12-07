#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 3 ]]; then
    echo "Usage: $0 LOCAL_MLX_4BIT_MODEL DATA_DIR ADAPTER_DIR" >&2
    exit 2
fi

model=$1
data=$2
adapter=$3
python3 - "$model/config.json" <<'PY'
import json
import sys
from pathlib import Path

path = Path(sys.argv[1])
if not path.is_file():
    sys.exit("Pass a local MLX model directory containing config.json.")
config = json.loads(path.read_text())
quant = config.get("quantization") or config.get("quantization_config") or {}
if quant.get("bits") != 4:
    sys.exit("The base model must declare 4-bit quantization.")
PY

for split in train valid test; do
    if [[ ! -s "$data/$split.jsonl" ]]; then
        echo "Missing or empty dataset split: $data/$split.jsonl" >&2
        exit 2
    fi
done

config=$(mktemp)
trap 'rm -f "$config"' EXIT
cat > "$config" <<'YAML'
lora_parameters:
  rank: 8
  scale: 20.0
  dropout: 0.0
grad_accumulation_steps: 4
YAML

HF_HUB_OFFLINE=1 uvx --offline --no-python-downloads --from "${MLX_LM_PACKAGE:-mlx-lm}" mlx_lm.lora \
    --config "$config" --model "$model" --data "$data" --adapter-path "$adapter" \
    --train --test --test-batches -1 --mask-prompt --batch-size 1 --grad-checkpoint \
    --num-layers 16 --iters "${ITERS:-400}" --learning-rate 1e-5 \
    --max-seq-length "${MAX_SEQ_LENGTH:-4096}" --steps-per-eval 50 --save-every 100
