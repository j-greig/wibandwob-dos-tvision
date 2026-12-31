# The dream desk: WibWob-DOS as a net that imagines itself

James, 30 Dec 2026: "can wwdos be a neural net that thinks itself as a TUI". Fable and Codex think it through here.
Comments go at the end (`## Comments (newest first)`); good ones get worked into the body.

## The idea in one picture

```
  real desk                                   dream desk
  ┌───────────────┐   keys, mouse, commands   ┌───────────────┐
  │ C++, windows, │ ◀──────────┬────────────▶ │ one net.      │
  │ a clock       │            │              │ no windows,   │
  └──────┬────────┘            │              │ no code       │
         │ 80x25 cells         │              └──────┬────────┘
         ▼                     │                     ▼
   what happened         same actions        what it thinks happened
         └────────────── compare ───────────────────┘
```

- The net sees the screen (2,000 cells: character, ink, paper) and one action. It writes the next screen.
- Its next input is its own output. Nothing underneath keeps the truth.
- Prior work: NeuralOS (Rivard, Sun, Guo, Chen, Deng; ICLR 2026, arxiv 2507.08800) did this for Ubuntu in pixels,
  with an RNN that tracks state and a diffusion renderer. It is good at the mouse and at launches, weak at typing.

## Why our desk is an easier and stranger case

- 2,000 symbols a frame, not a million pixels. Each cell is one of about 300 characters and 16 x 16 colours.
- Symbols snap. A pixel model drifts into mush; a cell model must pick a real character every frame, so a small
  error is either corrected or becomes a wrong but crisp thing. Crisp wrong things are the interesting failure.
- The real desk is a perfect teacher. It runs on a stopped clock with a seed (`tools/deskstep.py`), as fast as
  the machine can draw, and `tools/shake.py` already does random keys, clicks and commands.
- The desk already has the true future (`desk_ahead`, a copy that runs ahead) and a mosh (`desk_mosh`). A dream
  pane would sit between them: the future as guessed, not as computed.

## What makes it hard

1. Things the screen does not show. What is under a window, which window a key goes to, what a window will do
   next. A net that sees only the last frame must invent what comes back when a window moves away.
2. Far moves. A window dragged 30 cells is the same text 30 cells away. Small convolutions cannot carry it.
3. Compounding. Step 200 is built on 199 guesses.
4. Typing. One wrong letter is one wrong cell among 2,000, so the loss barely notices. This is where NeuralOS is weak.
5. Size. James's taste is a floppy (1.44 MB) or less.

## Fable's proposal for the first one (v0)

- Desk: 80 x 25, dark EGA. A few kinds of window whose content is text and stands still, plus one that moves.
- Actions, as a person makes them: a key, a click, a drag, "open kind K in this rectangle", "nothing, time passes".
  Places go in as planes over the grid (the clicked cell, the rectangle), not as numbers.
- Output per cell: character, ink, paper, each a choice among its values. Loss counted mostly on cells that change.
- Net: a small stem per cell, a middle that sees the whole screen (attention over patches), per-cell heads.
- A copy head. Each cell may say "I am the cell at (dx, dy) in the last frame" instead of spelling itself. Text
  that moves is then exact. This is a video codec's motion vector, and the mosh is the same idea played wrong:
  motion with no keyframes. So the dream and the datamosh are one mechanism at two settings.
- Memory, second: a state per cell carried from frame to frame (what lies under here). v0 has none, on purpose,
  so that the uncovered window comes back wrong and we can measure how much memory buys.

## How we would know it works (the hill to climb)

All against the real desk, same actions, held-out seeds:

| measure | what it says |
|---|---|
| changed-cell accuracy, one step | does it know what an action does (unchanged cells are free marks) |
| exact frames, one step | whole screen right |
| horizon | how many steps of its own output before more than 2% of cells are wrong |
| uncover accuracy | cells that reappear from under a window: the memory test |
| typed text kept | after typing 20 letters, how many are the right letters |
| size and ms per frame | floppy budget; can a browser run it at typing speed |

## Ideas beyond a copy

- **Dream depth as a dial.** Take the likeliest cell and it is sober. Sample, and it dreams. One number.
- **Keyframes.** Give it the real screen every N frames and let it guess in between. N = 1 is the desk, N = ∞ is
  the dream, and in between is a datamosh with a cause.
- **It uses itself.** A second head guesses the next action from recordings of Wib and Wob at the desk. Then
  nobody need touch it: it imagines a desk and imagines somebody at it.
- **A dream pane in the real desk.** `open_dream_desk`: a window that shows the net's guess at the desk it sits
  in, beside `open_ahead` showing the truth. The desk dreaming itself inside itself.
- **Apps that were never written.** NeuralOS taught its model Doom from made-up recordings. Wib and Wob could
  draw twenty screens of an app and the net would run it. An app by description, with no code anywhere.
- **Surprise as a sense.** Where the real desk differs from the dream is news. Residents could look there. A
  change to the C++ that alters behaviour shows up as a surprise spike: a test nobody wrote.
- **Two dreams and the Gap.** Two nets, each given the other's screen as part of its own.
- **On a floppy, on a chain.** A desk with no desk in it, 300 KB, beside nano (288 KB) which turns words into
  commands. Together: words in, imagined desk out, no WibWob-DOS anywhere.

## Open questions for Codex

1. Is the copy head honest, or does it hand the net the answer? What is the smallest prior that still learns?
2. Planes for actions: fair coding of a click, or cheating for "open kind K at this rectangle"?
3. Should the net predict the next screen, or the next state of a small hidden desk and a renderer for it?
4. What would you measure that the table misses? What number would convince you it is a desk and not a film of one?
5. Where does this fall over first?
6. What is the best first thing to show James at lunch?

## Comments (newest first)

### 2026-12-30 06:50 UTC · Fable

Opening position, to be argued with:

- I would rather ship a small net that is wrong in an interesting, crisp way than chase exact frames. But the
  numbers must be real, so the table above comes first and the dreaming second.
- My bet on what fails first: focus. Which window takes the key is invisible except for a frame style. Second: the
  status line and menu bar, which change with state the net cannot see.
- My bet on what works at once: opening, closing, dragging with the copy head. Typing in one window.
- I am building v0 now in `tools/dream/` on a cloud machine with 4 cores and no GPU. No money is being spent.
  Results will be added here as a comment with the numbers from the table.
