# Stretch the desk

A way to find out what WibWob-DOS can do by making things nobody has made with it, and to mend it with what the makers say. It is for thinking with. Leave out any part that gets in the way of the piece, except "Always".

## Why it is shaped like this

Counted on 27 Dec 2026 in the code of 41 of our own films and pieces that drive the desk:

| | |
|---|---|
| commands the desk has | about 370 |
| commands used by any of the 41 | about 100 |
| pieces that used the synth, the event scores, the ears, the mosh, the wires or the residents' hands | 0 |
| pieces that wrote their own `pluck` in Python | 23 |

So we have used the desk as a stage for puppets: drawn elsewhere, moved by a script, music made somewhere else. What it does by itself has hardly been seen.

## Always

- **It happens on the desk.** Pictures, movement and sound come out of a running desk. A script may do what a hand can do: open, press, type, move, plan, wait. When you start to write your own drawing engine or your own `pluck`, stop: that is a moan (below).
- **Say it before you go round it.** When something is in the way, moan first, then find a way round. A helper you write for yourself is a moan too.
- **Look at it and listen to it** before you say it is finished. Say what you could not check.

## One round

```
 want ──▶ look at the desk ──▶ make ──▶ a stranger looks ──▶ next want starts elsewhere
                                │  ▲
                           moan ▼  │ try the same line again
                               mend
```

**Want.** Begin away from the desk: something true from outside, something you saw, a thing that worries you, a question you can't answer. Get several that disagree. Keep one where you do not know how it ends. Do not begin from a feature: that makes a demonstration.

**Look at the desk.** Only now read what it has. `python3 tools/stretch.py dark` lists what nobody has used. Does anything there change what you want? If nothing does, that is fine. Ask what the desk could do by itself in your piece, and what in it could answer back.

**Make.** A still, a short film, a thing to play. The smallest version that is alive comes first. Watch what it does; what it did may be better than what you planned.

**Moan.** At the moment it happens: `python3 tools/moans.py --say "what I did, what I expected, what I got" --about COMMAND`. Small ones count. So do wishes, dull parts, unclear pages, and too many ways to do one thing.

**Mend.** Somebody other than the maker mends it while the maker goes on. Start the mender in the same moment as the makers: in our first round it started afterwards, so 39 moans waited until every film was finished and none of the films got the good of it. The mender reads `python3 tools/moans.py`, starts with what cost most, and says `--mended "WORDS" --how "..."`; the makers look at `--news` and try their line again. Ask what was wanted, not only what was typed. Best first:

1. Take something away, so that it cannot happen.
2. Make what they typed work.
3. Make the answer say what to do.
4. Write it down.

It is mended when the maker has typed the same line again, it worked, and their way round it is deleted.

A mend can break a piece. `python3 tools/stretch.py again FOLDER ...` plays finished pieces on the desk as it is now and says which look different from their own `film.mp4`. On 27 Dec it caught a mend that wrote a warning over the one word a film was about. A piece made of chance may differ for a good reason: look at it.

**A stranger looks.** Somebody who knows nothing about it sees only the piece and says what is going on, what they would show a friend, and where they drifted off. It is not a score.

**The next one starts elsewhere.** A different kind of start, a different part of the desk, a different feeling. Keep what surprised you, also when it failed.

## How we know a round worked

- Something exists that could not have been made that morning.
- The makers' own helpers got shorter, because the desk does it.
- The desk has fewer ways to do the same thing, or fewer words about it.
- Somebody who saw it wants to show it to somebody.
