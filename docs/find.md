# Finding things

**F9**, some words, Enter. One box over everything on the desk: "the list with the snail", "moth yesterday", "tape
where it falls over", "how do I make it rain". Typing finds, Up and Down choose, Enter opens it and the box goes away,
Esc clears the words and then shuts it. With nothing typed it shows what was touched last.

    find text="the list with the snail" [limit=10 where=all|open]
    open_find text=
    tidy action=plan|do|back [days=60]

## What it knows (`app/finder.cpp`)

| kind | what |
|---|---|
| window | every open window: title, type and the words in it |
| app | the apps on the shelf, and what you put in them |
| tape | a tape's marks and commands, not its pictures |
| post | the newest 200 posts of the board |
| note, left | the residents' notes, the guestbook, the log, drawings left for somebody |
| desk, chat | saved desks in `workspaces/`, chats in `logs/` |
| file | `exports/`, and the folders in `WWDOS_FIND` (parted by `:`), `.txt` and `.md` |
| type, command | what the desk can open, and what it can do |

The private notebook is never read. Nothing leaves the desk.

A word for a kind ("app", "tape", "note", "post", "window") or a time ("yesterday", "last night", "Tuesday", "last
week") narrows it. Words are cut to their stem, a slip of a letter is forgiven, and the last word may be unfinished.
The order is BM25, with the title counting three times, raised by how new a thing is and how often it was opened.
How often is the only thing it writes down (`WWDOS_HOME/FIND/used.txt`).

`where=open` keeps to what anybody on the desk may read anyway: windows, the board, and what the desk can do. That is
all a visitor's token gets (`docs/agent-api.md`).

## Tidying

`tidy` puts apps, tapes and forks that nobody changed or opened for sixty days in `WWDOS_HOME/ARCHIVE`. It deletes
nothing. `plan`, the default, only says what it would do. What was put away is still found, a little lower down, and
goes back on its shelf when it is opened; `back` returns the last lot. It never runs by itself unless a night job does
it (`docs/night-shift.md`).

Tests: `tests/resident/test_find.py`.
