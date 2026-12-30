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
       app/donut.txt app/llm/config app/llm/sdk_bridge app/screens tests/resident/resident_lib.py unkernel/web/cell.ttf unkernel/web/OFL.txt"      # cell.ttf: the letters of the desk's pictures
own=build/bundle      # what is not in git, laid out as in the checkout
mkdir -p $own/build/app
strip -o $own/build/app/wwdos build/app/wwdos
echo "wibandwob-dos-tvision at $(git rev-parse HEAD), $(uname -m). No git here: to change the app, clone the repository." > $own/BUNDLE.txt
# Every command and what it does, for a machine where nobody can ask the desk (no Unix sockets: tools/tape.py once).
python3 - > $own/COMMANDS.txt <<'E'
import sys; sys.path.insert(0, "tools")
from rexdesk import Desk
with Desk("bundle", backend="pty") as d:
    for c in sorted(d.ipc_json("get_capabilities")["commands"], key=lambda c: c["name"]):
        print(f"{c['name']}: {' '.join(c['description'].split())}")
    for n in d.ipc_json("help").get("socket", []):
        print(f"{n}: {d.ipc_json('help', name=n)['description']}")
E
git archive -o build/bundle.tar HEAD $FILES
tar -rf build/bundle.tar -C $own build BUNDLE.txt COMMANDS.txt
gzip -c build/bundle.tar > "$out"
