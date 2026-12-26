// Written by contracts/table.mjs from contracts/house.json. Change that, not this.
#pragma once
namespace house {
const int kRooms = 12;
// Byte 0 of a room's four: bits: 1 the lamp is out, 2 the door is shut, 4 the radio is off, 8 the curtain is drawn.
const unsigned kDark = 1;
const unsigned kShut = 2;
const unsigned kSilent = 4;
const unsigned kDrawn = 8;
// Bytes 1 to 3: the colour of the wall, 0 to 15; what stands on the table; how often Scramble was called to this room; a change calls her.
enum Byte { kWay, kPaper, kTable, kCalls };
const char* const kThings[] = {"", "a cup", "a book", "an egg", "a bowl", "a key", "a shell", "a candle", "a bell", "a stone", "a pear", "a letter to nobody", "a spare moon", "half a biscuit", "a small ladder", "a jar of dusk"};
// What each room gives the whole house, from the first.
enum Gives { kNothing, kLamp, kDoor, kClock, kTap, kLetterbox, kRadio, kWindow, kMirror, kTelephone, kStairs, kMarble, kFrontDoor };
}  // namespace house
