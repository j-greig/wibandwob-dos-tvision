# Yarn between windows

Tie a string from one window to another and what you write in the first goes along it, word by word, into the second. The string is a real one. It hangs, it swings, it has a length, and pulled tight it pulls the window at its other end.

A tight string carries. On a slack one the words slide to the lowest place and hang there until the slack is gone, so where the windows stand is the switch: push two together and they stop talking, pull them apart and what was hanging goes through.

## With the mouse

- Tools > Desk things > **Tie a string from here**: a loose end hangs from the pointer. Click the window it goes to; Esc or the bare desk lets it go.
- On a string: a click plucks it (long is low, slack is dull), the wheel lets it out or takes it in, the right button cuts it, a double click goes along it to the window at its far end.
- **Follow the string** in the same menu goes from the window in front to the next one, however far away on the desk (`docs/pan-mode.md`), and from the last one back.

## Commands

| command | what |
|---|---|
| `yarn from=w1 to=w2` | ties one; `id=y1` changes one. The arguments below go with either |
| `slack=0`, `len=40`, `by=-5`, `reel=1` | its slack or its length in columns, shorter by 5, or always as long as it needs to be |
| `knots=shout,only:moon` | what the words pass on the way: `shout` `quiet` `backwards` `long` (only words over four letters) `first` (only the first word) `only:<words>` `not:<words>` (whole lines). Six at most. What does not get past falls off |
| `do="window_title id=w5 title={words}"` | runs a command with the line instead of writing it |
| `run=1` | into a terminal: presses Enter after each line |
| `all=1` | sends what is in the window already |
| `yarn_send id=y1 text=".."` | puts words on by hand |
| `yarn_follow id=y1`, `yarn_pluck id=y1`, `yarn_cut id=y1` or `all=1` | |
| `yarn_state` | each string: slack, whether it `carries`, the words on it, waiting and carried |

## What each window says and takes

| window | sends | takes |
|---|---|---|
| text editor, poured text | each line once Enter is pressed; a line changed later, when it has been still for 0.6 s | a new line at the end |
| terminal | each line that is printed | types the words; Enter only with `run=1` |
| FIGlet | its text when it changes | the line, in big letters |
| Wib&Wob, Scramble | each message | the line as a question |
| a window with no words of its own | nothing | wears the line as its title |

- A line that arrives goes on through the strings that leave that window, never back to one it has been in, so a ring of windows is safe.
- A window that is dragged further than its string is long brings the other along. Tile and cascade tie the strings again.
- A saved desk keeps its strings, but not `do=` and `run=`: a file from somebody else must not run anything.
- No pass allows `yarn` (`docs/agent-api.md`): it can reach a terminal and a model.

## Limits

- A terminal is read off its screen: output that scrolls by faster than ten screens a second loses lines, and a full-screen program sends its whole picture whenever it changes.
- A line ends with Enter. `send_text` drops a newline at the end of its text, so a script sends the next character with it, or uses `yarn_send`.
- 4000 words wait at one end; lines after that are let go and counted in `lost`.
- The string is drawn on the desk behind every window.

## How it works

`app/yarn.cpp`: 28 nodes in world cells, a row counting for two columns, moved in steps of a 60th of a second on the desk's clock. It draws through `TWibWobBackground::over`, which runs after whatever painted the floor, so strings lie over the sun or downstairs and show through glass. `DeskFeature::keepDesk` and `openDesk` keep what a saved desk has besides windows.

Test: `tests/resident/test_yarn.py [part ...]` (about 25 s).
