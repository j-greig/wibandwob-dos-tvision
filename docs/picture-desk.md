# Pictures made of windows

How to make a desk look like a picture, or open many windows at once. For a dream, a portrait, or any screen of cells.

## A picture becomes a desk

    python3 tools/picture_desk.py face.npz --desk NAME          on a running desk; closes what was open (--keep: it does not)
    python3 tools/picture_desk.py face.npz --png face.png       on a desk of its own, and a 2x picture of it
    python3 tools/picture_desk.py face.npz -o face.json         only the list of windows

- FILE is a dream's `.npz` (`ch`, `ink`, `paper`) or a file of cells (`desk_frame` writes one).
- It answers how many windows it made and how much of the picture is the same. About a second for 80 x 50.
- As it comes, the picture is exact: windows without frames, a colour for each cell. 39 windows for a dreamt portrait.
- `--plain`: one ink and one paper a window, as Turbo Vision's own windows have. About 90% of the cells.
- `--frames`: the larger windows get frames and titles. A frame covers what was under it, so less is the same.
- `--most N` windows (48), `--shadow desk` for shadows on the bare desktop only.
- The desk must be as large as the picture: `tools/rexdesk.py up NAME --cols 80 --rows 50`. It hides the menu bar, the status line and the kaomoji.
- Another fitter can be used: anything that writes the list below.

## Many windows with one command

`open_windows list=JSON`, or `path=FILE`. The back window comes first.

    {"desk": {"char": " ", "fg": 7, "bg": 0}, "shadow": "desk",
     "windows": [{"text": ["row", "row"], "x": 1, "y": 2, "w": 20, "h": 8, "colour": "blue", "ink": 15, "title": "Eye"},
                 {"type": "text_editor", "x": 30, "y": 2, "w": 30, "h": 10}]}

- A bare list of windows works too. `x=` and `y=` on the command move them all.
- An item is a page (below), or has a `type` and the words of `create_window`. Any item may have `lines`, `frame_ink`, `title_ink`, `icons`
  (see `window_frame`) and `shadow` (0, 1, desk).
- It answers the ids in order, and `trouble` with the number of each item that was refused or had a word nobody read. The rest open all the same.
- Nobody with a pass may use it, because a list can open any window.
- For other commands in one message: `batch lines=`, at most 200.

## A page: text in the command, no file

`open_page text= [x= y= w= h= title= colour= ink=]`, or `create_window type=page`. `page_set id= text=` changes it.

- As big as its text when no size is given. 3 by 3 is the least, or 1 by 1 with `bare=1` (no frame; drag it by any cell).
- `inks=` and `papers=`: a colour for each cell, rows of hex digits 0 to f, `.` for the window's own.
- **Half-tone paper:** `with=pink shade=light|medium|dark` mixes a second colour into every blank cell. `window_colour id= with= shade=` does it
  later, `shade=off` ends it. Only pages can.
- `save_workspace` keeps pages with all of this.

## Shadows

- `window_shadow id= on=0|1|desk`. `id=all` is every window, and those that open later.
- `on=desk`: it falls on the bare desktop and never on another window, so it cuts no line through a face.
- `chrome_set part=front show=0`: the front window's frame looks like the others'.

Test: `python3 tests/page/test_pages.py`, about a second.
