# Yarn between windows

Tie a string from one window to another and what you write in the first goes along it, word by word, into the second. The string is a real one. It hangs, it swings, it has a length, and pulled tight it pulls the window at its other end.

A tight string carries. On a slack one the words slide to the lowest place and hang there until the slack is gone, so where the windows stand is the switch: push two together and they stop talking, pull them apart and what was hanging goes through.

## With the mouse

- Tools > Desk things > **Tie a string from here**: a loose end hangs from the pointer. Click the window it goes to; Esc or the bare desk lets it go.
- On a string: a click plucks it (long is low, slack is dull), the wheel lets it out or takes it in, the right button cuts it, a double click goes along it to the window at its far end.
- **Follow the string** in the same menu goes from the window in front to the next one, however far away on the desk (`docs/pan-mode.md`), and from the last one back.

## The back of the desk

**Alt-O** (Tools > Desk things > Turn the desk round) turns every window round in its place, from the left to the right. On its back a window shows what is written on its front the wrong way round, a strip of tape with its name in the colour of its front, and its sockets: what comes in on the left, what goes out on the right, and a free one under each. The keys still go to the front window, so you can type and watch it leave from behind.

- Drag from a free `out` socket to another back: a new string. Drag a plug out of an `in` socket and drop it on another back: the same string, with its knots, goes there now. Drop it on nothing: it is gone.
- A back can be taken anywhere to move it. A string still plucks, reels, cuts and follows as it does in front.
- Wib and Wob live here: `desk_back walk=wib`, `wob`, `both` or `off`. They go along the strings from window to window, and a string sinks under them. `pace=6` is a slow walk (13 columns a second is theirs).
- `desk_back on=1|0`, `now=1` for no turning, `desk_back_state`.

## Machines

A TR-808, a TB-303, an MS-20, a tracker or a synth puts what it plays on its strings as it plays it: a drum by its two letters (`bd`), a note as `C-3`. They go three times as fast as words, and the string jumps with each. Knots sort them: `only:bd`. A synth, a TB-303 or an MS-20 plays the notes that arrive, with its own sound, so a tracker on a string plays a second voice, later by the length of the string. A slack string holds twelve; what is played after that is let go.

A string can also turn a knob. `yarn from=w1 to=w2 turn=cutoff` on a string with a TB-303 or an MS-20 at one end: tight is 100, 24 columns of slack or more is 0. Pull the windows apart and the filter opens; cut the string and the knob stays where it was. A saved desk keeps it.

`tools/backs/films.py acid|bleep|chill OUT.mp4` films three desks of 80 x 50 to three kinds of late eighties UK music. The desk plays the notes, and `tools/backs/sound.py` gives them richer voices: a machine is silent until it has a string, and in the first one the slack of a string is the filter.

## Commands

| command | what |
|---|---|
| `yarn from=w1 to=w2` | ties one; `id=y1` changes one. The arguments below go with either |
| `slack=0`, `len=40`, `by=-5`, `reel=1` | its slack or its length in columns, shorter by 5, or always as long as it needs to be |
| `knots=shout,only:moon` | what the words pass on the way: `shout` `quiet` `backwards` `long` (only words over four letters) `first` (only the first word) `only:<words>` `not:<words>` (whole lines). Six at most. What does not get past falls off |
| `do="window_title id=w5 title={words}"` | runs a command with the line instead of writing it |
| `turn=cutoff` | how tight it is turns this knob of the TB-303 or MS-20 at either end |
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
| TR-808, TB-303, MS-20, tracker, synth | each beat or note as it is played | synth, TB-303 and MS-20 play notes; the other two wear the line as their title |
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

`app/desk_back.cpp` is one view over the whole desk, under menus and dialogs. The windows go on behind it, and their buffers are what it shows. Other code that wants the strings or the sockets: `app/yarn.h`, `app/desk_back.h`.

Tests: `tests/resident/test_yarn.py [part ...]` (about 25 s), `tests/resident/test_desk_back.py [part ...]` (about 20 s).
