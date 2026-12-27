# The desk a few seconds from now

A copy of the running desk goes ahead of it. A pane shows what the copy shows, so it holds its own patch of the desk as
it will be. Change something and the pane changes with it.

| command | what |
|---|---|
| `open_ahead s=8 [x= y= w= h=]` | a pane that shows what is behind it, 8 seconds from now (1 to 120) |
| `open_ahead ink=8 hold=800` | the future in one colour on black, so nobody takes it for now; one future stays 800 ms at least before another replaces it, so a changed mind does not flicker |
| `ahead_turn [id=] s=` or `by=` | how far it looks. In the pane: arrows, wheel, PgUp, PgDn |
| `ahead_state` | panes, copies, planned commands, and `refused`: the last eight planned lines that were answered with an error |
| `desk_ahead ms=8000 [file=PATH]` | the whole desk 8 seconds from now, as rows of text or as cells |
| `desk_ahead ms=500 line=<any command>` | try a command on the copy and see the result; this desk is not touched |
| `desk_ahead ask=<any command> [until=TEXT ms=30000 every=100]` | in how many ms the answer to that command will be another one, or have TEXT in it: `ask="app_state id=Coin" until=heads` says how long after now, so the pane can be given that `s=` |
| `later ms=3000 line=<any command>` | run a command when the desk's clock is 3 seconds on; `later clear=1` forgets them |

Tools menu: "Ten seconds from now".

## What a copy knows

- Everything the desk will do by itself: glides, sprites, weather, timers, tapes, chance, and what `later` has planned.
- Not what somebody has yet to do, what a program in a terminal will print, or what a model will say.
- The copy has no terminal, sockets or files, so nothing it does gets out: no sound, no writing, no answers.
- It has one thread. Work that another thread does stops there, and a lock that one held stays shut: a copy that does not answer in about a second is thrown away and another is made.
- A command that changes something and was not planned with `later`, a key or a click ends the copies; the next picture comes from new ones.
- At most four distances at once. Each is one process.

## Filming with it

On a stopped desk (`desk_clock rate=0`) the copy steps when the desk steps, so a pane is right to the cell and a film
comes out the same each time. Plan everything with `later` at the start (up to 20,000 lines), or the pane cannot know of it. A planned command does not end the copies: they knew. A window moved by
a script at the time is a surprise to the pane; that can be the point.

Sprites do not stand in front of a pane, except those with `front=1`.

## In the code

`app/desk_ahead.cpp`: `fork()`, the screen buffer comes back through shared memory. Terminal build only; the browser
desktop has no `fork()` and none of these commands. `clockRun`, `clockStop`, `clockHold` and `afterStep` in
`app/desk_clock.h` are what it steps with. A pass may use `later` and `desk_ahead line=` for what it may use directly.

Test: `python3 tests/resident/test_desk_ahead.py` (about 4 s).
