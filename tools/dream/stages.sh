#!/bin/sh
# Keep a copy of the net at every 200 steps while train.py runs: the half-trained ones dream best.   stages.sh TRAIN_FOLDER LOG KEEP_FOLDER
last=
while true; do
  n=$(grep -oE '^[0-9]+00 ' "$2" | tail -1 | tr -d ' ')
  if [ -n "$n" ] && [ "$n" != "$last" ] && [ $((n % 200)) = 0 ]; then
    sleep 5; mkdir -p "$3/$n" && cp "$1/net.pt" "$1/vocab.json" "$3/$n/"; last=$n
  fi
  sleep 10
done
