#!/bin/zsh
# Rex demo: WibWob-DOS on top, agent log and say voices in a split below, in the front Rex window.
# Usage: zsh tools/local_agent/demo-rex.sh   (Rex app open). Stop: Alt-X in the desktop.
R=${0:A:h:h:h}; S=$(rex session ls --json | grep -o '"session_id": *"[^"]*"' | head -1 | cut -d'"' -f4)
V=$(rex session inspect $S --json | uv run python3 -c "import json,sys;d=json.load(sys.stdin);d=d.get('session',d);print([w for w in d['windows'] if w['window_id']==d['active_window_id']][0]['focused_block_id'])")
# close Agent panes left by earlier runs, so splits do not pile up
for b in $(rex session inspect $S --json | python3 $R/tools/local_agent/rex_agent_blocks.py); do rex block close $b; done
pkill -f "tools/local_agent/demo.sh"; pkill -f "loop.py --goal"; kill $(lsof -t /tmp/wibwob_demo.sock 2>/dev/null) 2>/dev/null; sleep 1; rm -f /tmp/wibwob_demo.sock
rex send -b $V "cd $R && WIBWOB_INSTANCE=demo WWDOS_HOME=/tmp/wwdos-demo WWDOS_BOOT=0 WWDOS_SLEEP_MS=0 WWDOS_RESTORE=0 WWDOS_MIDI=off WWDOS_SOUND_OUT=null build-glitch/app/wwdos 2>/tmp/wwdos-demo.log" && rex send-key -b $V enter
rex split -b $V --split=below --ratio 30 --label Agent --focus=false -c $R --keep-open -- env DEMO_TERM=none zsh tools/local_agent/demo.sh
osascript -e 'tell application "Rex" to activate'
