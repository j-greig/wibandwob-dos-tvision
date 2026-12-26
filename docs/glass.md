# Windows made of glass

A pane of glass is a window that shows the desk behind it, changed by its colour. Panes can lie over each other, and each one changes what the one behind lets through.

| command | what |
|---|---|
| `open_glass colour=14 hide=4 x= y= w= h= title=` | a pane; every argument may be left out |
| `glass id=w3 colour=11` | change a pane; without `id` the front one. With nothing to change it only says what the pane is |
| `colour=0-15` | the papers behind it keep only the bits that this colour has too. White behind yellow (14) is yellow; behind yellow and light cyan (11) it is light green (10). 15 or `clear` changes nothing |
| `hide=4,12` | inks that do not come through: those characters are gone, their paper stays. `hide=` is none |
| `keep=0` | only these inks come through |
| `ink=0-15`, `ink=own` | the colour of every ink that does |
| `flip=x`, `y`, `xy` | a mirror; brackets, slashes, frames and b d p q are turned too, so "feed" reads "beef". `flip=` is none |

- Menu: Tools > Desk things > A pane of glass. With the pane in front: `c` next colour, `h` next hidden ink, `f` next mirror.
- Colours are the 16 EGA numbers. A 24-bit colour counts as the nearest of them.
- Everything behind goes on moving, pictures and terminals included. The pane has no shadow of its own (`window_shadow id= on=1`).
- Workspaces and tapes keep a pane as it is.

## What it does not do

- Clicks and keys stop at the pane.
- Sprites, weather and other layers are over the whole screen, so they are not behind it.
- A pane changes only the colour of papers. Inks keep theirs, so a second pane can still find them.

## How it works

`glass::look()` (`app/glass.cpp`) runs before each flush and before a frame is filmed. Each window keeps a buffer that is right even where it is covered. `look()` puts the panes and everything in front of them aside, has the desktop draw into its own buffer with the screen held back, and copies what each pane covers, the back one first. Windows flagged aside have not moved: code that watches windows from the floor's `draw()` asks `glass::looking()`. With no pane open it returns at once.

Test: `tests/resident/test_glass.py` (about 3 s).
