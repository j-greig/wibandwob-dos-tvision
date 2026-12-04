# Desk stories

A `.story` file holds a stage (windows and a cast of text figures) and a timeline of moves. `tools/desk_story.py`
plays it on a running desk through the sprite and pan commands (`docs/desk-sprites.md`, `docs/pan-mode.md`).
Standard library only.

```
python3 tools/desk_story.py FILE.story            lay out the stage, play the timeline in a loop
python3 tools/desk_story.py FILE.story --once     one pass
python3 tools/desk_story.py FILE.story --quiet    no spoken voices
python3 tools/desk_story.py FILE.story --keep     reuse the windows on the desk (same order as the stage)
python3 tools/desk_story.py FILE.story --check    parse only
python3 tools/desk_story.py FILE.story --sock=P   another desk's socket
```

Example with no outside files: `tools/stories/parcel.story`.

## File layout

```
---
title: Parcel
sock: /tmp/wibwob_pan.sock
floor: 12
---

== stage ==
window left  at=2,1  size=40x16 text=room.txt
cast   box   rest=parcel.txt speed=12

== timeline ==
box put left 2 floor
box: hello.
box hop right
```

Front matter is `key: value` lines. The player reads `sock` (default `/tmp/wibwob_pan.sock`), `floor` (the row
under a figure's feet, default 22) and `primers` (a folder of drawings). Every key is also a variable: `$key` in a
later line is replaced by its value, and `~` expands. `$here` is the story's folder. `#` starts a comment line.

## Stage

| line | meaning |
|---|---|
| `window NAME at=X,Y [size=WxH] exec="command"` | a terminal window running the command; X,Y are world cells of the frame's top-left; size includes the frame (default 82x27) |
| `window NAME at=X,Y size=WxH text=FILE` | a window showing a text file (path from the story's folder) |
| `cast NAME POSE=DRAWING ... [speed=14] [voice="say voice"] [rate=190] [fg=auto]` | a figure; the first pose is the resting one; `walk`, `jump`, `right`, `left` are used by the moves of those names. DRAWING is a file in the story's folder, or NAME.txt in `primers` |

Windows may sit anywhere in the world, overlap, and differ in size. A window placed later is in front. Place a
second view's windows one view width to the right and pan to them with `camera`.

## Timeline

One beat per line, played in order. Join beats with ` | ` to play them at the same time; the line ends when all end.

| beat | meaning |
|---|---|
| `NAME: text` | a line above the figure, spoken with its voice |
| `NAME put WIN X Y` | place the figure inside a window |
| `NAME walk X [Y]`, `NAME hop X [step=7 arc=2]` | move inside the window |
| `NAME cross WIN [right\|left\|up\|down]` | out one edge, in at the other window's opposite edge |
| `NAME jump WIN X Y [arc=8 ms=900 rest=0.3]` | through the air to a cell of another window; `rest` shows the resting pose first |
| `NAME float WX WY` | place the figure on the desk at a world cell, unbound |
| `NAME fly WX WY [arc=0 speed=N]` | move to a world cell; a figure in a window leaves it first |
| `NAME orbit WX,WY WX,WY ...` | fly the route in a loop in the background until `stop NAME` |
| `NAME pose POSE` | change the drawing |
| `camera X Y [ms=1500]`, `camera home` | pan the view, eased |
| `slide WIN DX DY [ms=1500] [with=NAME,NAME]` | move a window; figures inside it go with it; `with` names unbound figures the window pushes (or that push it) |
| `slide WIN home` | back to its stage position |
| `wait SECONDS`, `stop [NAME]` | pause; end an orbit |

X is a cell inside the window, or `left` / `right` (touching that edge). Y is a cell, or `floor`, `floor-3`.
WX, WY, DX, DY are world cells. A push is a `slide` with the pusher standing against the window's edge:
`wob fly 139 24`, then `slide crate 30 0 with=wob`.

Start a looping story's timeline with the beats that reset it (`camera home`, `slide WIN home`, `put`).

## Check a story

Ghostty does not repaint a covered window. Play the story in a tmux desk and read the frames:
`tests/resident/resident_lib.py` `Desk(name, cols, rows).start()`, then `desk_story.py FILE --once --quiet --sock=<desk.sock>`.
