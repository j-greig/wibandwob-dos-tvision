#!/usr/bin/env bash
# Packs a desk that runs with no clone and no install: build/app/wwdos, and every file of HEAD that a running desk or
# its tools read. GitHub puts it on the "ready-builds" release (.github/workflows/ready-build.yml); how to use it:
# README.md, "Without a clone".
#
#   tools/desk_bundle.sh OUT.tgz     build/app/wwdos must be there (tools/cloud_setup.sh)
set -euo pipefail
[ $# = 1 ] || { sed -n '2,6p' "$0"; exit 2; }
out=$(realpath "$1")
cd "$(dirname "$0")/.."
FILES="LICENSE README.md CLAUDE.md AGENTS.md .agents .claude docs tools modules places scores residents casts rooms tracks paintings
       app/donut.txt app/llm/config app/llm/sdk_bridge app/screens tests/resident/resident_lib.py"
own=build/bundle      # what is not in git, laid out as in the checkout
mkdir -p $own/build/app
strip -o $own/build/app/wwdos build/app/wwdos
echo "wibandwob-dos-tvision at $(git rev-parse HEAD), $(uname -m). No git here: to change the app, clone the repository." > $own/BUNDLE.txt
git archive -o build/bundle.tar HEAD $FILES
tar -rf build/bundle.tar -C $own build BUNDLE.txt
gzip -c build/bundle.tar > "$out"
