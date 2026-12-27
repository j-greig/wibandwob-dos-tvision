// The camera: a list of shots, each a place or a way of keeping near somebody, joined into one movement.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "vec.h"

namespace land {

struct Shot {
    double at {0};
    bool cut {false};
    V eye {0, 14, -30}, look {0, 3, 0};
    std::string lookAt;                         // look at somebody
    std::string follow;                         // stay near somebody: away, up, around (degrees, 0 is south of them), turn (degrees a second)
    bool take {false};                          // whoever holds the camera by hand is led here
    std::string from;                           // out of somebody's eyes
    float away {12}, up {4}, around {0}, turn {0};
    float lens {58}, drift {.12f};              // lens: how many degrees wide; drift: how much the hand shakes, in blocks
};

struct Eye {
    V at, look, ahead {0, 0, 1}, right {1, 0, 0}, up {0, 1, 0};
    float fx {1}, fy {1};                       // cells for one block at a distance of one block
    int w {80}, h {50};
    void aim(V from, V to, float lens, int cols, int rows);
    V way(float x, float y) const;              // through this point of the picture, in cells
    bool place(V p, float& x, float& y, float& far) const;      // where a point is in the picture; false when behind us
};

using Where = std::function<V(const std::string&, double)>;     // where somebody's face is
// The movement never quite stops: distance, bearing and height are each smooth through every shot.
Eye filmed(const std::vector<Shot>& shots, double t, int w, int h, const Where& where);

}  // namespace land
