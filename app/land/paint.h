// The painter: true colours in, characters with two colours out, as an old display would show them.
#pragma once
#include <string>
#include <vector>

#include "vec.h"

namespace land {

struct Cell { uint32_t ch {' '}, ink {0}, paper {0}; };         // colours are 0xRRGGBB

// What a display could show. A new one is one line in kModes (paint.cpp).
struct Mode {
    const char* name;
    const char* says;
    std::vector<uint32_t> palette;              // empty: any colour of `bits` a channel, and atMost() keeps the picture to its 256
    int bits;
    bool grey;                                  // only the brightness counts
    int pick {0};                               // how many of the palette can be on the screen at once; 0 is all of it
};
const std::vector<Mode>& modes();
const Mode* mode(const std::string& name);      // nullptr when there is none

// The colours of the palette that a world needs most: `pick` of them, chosen for what is to be shown.
Mode picked(const Mode& m, const std::vector<Cell>& shown);
// No more than n colours in a picture: near ones become one.
void atMost(std::vector<Cell>& cells, int n);
const int kVga = 240;                           // of its 256; the other sixteen are the desk's

float bright(V colour);                        // 0 to 1, as the eye takes it

class Painter {
public:
    explicit Painter(const Mode& m);
    Cell flat(V colour) const;                  // one colour, or the shading character nearest to it
    Cell halves(V upper, V lower) const;
    Cell mark(uint32_t ch, V ink, V paper) const;       // ink always differs from paper
    Cell over(uint32_t ch, V ink, const Cell& was) const;       // something small in front of what is there
    V behind(const Cell& was) const;             // the colour something small would be seen against
    uint32_t nearest(V colour) const;
private:
    const Mode how;
    std::vector<Cell> table;                    // the best flat cell for each of 32 x 32 x 32 colours
    std::vector<uint32_t> pure;
};

}  // namespace land
