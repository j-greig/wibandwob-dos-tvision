#!/bin/zsh
# Live demo: the local agent works through goals on a visible WibWob-DOS desktop.
# Wib and Wob (2B voice model + Apple say) speak before and after each goal.
# Usage: tools/local_agent/demo.sh            (from the repo root)
# Needs: ~/models/nemotron-bolt E2B gguf, ~/models/qwen3.5-2b gguf, Ghostty.
set -u
cd "${0:A:h}/../.."
REPO=$PWD
INST=demo; API=8195; LLM=8180; VOX=8185
export WIBWOB_INSTANCE=$INST

tmux -L $INST kill-server 2>/dev/null
# a dead desktop can leave its socket behind; the new one refuses to start on it
for i in {1..10}; do pgrep -f "WIBWOB_INSTANCE=$INST " >/dev/null || break; sleep 1; done
rm -f /tmp/wibwob_$INST.sock
pkill -f "WIBWOB_INSTANCE=$INST " 2>/dev/null
if [[ ${DEMO_TERM:-rex} == none ]]; then :  # desktop already running (rex layout below)
elif [[ ${DEMO_TERM:-rex} == rex ]]; then
  # desktop straight in a Rex tab (no tmux); this script runs in a split below it
  rex window new WibWob-DOS -c "$REPO" --json -- env WIBWOB_INSTANCE=$INST WWDOS_HOME=/tmp/wwdos-$INST WWDOS_BOOT=0 WWDOS_SLEEP_MS=0 WWDOS_RESTORE=0 WWDOS_MIDI=off WWDOS_SOUND_OUT=null $REPO/build-glitch/app/wwdos >/dev/null
else
  tmux -L $INST new-session -d -s app -x 160 -y 50 "WIBWOB_INSTANCE=$INST WWDOS_HOME=/tmp/wwdos-$INST WWDOS_BOOT=0 WWDOS_SLEEP_MS=0 WWDOS_RESTORE=0 WWDOS_MIDI=off WWDOS_SOUND_OUT=null build-glitch/app/wwdos 2>/tmp/wwdos-$INST.log"
  open -na Ghostty --args --window-width=170 --window-height=52 -e tmux -L $INST attach -t app
fi
lsof -tiTCP:$API -sTCP:LISTEN >/dev/null || (tools/api_server/venv/bin/python -m tools.api_server.main --port=$API >/tmp/wwdos-$INST-api.log 2>&1 &)
curl -s -m2 localhost:$LLM/health | grep -q ok || (llama-server -m ~/models/nemotron-bolt/Nemotron-3.5-Bolt-E2B-Q4_K_M.gguf --jinja -c 16384 -ngl 99 --port $LLM >/tmp/demo-llm.log 2>&1 &)
curl -s -m2 localhost:$VOX/health | grep -q ok || (llama-server -m ~/models/qwen3.5-2b/*.gguf --jinja -c 4096 --port $VOX >/tmp/demo-vox.log 2>&1 &)

for i in {1..60}; do curl -s -m2 localhost:$LLM/health | grep -q ok && curl -s -m2 localhost:$VOX/health | grep -q ok && curl -s -m2 localhost:$API/state >/dev/null && break; sleep 2; done

GOALS=(
  "open a text editor and write a haiku about rain in it"
  "open three windows and arrange them side by side in a row"
  "make a title card: a figlet window that says WELCOME, with the life window on the right"
)
cd tools/local_agent
for g in $GOALS; do
  echo; echo "=== GOAL: $g"
  uv run -q python3 voices/voices.py "we are about to try this: $g" --port $VOX --say 2>/dev/null
  uv run -q --with httpx python3 -u loop.py --goal "$g" --api http://127.0.0.1:$API --llm http://127.0.0.1:$LLM --steps 16 2>&1 | grep -E '^\[|"passed"|done'
  uv run -q python3 voices/voices.py "we just finished trying: $g. look at the screen" --port $VOX --scramble --say 2>/dev/null
  sleep 4
done
echo; echo "demo finished. stop: tmux -L $INST kill-server; pkill -f 'port $VOX'"
