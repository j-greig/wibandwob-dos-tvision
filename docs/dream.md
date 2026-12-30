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
- Dots on the bare desk run on into the empty parts of windows. Never within three cells of something to read.
- Dialogs keep one grey piece, exactly their own size.
- Every 2.4 seconds some pieces move one cell.
- The menu bar's face has its eyes shut.
- Only the standard 16 colours.
- In the four sober dreams most pieces are grey, black, blue or brown. One slab and one small patch are bright.

## Settings

| word | what |
|---|---|
| `night=` | which colours: `pamp` `gake` `tripod` `ribs` `pudding` `wobble` `kettle` `orchard`, and four sober ones: `clerk` `lagoon` `ledger` `office` |
| `loose=` | 0 keeps colour inside its window, 100 lets it go furthest; 70 at the start |
| `seed=` | another arrangement of the same colours |
| `drift=0` | holds the pieces still |

## Where it comes from

Screens dreamt by the small net (`docs/dream-desk/`). Which colours each night has, how much of each, and which inks go on which paper were counted from them.

## Good to know

- It is a layer over the finished screen (`DeskFeature::screenShow`). Residents, the socket and `window_text` read the desk without it. `desk_record` films it.
- Pictures, selections and buttons swap their colours one for one (`kSwap`). In Paint the colour you see is not the one that is saved.
- `ega_theme.cpp` does not know about it, because the film engine compiles that file.
- Test: `python3 tests/test_dream.py`.
