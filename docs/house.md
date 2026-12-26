# One cat: twelve houses

Twelve impossible houses drawn in characters by Wib and Wob, and one cat. She sleeps two hours in each, by UTC, so she is in the same house for
everybody. When she leaves, her place stays warm for four hours; then the house loses something until she comes back.
She puts one small thing down in every house and takes yesterday's to the next, and each day leaves one hair.

**A sale lights a lamp**, and the rest is the set's own rules (`app/house_life.cpp`):

- A lit lamp never warms its own house. It keeps the house on either side warm, and a warm house loses nothing.
- When two neighbours are lit at once the wall between them opens, and what is in the lower house comes through to the higher.
  It stays, whatever happens to the lamps. House 12 is next door to house 1.
- When all twelve are lit, so is the one on the stairs, and she is in every house at once.

So with houses sold in order, every sale after the first opens one wall, and the twelfth opens two. Nothing announces it: the picture is different, and
one sentence under it says how the house is. Each costs twice the one before, so it may stop at any number, and has to be whole there.

    node tools/gap/source.mjs --house invented --once SOCKET     invented sales, an hour apart from a minute ago
    open_house                 all twelve, made small; double click one. across=12 is a street
    open_house_room n=4        one at full size (124 by 88). It opens where she sleeps; arrows or a drag move it, Home goes back
    house_clock at=1766700000 pace=3600      for films: that moment, an hour a second. now=1 goes back
    house_state                every lamp, wall and sentence
    house_drawings path=FILE   other drawings, from now on, in the windows that are open

## The drawings

They are **not in this repo**, which is public, and nobody has decided that they may be. The desk reads them from a file: `WWDOS_HOUSES`, or
`modules-private/one-cat/houses.txt`. Without one the windows say so and everything else works. The file is written from the page that draws them:

    node tools/gap/one_cat.mjs PAGE.html OUT.txt

so redrawn houses need no change to the desk. A `row` or `.` line holds marks and inks, and may end with one more field, the papers: one of the same
sixteen letters for each cell, black where there is no such field. A house may leave out `given`, `late` and `move`, and the first may have the plain
states `c`, `w` and `x`. Hairs land on blank cells and on the lightest shade, and keep the paper. `app/one_cat.cpp` puts a sheet together (state, hairs, small movements, what came through the wall, what
she put down) in the page's order. `python3 tests/gap/one_cat.py PAGE.html` compares the two cell by cell: without a gift every cell is the same; with
one, under one cell in a thousand is not, because a gift is laid here as it falls in a house with no hairs.

## The chain

`contracts/House.sol` keeps how many are sold and four bytes for each, set by its holder. `contracts/house.json` says what they mean: one bit, the lamp
is out. The desk (`app/house_table.h`, written by `contracts/table.mjs`) and the tests go by it. There is one event of its own, `Room(uint256, bytes4)`.
The houses are shown 45 seconds late so that what a chain has to say is there in time. **Not deployed and not audited.**

Decided here and easy to change: the lamp on the stairs lights by itself when all twelve are lit. On the page it is a thirteenth button.

Tests: `npm ci && npm test` in `contracts/` (about 10 s), `python3 tests/gap/house.py` (about 40 s, with plain drawings of its own).
