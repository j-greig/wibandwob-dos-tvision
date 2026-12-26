# String between two windows (unfinished)

Paused by James on 26 Dec 2026. Not on main.

- Idea: `string_tie from=w1 to=w2` ties two windows. The string sags when slack, hauls the other window when tight, sounds when plucked, and carries what is typed in one text editor to the other only while it is tight. Commands: top of `app/desk_string.cpp`.
- State: it compiles with gcc. In the first try (two text editors, `string_tie`, then `desk_step`) the desk stopped answering after the tie. Cause not looked for.
- Also here: `sprites::layerOn(name, draw)` and `layerOff(name)`, so several features can draw over the desk at once (`wild.cpp` and `pour.cpp` use it). Not tested.
- TODO: find the hang, tests, the five line heights (U+23BA to U+23BD) in `tools/cells_paint.py`, clang check.
- Piece planned: a tin can telephone. Wib and Wob hear each other only while they pull apart, until Scramble sits on the slack string and makes it tight.
