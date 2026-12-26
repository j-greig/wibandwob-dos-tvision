# Came back, desk undo, layout check

Three things Wib & Wob asked for: to know that someone came back and what moved meanwhile, to put the windows back
where they were one step ago, and to be told what is wrong with a layout. All three are for people and residents
alike. No existing sense, log or memory changes; these only read them.

Code: `app/came_back.cpp`, `app/desk_undo.cpp`, `app/layout_check.cpp`, and what they share, `app/desk_arrange.cpp`.
They join the app through `app/desk_feature.h`. Test: `tests/resident/test_desk_senses2.py`.

| command | does | the person's way |
|---|---|---|
| `came_back [action=show]` | is the person here, how long was the desk alone, what changed | Tools > Desk things > While you were away |
| `desk_undo [by=] [action=state]` | the windows go back one step | Alt-Z, or the same menu |
| `desk_redo [by=]` | and forward again | Alt-Y, or the same menu |
| `layout_check [kind=] [limit=] [fix=1] [action=show]` | overlaps, cut text, empty windows, free places | the same menu |
| `look_back`, `look_steps`, `look_layout` | the same answers, only looking | |

The `look_` names log no act and are open to a resident in WITNESS. The others are acts: logged with their author and
held by the Laws of Jam (`docs/resident-room.md`), as `move_window` is. A resident that polls should poll a `look_` name.

## Someone came back

The person is seen by their own key, click, wheel or mouse at the console. A caller on the socket is never the person.
When they are seen after `WWDOS_AWAY_MS` (default 120000, two minutes) or more without a sign, that is one return.

    cmd:look_back

    {"here":true,"last_seen":"2026-12-25 03:10:22","idle_ms":340,"away_after_ms":120000,"since":[],
     "latest":{"left":"2026-12-25 02:58:01","back":"2026-12-25 03:10:20","away_s":739,"closed_s":0,"how":"a key",
       "text":"away 12 min, 2026-12-25 02:58:01 to 2026-12-25 03:10:20; back with a key",
       "changes":["wob moved w2 \"Moves\" from 40,1 to 44,9","wib opened w4 \"Opens\" (text_editor)",
                  "wob closed w3 \"Closes\"","wib opened w5 \"Brief\" and closed it again","wob: 3 other acts (send_text)"]},
     "earlier":[...],
     "text":["The person is here: a key 0 s ago.","Latest return: away 12 min, ...","  wob moved w2 ..."]}

- `text` is the whole answer in a few lines; read that first.
- `since`, while nobody is there: what has changed so far.
- Changes compare the windows as they were left with the windows now, in world cells, so a pan is not a move and a window
  moved ten times is one line. Authors come from the act log. At most 12 lines, then a count.
- `earlier`: the returns before the latest, newest first. The last 20 are kept in `WWDOS_HOME/CAMEBACK.TXT`.
- Across a restart the residents' `ACTS.TXT` says when the person was last here and when the desk closed. `closed_s` is the
  part of the absence the desk was not running; what residents did between the person leaving and the close comes first
  in `changes`, then how many windows the start brought back.
- Every return is pushed to `subscribe_events` as `came_back`, with `latest` as its payload.

## Desk undo

A step is one settled change by one author: a drag (however long, filed when it is let go), a `tile`, a `batch`, a zoom, a
glide. An author's changes to the same windows less than half a second apart are one step, and so is a walk through the
stack. Kept: place, size, zoom and front-to-back order, for the last 64 steps, in memory.

    cmd:desk_undo actor=wib source=resident

    {"undone":"moved w1 \"Notes\" from 2,1 to 9,4","step":7,"by":"person","restored":["w1"],"restacked":false,
     "not_restored":[],"closed_since":[{"window":"w3","title":"Draft","reason":"closed by wob; a closed window cannot be reopened"}],
     "out_of_view":[],"passed_over":[],"undo_left":6,"redo_left":1}

- There is one history for the desk, so undo takes back the newest step, whoever made it, and says whose it was. `by=wib`
  takes it back only when it is wib's. (`resident_undo` is the other one: a resident's own last change, text included.)
- Opening and closing are not steps. A closed window cannot be reopened: `not_restored` names the ones that were part of
  the step, `closed_since` the others closed after it. A step whose windows are all gone is passed over and named.
- A pan is not a step. Places are kept in world cells, so undo after a pan puts a window back where it stood in the world;
  `out_of_view` names the ones the camera does not show.
- Mosh shards, sprites, dialogs, the boot screen and the dream are not arrangement. Undo waits while the mosh runs or a
  dialog or menu is open, and says so.
- In a terminal window Alt-Z and Alt-Y go to its program; use the menu.
- An undo by a resident is a change of theirs, so `resident_undo` after it would undo the undo.

## Layout check

    cmd:look_layout

    {"clean":false,"windows":2,"problems":1,"desk":{"w":160,"h":48,"pan_x":0,"pan_y":0},"counts":{"free":3,"overlap":1},
     "findings":[{"kind":"overlap","windows":["w5","w4"],"cells":144,"on_top":"w5","hidden_pct":47,"hidden_text":24,
       "text":"w5 \"Top\" lies over w4 \"Low\": 144 cells, 47% of its inside, 24 characters hidden",
       "fix":"move_window id=w4 x=10 y=12"}, ...],"shown":4}

An `overlap` and a `sprite_on_window` also have `hidden_words`: what is written in the lower window and cannot be read now.
For a film, `tools/film.py check` lists them with the time.

| kind | what | numbers |
|---|---|---|
| `off_desk` | part or all of a window is outside the view | `cells_off`, `pct_off` |
| `zoomed` | a zoomed window hides the rest | `covers` |
| `overlap` | two windows share cells; `windows` is top, then lower | `cells`, `on_top`, `hidden_pct`, `hidden_text` |
| `sprite_on_window` | an unbound figure stands on a window | `sprite`, `cells`, `hidden_text` |
| `sprite_cut` | a figure bound to a window runs past its frame (Scramble lying on her window is not counted) | `sprite`, `cells` |
| `title_cut` | the title is longer than the frame shows | `title`, `room` |
| `content_cut` | content past the edge with no scroll bar to reach it | `cut_right`, `cut_below` |
| `empty` | a window with nothing in it | |
| `mosh` | the desk mosh is on | |
| `free` | up to three of the largest free places (not a problem) | `x`, `y`, `w`, `h` |

- `fix` is a command line to send as it stands, or empty when there is no good one. The moves are planned together on a
  copy of the desk, so taking all of them makes no new overlap. The smaller window of a pair moves, the focused one only
  when nothing else can; with no room at all the fix is `tile`. An empty window's owner is told how to close it; nobody else is.
- Coordinates are desk cells, as `move_window` takes them. With the camera away from home a window out of view gets
  `pan_home` or `pan_to`: the camera moves, not the window.
- `fix=1` makes the window moves (never a close, a resize for text, or a sprite) as one step by the caller; `desk_undo` takes it back.

## Limits

- Text is called cut only on evidence: a view that knows its own size (drawings, scrollers), or a line of the model that
  runs into the edge and does not go on below. Terminals are skipped; their programs draw to the size they get.
- A picture that a sprite, not a window, draws (link lines, say) is judged by its rectangle.
- A window that moves on its own (a timer) is a step by `app`.
- The person at another seat (the room chat) is a guest, and does not count as coming back.
