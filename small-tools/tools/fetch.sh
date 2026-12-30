#!/bin/sh
# Get the two parts that are not kept here: the browser desktop (built by this repo's web-build
# job) and the agent runtime (cognizant-ai-labs/agentic-web, Apache-2.0). Needs gh and git.
set -e
KIT_COMMIT=a5efcf59148eebb7f37a97874532f9f6d03637df
REPO=j-greig/wibandwob-dos-tvision
mkdir -p site/desk
cp ../embed/wibwob-embed.js site/desk/
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
if [ ! -f site/desk/desk.html ]; then
  id=$(gh api "repos/$REPO/actions/artifacts?name=pages&per_page=50" --jq '[.artifacts[] | select(.workflow_run.head_branch == "main" and .expired == false)][0].id')
  gh api "repos/$REPO/actions/artifacts/$id/zip" > "$tmp/pages.zip"
  unzip -q -o "$tmp/pages.zip" -d "$tmp/pages"
  cp "$(find "$tmp/pages" -name wwdos-webgl.html | head -1)" site/desk/desk.html
fi
if [ ! -d site/runtime ]; then
  git clone -q --filter=blob:none https://github.com/cognizant-ai-labs/agentic-web "$tmp/kit"
  git -C "$tmp/kit" checkout -q "$KIT_COMMIT"
  cp -r "$tmp/kit/skills/agentify-website/runtime" site/runtime
fi
ls -la site/desk/desk.html site/runtime/index.js
