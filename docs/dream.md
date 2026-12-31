# Dream colours

A colour mode where colour has come loose from the windows. `app/dream.cpp`.

- A desk you start for yourself starts in dream colours, a different dream each time. Turn it off once and it stays off; turn it on and it stays on (the file `DREAM` in `~/.wwdos` says `on` or `off`).
- A desk with a `WWDOS_HOME` of its own (tests, films, a tool's desk) and the browser desk start as before.
- On and off: Tools > Desk things > Dream colours on/off. Each time on is a different dream.
- From the socket: `set_theme_variant variant=dream`, or `dream action=on|off|toggle|another|state`.
- At launch: `WWDOS_THEME=dream` for the first dream, any other theme for none. It decides over `DREAM`.

## What it does

- Each window has a few flat pieces of colour with stepped edges. They belong to it and move with it, but lie a little away from it.
- Words, frames, the mouse and the menus stay where they are. Lines and words change ink where they cross from one piece to another, so they can be read.
- In a loud dream one mark covers the bare desk from edge to edge, and its ink changes with the paper under it. One window in three lets it in.
- Dots on the bare desk run on into the empty parts of windows. Never within three cells of something to read.
- Dialogs keep one grey piece, exactly their own size.
- Every 2.4 seconds some pieces move one cell.
- The menu bar's face has its eyes shut.
- Only the standard 16 colours.
- In the four sober dreams most pieces are grey, black, blue or brown. One slab and one small patch are bright.

## Settings

| word | what |
|---|---|
| `night=` | which colours: `pamp` `gake` `tripod` `ribs` `pudding` `wobble` `kettle` `orchard`, four sober ones: `clerk` `lagoon` `ledger` `office`, eight loud ones: `asleep` `limes` `shelves` `upside` `cards` `alert` `shift` `kiosk`, and `mine` |
| `loose=` | 0 keeps colour inside its window, 100 lets it go furthest; 70 at the start |
| `ground=` `pieces=` `bars=` | your own colours (`mine`), by number or name with commas: the bare desk (the first the most), the windows, thin frames. One named twice comes up twice as often |
| `marks=` | what covers the bare desk, `paper:ink:mark`: `14:5:■,7:1:○` is purple squares on yellow and blue rings on grey |
| `loud=` | how many pieces in a hundred take a colour from `bars` |
| `seed=` | another arrangement of the same colours |
| `drift=0` | holds the pieces still |

## Where it comes from

Screens dreamt by the small net (`docs/dream-desk/`). Which colours each night has, how much of each, and which inks go on which paper were counted from them.

The loud ones are after single dreams of 80 x 50: half of the screen bright, one ground under one mark, grey bars.

To get any dream's colours: `python3 tools/dream/palette.py measure OUT.json DREAM.npz` counts them and writes the `dream` command for them.
`palette.py match` puts that on an ordinary desk and says how near it comes. `palette.py engine` checks that `open_tui` shows a dream exactly.

## Good to know

- It is a layer over the finished screen (`DeskFeature::screenShow`). Residents, the socket and `window_text` read the desk without it. `desk_record` films it.
- Pictures, selections and buttons swap their colours one for one (`kSwap`). In Paint the colour you see is not the one that is saved.
- `ega_theme.cpp` does not know about it, because the film engine compiles that file.
- Test: `python3 tests/test_dream.py`.
