#!/bin/sh
# Build the network files. KIT is a checkout of github.com/cognizant-ai-labs/agentic-web.
set -e
KIT="${KIT:?set KIT to a checkout of cognizant-ai-labs/agentic-web}/skills/agentify-website"
for net in site/tool_bench club/club_desk; do
  [ -f "$net.hocon" ] || continue
  node "$KIT/scripts/build_network.mjs" "$net.hocon" --manifest "$(dirname $net)/agent-manifest.json" --runtime site/runtime
done
