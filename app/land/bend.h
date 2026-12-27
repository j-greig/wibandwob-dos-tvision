// The ground bent: rolled up into a ball, or folded along lines like a sheet of card. Everything is still kept, walked on and lit
// flat, in the grid; a Bend says where a point of the flat ground is in the picture, and what a ray through the picture meets.
#pragma once
#include "ray.h"

namespace land {

struct Turn {                                   // turned and moved, never stretched
    V x {1, 0, 0}, y {0, 1, 0}, z {0, 0, 1}, o;
    V way(V p) const { return x * p.x + y * p.y + z * p.z; }                    // a direction of the flat ground, in the picture
    V back(V p) const { return {dot(p, x), dot(p, y), dot(p, z)}; }             // and the other way
};

class Bend {
public:
    struct Line { char side; float where, y, turn; };       // side: e w n s. What is beyond this line is turned up by so many degrees
    float curve {0}, level {0};                             // curve: 1 / radius, 0 is flat; level: the height that lies on the ball
    std::vector<Line> lines;                                // for each side, the nearest to the middle first

    bool ball() const { return curve > 5e-4f; }
    bool flat() const { return !ball() && lines.empty(); }
    V out(V p) const;                                       // where a point of the flat ground is
    V in(V p) const;                                        // the point of the flat ground that is here; for folds, only of the part that lies flat
    Turn at(V p) const;                                     // which way east, up and north are there
    float open(V p) const;                                  // 0 to 1: how far a card stands up here while its page is shut
    // As cast in ray.h; flatAt is where on the flat ground it met it.
    Hit cast(const Solid& s, V from, V way, float reach, V& flatAt) const;
    V middle() const { return {.5f, level - 1 / curve, .5f}; }                  // of the ball
private:
    Hit castBall(const Solid& s, V from, V way, float reach, V& flatAt) const;
    Turn folded(char side, int many) const;
};

}  // namespace land
