// What a ray meets first: the ground, and the loose pieces that move over it.
#pragma once
#include "grid.h"

namespace land {

struct Loose { const Grid* grid; V at; int who; };              // at: where the grid's x 0, y 0, z 0 stands
struct Arrive { float x {0}, z {0}, far {1e9f}; };              // blocks further off than this are not here yet

struct Solid {
    const Grid* ground {nullptr};
    std::vector<Loose> loose;
    Arrive arrive;
};

struct Hit {
    float far {1e9f};
    int stuff {0}, face {0}, body {-1};                         // face: 1 across x, 2 the top, 3 across z, 4 underneath; body: which loose piece
    int x {0}, y {0}, z {0}, owner {0};
    bool endless {false};                                       // the plain that goes on beyond the blocks
    V on;                                                       // where on the block, 0 to 1
    explicit operator bool() const { return stuff != 0; }
};

Hit cast(const Solid& s, V from, V way, float reach);           // way is a unit vector
bool blocked(const Solid& s, V from, V way, float reach);       // the same, only whether

}  // namespace land
