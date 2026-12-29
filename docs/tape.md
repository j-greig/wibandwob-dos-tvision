# The tape

A tape is the desk remembered: every screen, every command with who ran it, and the person's own keys and clicks.
You can scrub it, step from act to act, go back to any moment and carry on from there, or send it to somebody who
says "it did not do that here".

    Tools > Desk things > Record                 or   tape action=start called="the bug"
    tape action=mark text="here it goes wrong"
    tape action=stop
    open_tape called="the bug"            the window; without called=, the newest

In the window: Space plays, Left and Right go a second, PgUp and PgDn ten, Up and Down go to the act before or after,
Home and End to the ends, the mouse drags the line of time, F forks the desk from here, E writes a text film.
A red dot at the end of the menu bar says a tape is running.

| command | what |
|---|---|
| `tape action=start\|stop\|toggle\|mark\|state [called= fps= text=]` | record |
| `tape_state` | is one running, how many seconds it has or the last one had, and which there are; `played` after a playback |
| `tape_read [called= at=]` | its commands, marks and the screen at a moment, as text |
| `open_tape`, `tape_show id= at= play= line=` | the window. Under the picture is what was done; `line=marks` shows only the words of `action=mark` |
| `tape_fork called= at=` | make the desk what it was then |
| `tape_export called= as=film\|text [from= to= fps=]` | a colour text film (`open_colour_film` plays it), or a list |

## The file

`WWDOS_HOME/TAPES/NAME.cast` is an asciinema v2 cast, so asciinema and `tools/cast_to_video.py` play it. Beside the
`o` lines (the screen) and `m` lines (marks) it has three of ours, which other players skip:

| | |
|---|---|
| `c` | a command: `{by, source, name, id, ok, kv}`; `id` is the window it named or made |
| `p` | one key or click of the person's |
| `s` | the whole desk as a workspace, when it changed: at most every 5 seconds, and soon after somebody types |

A command that keeps its words out of the act log (the notebook) keeps them off the tape as commands. **The screen is
on the tape**, and so is what was typed: read a tape before you send it.

A tape ends by itself at 256 MB, or when the terminal changes size.

## Going back

`tape_fork` first saves the desk that is there to `WWDOS_HOME/FORKS`, then loads the last `s` before the moment and
runs the commands between again. Only commands that stay on the desk run again (`app/command_scope.cpp`): a fork never
speaks, sends or starts a program a second time. What was left out is in the answer. What a window was thinking (a
game's board, a mould's growth) starts afresh unless its feature keeps it (`DeskFeature::keep`).

## The same again

    python3 tools/tape.py replay bug.cast --bin build/app/wwdos

starts a clean desk of the tape's size, plays the keys and the commands into it in their order, and compares the last
screen. That is a bug report anybody can run, and a test nobody had to write. Art that is random or tells the time will
differ; the answer says which rows. `tools/tape.py` also lists tapes and makes an mp4.

    python3 tools/tape.py once out.png 'open_cube x=2 y=1 w=40 h=16'

runs lines on a desk that needs no socket and no tmux, for sandboxes that refuse both: the lines go in as a tape, and the last screen comes out.

`WWDOS_TAPE=1` (or a name) records from the first moment. `WWDOS_TAPE_PLAY=NAME`, `WWDOS_TAPE_SPEED` play one; commands
that reach past the desk are left out unless `WWDOS_TAPE_ALLOW=out`.

Tests: `tests/resident/test_tape.py`.
