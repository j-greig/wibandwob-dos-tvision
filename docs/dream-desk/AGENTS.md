# Dream desk: carry on from here

For any agent picking this up (Codex, Claude, a person). Brought up to date 30 December 2026, 19:20 UTC. The state may have moved on: check `main` first.

## What James wants

- A real neural net that dreams text desktops. His first question: "can wwdos be a neural net that thinks itself as a TUI".
- **The look:** dense, colourful DOS programs (Norton Commander, Turbo Pascal, XTree, CompuServe), but dreamt: jaggy, melting, wrong.
- **He likes** the blue half-taught dreams, and `dream.command` because an actual trained net is behind it.
- **He does not like** forced mosh: a script smearing drawings by rule. Do not build that. The net has to make the picture.
- **Every still:** the screen alone, 2x (1280 x 1600 for a portrait dream, 1280 x 800 for a wide one), one file each, no labels or captions, in the films' letters (next section).
- He likes being able to play with it live in a terminal.
- Ask him before spending money, before posting anything, and before touching the nightly dream job.

## Drawing a dream: letters, cells, colours

Use `save(cells, "out.png")` or `flat(cells, cell)` in `tools/dream/still.py` for every picture and film. Do not write another painter.

- **Letters:** the set the terminal film page draws with, `kernel/pages/atlas-film.js` (GNU Unifont, one bit a dot, baked by `kernel/tools/make_atlas.py`).
  A character the set lacks comes from Unifont by the same rule. James, 30 Dec: the earlier letters were "not right if u look at wwdos tfilms vs these".
- **Cell:** 8 x 16 dots. Stills draw it at 16 x 32 pixels; other sizes are multiples of 8. Whole dots only, no smoothing, no resizing afterwards.
- **Wide letters** (つ in the menu face) take the empty cell after them.
- **Colours:** exactly the 16 EGA colours in `EGA`. Brown is (170, 85, 0).
- **Cells** are three grids: character code, ink 0 to 15, paper 0 to 15. `save` keeps them beside the picture as `.npz`, so any still can be drawn again.
- **Not for dreams:** `picture()` and `tools/cells_paint.py` draw DejaVu letters, smoothed. `tools/film.py` uses that for films of the desk, which is another look.
- **Films of dreams:** draw each frame with `flat()`, turn numbers into colours with `EGA`, and send them to ffmpeg. `show.py` does this.
- `films.py` reads films back into cells with the same letters. A change to them changes what it can read: 48 frames of 12 films matched 98.15% of cells
  with this set, 97.95% with the one before.

## Best net and how to dream with it

- **`desks`, step 27979** (80 x 50, 11.7 million weights): private repo, branch `claude/dream-tall-nets`, `dream-nets/tall/desks/27979/`. Keep that branch.
- Best settings: colour heat .88, letter heat .6, 16 passes, 2 rereads of the 400 least likely cells. Only `dream-nets/beings-test/clean.py` in the private
  repo takes these: `clean.py NET OUT.npz .88 .6 16 2 SEED` makes four dreams. `imagine.py still` and `watch` take one heat; use .88.
- **Push away from the older net** (found by the settings batch, 30 December): at every step add 1 to 1.5 times the difference between the log-probabilities
  of `desks/27979` and `bigger/08378`, colours and letters both. Screens fill with titled windows, shadows and wallpaper; twice the work a dream, no teaching. One
  such dream was remade on a second cloud machine and every cell matched. `beings` pushed away from `bigger` by 1.2 gives tidy windows of whole beings. Both nets
  also dream at other sizes. Tool, recipes and what failed: private repo, `dream-nets/juice/README.md` (pull request 17 until it is merged).
- Loss on films it never saw: desks 1.412, bigger 1.521, beings 1.533. Lower is better.
- **A dream James loves is kept whole:** picture, cells, net, code, every setting and the seed, with a script that makes it again and checks it. Copy
  `dream-nets/keepers/gake-first-desks-dream/` in the private repo; `RECIPE.md` is the pattern. The number dreamt at once changes the dice, so write it down.

## Where things are

| what | where |
|---|---|
| Code (public repo) | `wibandwob-dos-tvision`, `main`, `tools/dream/` |
| How each part works | `docs/dream-desk/README.md`; ideas and open questions in `IDEAS.md` |
| Nets and practice screens (private repo) | `wibandwob-wwdos-modules-private`, `main`, `dream-nets/` |
| How the net came to be, with one dream from thirteen points in its learning (private repo) | `dream-nets/making-of/STORY.md` |
| Gemini's notes on steering a dream by its colours: Gemini's numbers, not checked by us, about `bigger` and `beings`, not `desks` | private repo `j-greig/dream-desk`, `TRIGGER-MECHANICS.md` |
| Live on the MacBook Air | `~/Dropbox/wibwob-brain/planning/wwdos-dream-desk/live/`: `dream.command` (dreams alone), `drive.command` (waits for you) |
| Ideas file with Codex's comments | `~/Dropbox/wibwob-brain/planning/wwdos-dream-desk/IDEAS.md` |

Some practice screens come from Microsoft Works. Keep `screens.npz`, the nets taught on it and their pictures out of the public repo.

## The two kinds of net

1. **The desk net** (`model.py`, `play.py`). Sees a screen and one action, guesses the next screen. `dream.command` runs three of these,
   stopped early on purpose. Well taught it copies the desk; half taught it melts.
2. **The imagining net** (`imagine.py`, new, the one to carry on with). Learns by filling hidden parts of 425 colourful screens. Hide
   everything and it invents a whole screen. Hide a patch and it dreams that patch again. No real screen is shown when it dreams.

## The wide net, step by step

1. Get the files. Use fresh copies, not a checkout someone is using:

       git clone --depth 1 https://github.com/j-greig/wibandwob-dos-tvision dream
       git clone --depth 1 https://github.com/j-greig/wibandwob-wwdos-modules-private dream-private
       cd dream

2. The finished net is in `../dream-private/dream-nets/imagine/`, kept at steps 400, 1000, 1600, 2200 and 3000. To teach another
   (about 27 minutes on 4 cloud cores, no GPU; it cannot resume, so let it finish):

       uv run --with torch --with numpy tools/dream/imagine.py learn ../dream-private/dream-nets/screens.npz /tmp/imagine --steps 3000

3. Watch it in a terminal of at least 80 x 26:

       uv run --with torch --with numpy tools/dream/imagine.py watch ../dream-private/dream-nets/imagine/*

   Drag to wipe a hole, type to plant letters, `[` `]` calmer or wilder, Ctrl-T next net, Ctrl-R from nothing, Ctrl-Q leave.
4. Make stills at several stages and heats, look at them, keep the best few for James:

       uv run --with torch --with numpy --with pillow tools/dream/imagine.py still NET_FOLDER OUT_FOLDER --n 8 --heat 0.88

5. On the Air, `live/imagine.command` shows it, and `live/tall.command` the portrait nets.

## Two sizes, both kept (James, 30 Dec)

| | wide, 80 x 25 | portrait, 80 x 50 |
|---|---|---|
| practice screens | `dream-nets/screens.npz` (425), or the tall ones with `--rows 25` | `dream-nets/tall/screens.npz` (3,880) |
| net | `dream-nets/imagine/` | `dream-nets/tall/` on branch `claude/dream-tall-nets` |
| teach | `imagine.py learn SCREENS OUT` | the same: the net is as tall as its screens |

- A net carries its own height; `still`, `watch` and `poster.py` read it from there. Never overwrite one size with the other.
- The tall screens are our films read back into cells by `films.py`, with tuiforge's tall renders. No Microsoft Works in them.
- `hf_job.py` teaches either size on a rented card. It costs money: ask James each time.

## Posters

- `tools/dream/poster.py NET OUT --across 3 --down 6`: a grid of dreams, and one big dream grown across the seams. Hard edges, exactly 16
  EGA colours, 300 dpi; also a six-ink version on white paper with one plate per ink. `--again poster.npz` draws saved cells again without dreaming.
- James zoomed in and saw checkers that did not fit their cells (30 Dec). `flat()` keeps every dot on the grid.
- James sees faces in the dreams and enjoys it.
- James, 30 Dec, on making the net smaller: "do not shrink yet".

## Ideas worth trying after that

- Compare stages. The weird middle may beat the finished net, as it did with the blue ones.
- More screens: `museum-of-zzt` boards in tuiforge, WibWob-DOS itself (`record.py`), the Works tutorial captures on the Mac.
  `collage.py --gather` reads any folder of tuiforge renders (`.txt`, `.fg`, `.bg`).
- Join the two nets: imagine a screen, then hand it to a desk net so it can be dragged about.
- Night dreams: make a few by hand and show James first. Nothing is approved for the nightly job.

## Known traps

- A net that keeps dreaming over its own dream goes grey: after 40 patches two lively screens were nearly plain. `watch` therefore dreams
  whole new screens out of sight, shows the liveliest of eight, and only mends a few small patches in between.
- Guessing the surest cells first paints everything black. `fill()` therefore goes in random order; leave `sureness` at 0.
- Heat, looked at for the finished net: 0.8 is calm with much black, 0.88 is the good one. For the net at 400 steps, 1.0 was colourful noise.
- With only 425 screens it may learn some by heart. Before saying a dream is new, compare it with the nearest practice screen.
- Running a net while another trains makes both crawl. Pause the training (`kill -STOP PID`, then `kill -CONT PID`).
- Desk nets: turning the heat up gives noise, not dreams. Heat 0 with an early net is the good look.
- The net that drew the first "dream-3" was not kept. The three in `dream-nets/` were taught the same way and start from that picture.
- `measure.py` and `trials.py` score how well a desk net copies the desk. The accurate net (`train.py`) is unfinished, and Codex's comments
  in `IDEAS.md` have not been answered with numbers yet.

## Seen so far

- Steps 2200 and 3000 at heat 0.88: broken windows, frames, stripes, columns of near-words. 3000 is the more colourful.
- 48 dreams compared with every practice screen, cell by cell: the closest was 78% the same, on a dream that is 95% black.
  The eight most colourful from step 3000 were 20% to 47% the same. No copies seen.
- Weak point: words are letter soup, and few windows close. More screens and a longer run are the first things to try.
- `imagine.py still` works on the MacBook Air. Teaching there has not been tried, and its disk is nearly full.

## Teaching a net something new

- Carry on from a net that dreams well: `imagine.py learn SCREENS.npz OUT --start NET --extra MORE.npz --extra-share .5 --lr 6e-4`. Half of each batch is the new
  screens, half the old ones, so it keeps what it knew. `hf_job.py` takes the same options, with paths in the dataset repo.
- What worked (30 Dec 2026): 16,000 tidy desks, each being whole and centred in a window, in many colours; one hour on an a10g-small. In 24 dreams from blank,
  12 held a being that matched its drawing by 60% or more; the net before did so in 1 of 12.
- What did not: 14 or 26 minutes on a laptop-size machine with the smaller net.
- James's rules: nothing is planted or put on a dream; a being comes out of the net. Lessons hold no missing cells and no glitch: the weirdness is the net's.
