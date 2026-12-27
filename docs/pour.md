# One text through several windows

Words that have no room in one window go on in the next. Make a window wider, taller, or close it, and every word after it moves.

| command | what |
|---|---|
| `open_pour text=".." stream=letter x=2 y=1 w=30 h=8` | a window with a text; `title=` names it. With a stream that exists it joins that text as one more window |
| `open_pour stream=letter n=0.5` | its place in the order: before window 1. Without `n=` it goes last |
| `pour_more stream=letter` | the next window, beside the last one; `x= y= w= h= title=` |
| `pour_edit stream=letter find="not " put=""` | changes the first place where the words stand |
| `pour_state` | each text: its words, how many have no room (`over`), how many are on their way (`moving`), and what each window says |

- `open_pour big=1`: letters 5 cells high, to be read from across a room. `big=2`: 10 cells high, about 7 wide with the gap, which a phone can read in a film of 80 x 50: ten or eleven letters in a line. Each letter is as wide as it is, with a gap after it. When such a text is edited, the words after it glide to their new places.
- `pour_edit` answers with the desk cell where the change begins (`ok x=19 y=3`), so a script can show what was taken out.
- `id=w3` can stand for `stream=`. With one text open, neither is needed.
- On the bottom frame `►` means that the text goes on: a click selects that window. `+4` means that four words have no room: a click opens a window for them. `tail=big` writes that number as large as the words, at the end of the last line, which makes room for it (`tail_ink=red`); `tail=off` leaves it out.
- Typing works in any of the windows. The cursor goes on into the next one.
- Closing a window hands its words to the others. Closing the last one ends the text.
- Words fly for 340 ms on the desk's clock (`docs/desk-clock.md`), also when a text first opens: on a stopped clock, `desk_step` before looking. `glide` on a size makes the text flow while the window changes.
- While another feature draws over the desk (the wild), words are in their places at once.
- A workspace keeps the text and the order of its windows.
- Menu: Tools > Desk things > Pour text.

## Limits

- Big letters are `!` to `~`; any other character stays small.
- 20,000 characters. Only characters one cell wide; others are left out.
- A word wider than its window is cut.

Test: `tests/resident/test_pour.py`.
