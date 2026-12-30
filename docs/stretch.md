# Stretch the desk

A way to find out what WibWob-DOS can do by making things nobody has made with it, and to mend it with what the makers say. It is for thinking with. Leave out any part that gets in the way of the piece, except "Always".

## Why

- Counted on 27 Dec 2026: the desk had about 370 commands, and 41 of our own films had used about 100 of them.
- None had used its synth, its ears, its mosh or the residents' hands. 23 had written their own `pluck` in Python.
- The desk was a stage for puppets. What it does by itself had hardly been seen, and that is where the best pieces of the first four rounds came from.

## Always

- **It happens on the desk.** Pictures, movement and sound come out of a running desk. A script may do what a hand can do: open, press, type, move, plan, wait. When you start to write a drawing engine or a `pluck`, stop: that is a moan.
- **Say it before you go round it.** Moan first, then find a way round. A helper you write for yourself is a moan too.
- **Letters, not pixels.** Imagine every letter and box-drawing sign taken away. If the picture still reads as flat blocks of colour, it is pixel art: draw it again with characters. Every character sits in its cell and windows move by whole cells.
- **Look and listen** before you say it is finished. Say what you could not check.

## One round

```
 want ──▶ rough sketches ──▶ strangers pick ──▶ finish the picked ──▶ show one or two
               │                                     ▲
          moan └────────────▶ mend ──────────────────┘ the same line again, on the mended desk
```

**Want.** Begin away from the desk: something you saw, something that bothers you, a question you can't answer. Write several that disagree. Do not retell a story people already know, even a true or surprising one: write one sentence saying what is new in yours, or choose another idea. Strike out the first that came to mind and any that begin from a feature: those make demonstrations. Keep some where you do not know how it ends.

**Look at the desk.** Only now. `python3 tools/stretch.py dark` lists what nobody has used. What could the desk do by itself in your piece? What in it could answer back?

**Sketch.** Rough, short, several, in the time one finished film takes. Let the desk decide something that matters, then watch it many times over with different seeds. In one round the crowd that mishears "help" was one take of 259, and nobody wrote the word that grew between two others in "on the table". What it did may be better than what you planned.

**Moan.** At the moment it happens: `python3 tools/moans.py --say "what I did, what I expected, what I got" --about COMMAND`. Small ones count. So do wishes, dull parts, unclear pages, and too many ways to do one thing.

**Strangers pick.** Two people or agents who know nothing about it see only the sketches, each in another order. What is going on? What would you show a friend? Where did you drift off? Captions that explain the idea were what they liked least.

**Mend.** Between the sketches and the finishing. A film takes a maker about ten minutes, so a mend made while they work reaches nobody. Somebody other than the maker reads `python3 tools/moans.py`, starts with what cost most, and asks what was wanted, not only what was typed. Best first:

1. Take something away, so that it cannot happen.
2. Make what they typed work.
3. Make the answer say what to do.
4. Write it down.

Then `--mended "WORDS" --how "..."`. Land mends in small pull requests: main moves quickly.

**Finish.** Only what was picked. Begin by typing the line that you moaned about. It is mended when that line works and your way round it is deleted.

**Play the old ones.** A mend can break a piece. `python3 tools/stretch.py again --keep FOLDER ...` before mending keeps how finished pieces look, and `again FOLDER ...` after it says which look different. Without `--keep` it compares with their `film.mp4`, which may have differed for a long time. It once caught a mend that wrote a warning over the one word a film was about. A piece made of chance may differ for a good reason: look at it.

**Shake it.** `python3 tools/shake.py run 1 12` does random things to the desk and prints what ended it; `less SEED` boils that down to a few lines. On 27 Dec 2026 it found ten ways to crash the desk that no maker had met yet. With `shake.py build` first, it also says where in the code.

**Show few.** One or two for each round. Whoever has to look at everything stops looking. Keep the rest, with their notebooks.

**The next one starts elsewhere.** A different kind of start, a different part of the desk, a different feeling. When somebody loves a piece, that is one thing that worked, not how it is done from now on.

## How we know a round worked

- Something exists that could not have been made that morning.
- The makers' own helpers got shorter, because the desk does it.
- The desk has fewer ways to do the same thing, or fewer words about it.
- Somebody who saw it wants to show it to somebody.
