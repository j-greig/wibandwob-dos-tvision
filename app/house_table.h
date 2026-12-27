// Written by contracts/table.mjs from contracts/house.json. Change that, not this.
#pragma once
namespace house {
const int kHouses = 12;
// Byte 0 of a house's four: bits: 1 its holder has put the lamp out. The rest: three bytes nobody reads yet.
const unsigned kOut = 1;
}  // namespace house
