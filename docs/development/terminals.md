# Terminals: Rex, Ghostty, tmux

The desk runs in three terminals. James watches it in Rex on the MacBook Air and in Ghostty on the work iMac;
tests run it headless in tmux. The same app output shows different colours in each.

## Colours

- A colour sent as an index (0-15) is drawn from the terminal's theme. Rex's light theme draws colour 15 as
  grey `#8c959f`; Ghostty's default draws it white. Never rely on an index being a given colour.
- A colour sent as 24-bit RGB is drawn as sent, in every terminal.
- Figures (`app/desk_sprites.cpp`) use `fg=auto`: 24-bit black or white, chosen from the cell under them.
- The cell under a figure on the desk shade is a mix of two indexed colours. The app asks the terminal for its
  16 colours at start (OSC 4, `sprites::readTermPalette`), so the mix matches. `sprite_state` reports
  `"palette":"terminal"` when that worked and `"ega"` when it did not (then a figure on the bare desk shows a box).
- New drawing code: send 24-bit colours, or take the colour of the cell under it. Use an index only where the
  theme's colour is wanted.

## Start, check, look

```
python3 tools/desk_term.py up [--term rex|ghostty]    one pan desk, old ones stopped first
python3 tools/desk_term.py play <file.story>
python3 tools/desk_term.py check                      exit 1 on a fault; places a test cell on the bare desk and reads its colour
python3 tools/desk_term.py look                       check, then /tmp/wwdos_look.png (the WWDOS window only) and /tmp/wwdos_look.txt
```

Run `look` after every `up` and after any change to colour or sprite code, and read the PNGs before reporting.
`check` reads what the app sent (Rex only); the PNG shows what the terminal drew. In Rex a pane reports 80x24
until its tab is on screen.

One desk at a time: two desks share `/tmp/wibwob_pan.sock`, and the one a person sees may not be the one that
answers. Stop with `desk_term.py down`, which ends the restart loops (`pan_wall/desk.sh`) before the apps.

Rex control: the rex skill (`rex skill show`). Ghostty: `ghostty-applescript.md`.
