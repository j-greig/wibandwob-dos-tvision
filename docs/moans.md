# The desk keeps count of what got in the way

- `moan words= about=` says so: anybody at the desk, a resident or an agent with a `note` pass.
- `moans` lists them, the most frequent first.
- The desk adds two kinds of its own:
  - `refused`: the answer was an `err`. What the caller wrote is replaced by `*`.
  - `not a number`, for any command: a word where a number belongs (`move_window id=w1 x=left`). It counts as 0, and the answer says `x= is not a number`.
  - `not read`: a word it was given, never looked at and does not name in its description (`create_window type=cube wobble=9`, `wild days=30`). The caller hears of it at once: `"not_read":"wobble"` in the answer.
- Kept in `WWDOS_HOME/MOANS`, one a line: times, last seen, kind, about, words. At most 300; the rarest makes room.
- Values are never kept, so nothing somebody wrote in a text or a note is in it.

## Mending

- `python3 tools/moans.py` gathers every desk's file on this machine, and what was said in the screens kit and `tools/land.py`, most frequent first. `--md FILE` writes it down.
- Take the top one. Ask whether the command should do what was asked: `opne_land` is a slip, but forty tries at `window_close` mean it should be a name for `close_window`.
- Mend it, with a test, and take it off the list: `python3 tools/moans.py --mended "WORDS"`.

- `--how "what to type now"` goes with `--mended`; `python3 tools/moans.py --news` lists what was mended and how, so whoever moaned can try the same line again.
- No desk at hand: `python3 tools/moans.py --say "what I did, what I expected, what I got" --about COMMAND`.
- To tell the makers too, add `--send private` (or `public`): `docs/moan-box.md`. A moan does not leave the machine without it.
- Making things to find moans: `docs/stretch.md`.

## A film made elsewhere asks for something

- `python3 tools/moans.py --ask "words along a path in 3D" --about land --by-hand "a small engine" --where PATH`, or `moans.ask(...)` from Python. No desk needed. It lands in the same list, as `asked`.
- It is also sent to the moan box (`docs/moan-box.md`), where only the makers read it: the words, `--about` and `--by-hand`, never `--where`. The same words go once from one machine. `--here` (`here=True`) sends nothing.
- The box does not answer: the film goes on, and the request stays in the list.
- Take one that more than one film asks for, build it into the desk with a test, and say `--mended "WORDS" --how "..."`.
- This repository is public. `--in-public "WORDS"` prints how a request would read to everybody: never `--where`, and it refuses paths, file names, repositories, addresses and code. It sends nothing.

## For somebody who writes a command

- Read words through `Params` (`app/command_params.h`), or name them in the command's description. A word that is in neither counts as not read.
- `tests/resident/test_moans.py`.
