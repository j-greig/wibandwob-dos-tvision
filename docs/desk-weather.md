# Desk weather

Rain, drizzle and snow that cross the whole desk. Wib & Wob asked for it: "weather that crosses the whole desk:
rain runs down window frames and pools on the title bars below."

```
                    \
                                                       ▁▁
       ▁▁▁▁▁▁▁▁▁▁▁▁▂▁▁▁▁▁▁▁▁▂▁▁▁▁▁▁▁▁▁▁           ╔═[■]════ tin roof ════[↑]═╗
      ┌─────────── notebook ───────────┐          ║                         ▲║
      │                               ▲│          ║                         ▓║
     '│                               ▓│          ║                         ▓║
      │                               ▓│          ║                         ▓║
      │                               ▓│         .║                         ▓║
      │                               ▼│'         ║                         ▼║
      └────────────────────────────────┘          └─════════════════════════─┘
          '                                    \ \
                                       '    \
                                  ▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁
                        ┌────────────── ledger ──────────────┐
                        │                                   ▲│'
```

(`tmux capture-pane -p -N`, seed 11, step 165: a front from the west, half way over.)

Code: `app/desk_weather.cpp`, a desk feature (`app/desk_feature.h`). Test: `tests/resident/test_desk_weather.py`.

## Turn it on

It is off until someone asks: Tools > Desk things > Weather on/off, or a command. It moves in the corner of the
eye, a terminal at the end of a slow line pays for every drop, and films and tests compare the desk cell by cell,
so nobody should meet it unasked. When a front has passed and the last window is dry it turns itself off.

| `weather action=` | does |
|---|---|
| `rain`, `drizzle`, `snow` | falls on the whole desk until told otherwise |
| `front` | one front crosses and passes: `kind=rain\|drizzle\|snow` (rain), `from=west\|east` (west), `ms=` for the whole crossing (75000) |
| `own` | the desk makes its own weather: a front now, then a clear spell of one to four minutes, and so on |
| `clear` | the sky stops; what lies on the windows melts, drains and drips |
| `off` | all of it gone at once, the screen as it was |
| `toggle` | `own`, or `off`: the menu item |
| `step` | runs `n=` steps now |
| `state` (or none) | changes nothing |

With any of the kinds, `front` and `own`:

- `rate=1..200`: drops for 1000 columns in one step. Unset: drizzle 12, rain 30, snow 12.
- `wind=-1..1`: cells a drop is carried east for each row it falls. A front brings 0.4 of its own direction.
- `seed=`: the same seed, windows and steps give the same weather, drop for drop. Unset: the clock.
- `sound=0`: rain without its sound.
- `clock=0`: time stands still and only `action=step` moves it. One step is 80 ms.

Rain and drizzle are heard: a soft hiss and near drops in the desk's own mix (`app/sound/mixer.cpp`), as hard as it falls over
the whole desk, so a front swells and passes, a stepped film has it and `sound action=save` too. Snow is silent. `hear` calls
it `rain` (`of=rain`). From indoors: `sound muffle=0.7 ms=800`.

`get_weather` gives the same answer as `weather action=state` and only reads, so a resident in WITNESS may use it:

```
{"on":true,"says":"it is raining on tin roof, ledger, notebook; water lies on tin roof, ledger, notebook",
 "sky":"rain","own":false,"front":{"from":"west","x0":19,"x1":78,"passed":55,"ms_left":10800},
 "wind":0.40,"rate":30,"seed":11,"step":165,"step_ms":80,"clock":false,"drops":7,"water":80.7,
 "windows":[{"id":"w1","title":"notebook","falling_on":true,"water":37.8,"snow":0.0,"deepest":1.4,"trickles":3}, ...],
 "cells_sent":0,"show_us":0.0}
```

`x0`, `x1` are the desk columns the front covers. `falling_on` is true when something from the sky landed on that
window in the last 3 seconds. Water and snow are in eighths of a cell, added up over the title bar; `deepest` is
the deepest column, 7 at most. A window that is dry is not listed.

## What the water does

```
 sky ──▶ bare desk ──▶ a title bar: pools, levels out, drains over both corners
             │                                   │
             └─ a side of a frame (wind) ──▶ runs down outside it, hangs under the bottom edge ──▶ drips ──▶ below
```

- A drop that meets a window from above lands on its title bar. One that is already behind a window falls unseen
  and comes out underneath.
- The pool stands in the row above the title bar (`▁▂▃`). Where that row is not bare desk, the plain line of the
  title bar shows it instead (`≈`, snow `*`). Titles, buttons and scroll bars are never written on.
- Snow settles at half an eighth a flake and stays while it snows. Then it melts, faster in the rain, and the melt
  is water like any other.
- A window that is moved, or closed, drops its pool where it was. A window that is made wider or taller keeps it.

## Where it lives

The sky is in screen cells: the front crosses what the person sees, wherever the camera is. The water is on the
windows: a pan carries pools and falling drops along with the ground, and no pool falls.

It is drawn over the finished screen, as the desk mosh's screen layer is. `TWwdosApp::getEvent` puts the drops in
the screen buffer just before the base `getEvent` flushes it and takes them out just after, and `idle()` takes them
out before anything else (`ww::featuresScreenShow`, `ww::featuresScreenLift`). So `look_glance`, `look_changes`,
`look_study` and the socket's `screenshot` never meet a raindrop: ask `get_weather`. `desk_record` films it. The
mosh's shards are not wetted; water passes behind them. Its screen layer goes on first, so rain falls over it.

A mark goes on a cell only if the cell is bare desk that still holds the desk's own pattern and colours (or a
window's shadow on them), or a plain line of a frame. Menus, figures and speech over the desk stay dry.

Colours are 24-bit, from the cell under the mark: water is light grey (light cyan in the EGA theme), snow white,
both dark on a light desk.

## Cost

Only cells that changed since the last flush are handed to Turbo Vision: about 75 of 4800 for a step of rain on a
120x40 desk with three windows. `cells_sent` counts them and `show_us` is the mean time of one drawing. With the
weather off the layer does nothing.

## Limits

- The browser desktop compiles the same file; it has not been run there.
- A window without a frame pools in the row above it like any other, and shows nothing when that row is not bare.
- The weather is not saved: a desktop starts clear.
