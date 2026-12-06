#!/bin/sh
# Switchboard live: the Works deck that shows every Rex tab (modules-private/works/screens/switchboard),
# fed by tools/rex/wibwob_relay.lua. Run from the repo root, inside Rex or with a Rex server running.
#   tools/rex/switchboard.sh [desk socket]     # also forwards events to a desk when its socket answers
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
DECK="$ROOT/modules-private/works/screens/switchboard"
LIVE=${SWITCHBOARD_DIR:-/tmp/switchboard}
SOCK=${1:-/tmp/wwdos.sock}
[ -d "$DECK" ] || { echo "no $DECK: mount modules-private (modules/README.md)"; exit 1; }
mkdir -p "$LIVE"
cp "$DECK"/switchboard.deck "$LIVE"/
for f in switch.board switch.feed switch.data; do [ -f "$LIVE/$f" ] || cp "$DECK/$f" "$LIVE/"; done
rex do "$ROOT/tools/rex/wibwob_relay.lua" --all repo="$ROOT" sock="$SOCK" board="$LIVE" >/tmp/switchboard-relay.log 2>&1 &
RELAY=$!
trap 'kill $RELAY 2>/dev/null' EXIT INT TERM
"$ROOT/build-works/works" "$LIVE/switchboard.deck"
