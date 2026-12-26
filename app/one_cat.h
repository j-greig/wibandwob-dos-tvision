// "One cat": twelve houses drawn in characters by Wib and Wob, and the cat who sleeps two hours in each (docs/house.md).
// The drawings are a file, written by tools/gap/one_cat.mjs, so that other drawings can take their place. This puts a sheet
// together the way their page does. No views and no clock in here.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace onecat {

struct Cell {
    unsigned short ch;                  // a character of the first plane
    char ink;                           // k b g c r m n w K B G C R M Y W: the sixteen of EGA
    char paper;                         // the same letters; k, black, where the file does not say
    bool operator==(const Cell& o) const { return ch == o.ch && ink == o.ink && paper == o.paper; }
};
struct Run { int x, y; std::vector<Cell> cells; };
struct Drawn {                          // one house
    std::string name, loses, gift, arrived;
    int atX = 0, atY = 0;               // where she sleeps
    int mindX = 0, mindY = 0;           // where what she puts down is put
    std::vector<Cell> base;
    std::map<std::string, std::vector<Run>> states, given;
};
struct Thing { std::string name; std::vector<Run> rows; };      // one of the thirteen she carries from house to house
struct Move { int house; std::string keys, ink; std::vector<unsigned short> from, to; int top, bottom, every; };

struct Set {
    int W = 0, H = 0;
    std::vector<Drawn> houses;
    std::vector<Thing> things;
    std::vector<Move> moves;
};

// "" and a full set, or what is wrong with the file.
std::string load(const std::string& path, Set& out);

struct Look {                           // which sheet of a house
    std::string state = "c";            // c she is here, w it is still warm, x it is cold; in house 0 with a number
    int visits = 0;                     // days since the first lamp: a hair for each
    bool given = false;                 // the wall to the house before has opened
    int minding = -1;                   // the thing that is put down here
};
std::vector<Cell> sheet(const Set& s, int house, const Look& look, int tick = 0);   // tick moves the small things; 0 is still

std::string utf8(unsigned short ch);

}  // namespace onecat
