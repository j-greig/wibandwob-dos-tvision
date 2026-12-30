// The blocks. A grid is W by H by D of them, with x and z counted from its middle and y from 0.
#pragma once
#include <vector>

#include "vec.h"

namespace land {

struct Grid {
    int W {0}, H {0}, D {0};
    std::vector<uint8_t> stuff;
    std::vector<uint16_t> owner;                // which line put it there, for "is it ever seen"
    int full {0};                               // no block is as high as this
    Grid() = default;
    Grid(int w, int h, int d) : W(w), H(h), D(d), stuff((size_t) w * h * d), owner(stuff.size()) {}
    bool inside(int x, int y, int z) const { return x + W / 2 >= 0 && x + W / 2 < W && y >= 0 && y < H && z + D / 2 >= 0 && z + D / 2 < D; }
    size_t at(int x, int y, int z) const { return ((size_t) (z + D / 2) * W + (x + W / 2)) * H + y; }
    int get(int x, int y, int z) const { return inside(x, y, z) ? stuff[at(x, y, z)] : 0; }
    void set(int x, int y, int z, int what, int who = 0) {
        if (!inside(x, y, z)) return;
        const size_t i = at(x, y, z);
        stuff[i] = (uint8_t) what;
        owner[i] = (uint16_t) who;
        if (what) full = std::max(full, y + 1);
    }
    int top(int x, int z) const {               // the height of the ground here: 0 is none
        if (!inside(x, 0, z)) return 0;
        for (int y = H - 1; y >= 0; --y) if (get(x, y, z)) return y + 1;
        return 0;
    }
};

}  // namespace land
