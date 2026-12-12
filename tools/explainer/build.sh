#!/bin/sh
# Build an explainer page: desk pictures (optional), the onepager build, then a one-file copy for sharing.
#
#   tools/explainer/build.sh NAME [--shoot] [--page PATH/nano-desk.html]
#
# NAME is a folder under docs/explainers/ holding page.md (and shots.json when the page has desk pictures).
# The onepager build comes from the heartbeat repo's onepager skill; set ONEPAGER to its folder when it is
# not at ~/Repos/wibandwob-heartbeat/.claude/skills/onepager.
set -e
cd "$(dirname "$0")/../.."
name=$1; shift || { echo "usage: tools/explainer/build.sh NAME [--shoot] [--page PAGE]"; exit 2; }
dir=docs/explainers/$name
[ -f "$dir/page.md" ] || { echo "no $dir/page.md"; exit 1; }
shoot=; page=
while [ $# -gt 0 ]; do
  case $1 in --shoot) shoot=1;; --page) page="--page $2"; shift;; *) echo "unknown option $1"; exit 2;; esac
  shift
done
ONEPAGER=${ONEPAGER:-$HOME/Repos/wibandwob-heartbeat/.claude/skills/onepager}
if [ -n "$shoot" ]; then
  NODE_PATH=${NODE_PATH:-$(npm root -g)} node tools/explainer/shoot.js "$dir/shots.json" $page
fi
uv run "$ONEPAGER/scripts/build.py" . --page "$dir/page.md"
python3 tools/explainer/inline.py "$dir/index.html"
