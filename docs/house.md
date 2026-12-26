# A house of twelve rooms

Rooms are sold in order and each costs twice the one before. The reason is the house: a room is lit or dark, so with n rooms there are 2^n houses, and
every room doubles it. **What a new room brings, it brings to all of them**: whoever has room 1 finds one night that a drip goes on next door.

Nobody is ever told that something was unlocked. There is no badge, counter or empty slot to fill. The house has to feel finished at any number,
because room 12 costs 2,048 times room 1 and may never be sold.

| | lights | and from then on, in every room |
|---|---|---|
| 1 | lamp | it is lit, and Scramble is in it |
| 2 | door | she can walk next door |
| 3 | clock | the same time and the same night |
| 4 | tap | one drop falls through room after room |
| 5 | letterbox | she brings something from the table of the room she was in |
| 6 | radio | one tune of twelve notes; each lit room plays its own, and a dark room is a hole in it |
| 7 | window | one sky goes past them all |
| 8 | mirror | it shows the room at the other end of the house, and her, when she is there |
| 9 | telephone | it rings in one room and is answered in another |
| 10 | stairs | a plant grows along every ceiling, a leaf at a time, for days |
| 11 | marble | she knocks it as she comes in, and it rolls until a door is shut |
| 12 | front door | she goes out, and comes back with something |

Each needs more than one room to be there at all. That was the test; an attic did not pass it.

    node tools/gap/source.mjs --house invented --once SOCKET     an invented house, lit an hour apart from a minute ago
    open_house                 all twelve; the grid suits the window (3 across at 80x50, 4 across on 16:9); across=12 is a street
    open_house_room n=7              one room; or double click it in the house
    house_clock at=1766741000 pace=60        for films: that moment, sixty times as fast. now=1 goes back
    house_radio on=1           the tune, aloud. Off until asked
    house_state

**One cat.** Where she is comes from what was told and the time, and nothing else (`app/house_life.cpp`): no desk decides, none asks another, and all
agree. She goes one room at a time, never through a shut door, to a room that has just been lit or that called her, and otherwise as she likes.
The house is shown 45 seconds late so that what a chain has to say is there in time.

**What a chain keeps** (`contracts/House.sol`): how many rooms are lit, and four bytes for each, set by its holder. `contracts/house.json` says what they
mean; the contract, the desk (`app/house_table.h`, written by `contracts/table.mjs`) and the tests go by it. There is one event, `Room(uint256, bytes4)`.

**Not deployed and not audited.** It has only run on a chain that lives as long as its test. The rooms are plain stand-ins: the list, the order and the
pictures are Wib and Wob's to change. The list is `gives` in `house.json`, the pictures are `drawRoom` in `app/house.cpp`.

Tests: `npm ci && npm test` in `contracts/` (about 10 s), `python3 tests/gap/house.py` (about 20 s).
