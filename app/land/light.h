// The sky and the light at an hour of the day, and lamps.
#pragma once
#include <vector>

#include "ray.h"

namespace land {

struct Lamp { V at, colour; float reach; };
struct Post { V feet; float tall, wide; };                      // somebody standing in the light: they throw a shadow

struct Day {
    V low, mid, high;                                           // the sky from the horizon up
    V sunlight, shade;                                          // the colour of the sun's light, and of what comes from the sky
    V sun;                                                      // the way to the sun
    float up, dark;                                             // the sun's height in degrees; dark: 0 by day, 1 at night
};
// Sunrise is at 6 and sunset at 20. west is the bearing where the sun goes down: 0 is north, 90 east.
// noon is how high it stands in the middle of the day, in degrees.
Day day(double hour, float west, float noon = 58);
Day dayWith(V sun);                                             // the day of a place that has its sun there

struct Air {                                                    // the rest of what the sky holds
    float west {0}, clouds {.22f}, stars {1};
    V tint {1, 1, 1};
    bool squares {true};                                        // the sky in flat bands, not one smooth fade
    float noon {58};                                            // how high the sun stands in the middle of the day
};
// A rainbow stands 42 degrees round the shadow of whoever looks, so every pair of eyes has its own. Lays it over a colour that comes from `way`.
V rainbow(const Day& d, V way, V under, float strength, float wide);
V sky(const Day& d, const Air& a, V way, double t, bool sun = true);

// The light on a face that looks out along `out`, before the stuff's own colour.
V lit(const Solid& s, const Day& d, const std::vector<Lamp>& lamps, const std::vector<Post>& posts, V at, V out);

}  // namespace land
