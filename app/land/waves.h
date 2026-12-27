// How the sea stands at a place and a time: long waves with sharp tops, crossed by shorter ones. -1 is a trough, 1 a crest.
#pragma once
#include <cmath>

#include "vec.h"

namespace land {

inline float swell(float x, float z, double t) {
    const float s = (float) t;
    auto wave = [](float p) { return .45f * std::cos(p) + .55f * (1 - 2 * std::fabs(std::sin(p / 2))); };
    return .60f * wave(.05f * x + .20f * z + .9f * s) + .26f * wave(.17f * x + .11f * z - 1.2f * s + 1) + .14f * wave(-.31f * x + .45f * z + 1.9f * s + 2);
}
inline V swellUp(float x, float z, double t, float tall) {              // which way the water faces
    const float e = .35f, h = swell(x, z, t);
    return unit(V {(h - swell(x + e, z, t)) * tall, e, (h - swell(x, z + e, t)) * tall});
}

}  // namespace land
