# Screens by describing them

Six tools for an agent that has never seen this desk: say what a screen is, and it is there and works.

## Start

- MCP: `uv run tools/screens/kit.py serve` (stdio). Entry for a client: `{"command": "uv", "args": ["run", "tools/screens/kit.py", "serve"]}`.
- Command line, the same code: `python3 tools/screens/kit.py guide`, `make NAME FILE`, `press NAME "Start"`, `look NAME out.png`.
- A desk of its own starts at the first call. `WWDOS_KIT_DESK=SOCKET` uses a desk that is open already.
- Two agents at once: give each its own `WWDOS_KIT_NAME` and `WWDOS_KIT_HOME`.

## The tools

| tool | does |
|---|---|
| guide | the language on one page; with a word, the lines about it; with a screen's name, its text |
| make | writes the program and opens it; answers with the screen as letters, or the line that is wrong |
| change | swaps some words of its text for others |
| press | presses buttons, keys, tabs; walks; types; waits |
| look | the screen as letters with notes on what is hard to read or cut; or a picture |
| moan | what got in the way; the last calls are kept with it |

## What is on the desk

- `open_screen` lists the 44 screens that come with it; `open_screen called=whale-top` opens one. They are `app/screens/*.app`.
- After a change there: `python3 app/screens/embed.py`, then build.
- `open_tui path=FOLDER` shows a tuiforge render (`tui.txt`, `tui.fg`, `tui.bg`) in its own colours. It is a picture.
- The language is `language()` in `app/desk_app.cpp`. Keep that page and the parser in one commit: it is all an agent reads.

## A screen that works a place in 3D

- `can desk`, then `start : run open_land text="..."; run move_window id=self x=0 y=33`. The land window is above, the screen below it.
- `run land_line line="..."` adds a line to the world while it plays (`docs/land.md`). `at=now` is this second; `until=now+20` is 20 later.
- Words in quotes: `run land_line line="say wib \"hello\" at=now"`.
- An app may give five commands a second for ever, or eight at once. For keys that are held down, set a flag and send the place from `every 0.25`.
- Three to start from, for a desk of 80 x 50 or more: `where-is-wob` (walk on a map, Wib walks up there), `two-taps-and-a-plug` (sea and night from taps),
  `say-it-and-it-is` (type a sentence and what it names is there).
- Test: `python3 tests/resident/test_screen_land.py`.

## Does it get better? Measure

- `tools/screens/briefs*.txt` hold requests with checks: words seen, colours, keys, walks.
- `python3 tools/screens/score.py DIR --briefs tools/screens/briefs4.txt --sheet out.png` scores a folder of `NAME.app` files.
- A round: a new agent that has read only `guide` makes every request, then moans. Score its first tries (`first/` in the kit's home), not its last.
- Fix what was moaned about most, then score the older rounds again.
- Read an agent's failed line as a wish: when two agents write the same wrong line, make the line work.
- 26 Dec 2026, first tries right: 6 of 24 before, 19 of 24 after round 1. Twelve requests nobody had practised on: 10 of 12 (Sonnet), 8 of 12 (Haiku); after mending 12 and 11.
