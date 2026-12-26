// The twelve houses of "One cat" as they stand (docs/house.md), worked out from what a source told and the time, and nothing
// else: two desks that were told the same agree about every lamp, every wall, and where she is.
#pragma once

#include <vector>

#include "house_table.h"
#include "outside.h"

namespace house {

struct Houses {
    int sold = 0;                       // in order, from house 1
    bool lamp[kHouses + 1] = {};        // from 1: sold, and its holder has not put it out
    bool open[kHouses + 1] = {};        // the wall to the house before has opened, once and for good; 1's is the wall to 12
    double first = 0;                   // when the first lamp was lit, 0 for never
    bool all() const;                   // every lamp is lit, and then so is the one on the stairs: she is in every house
};

Houses at(const std::vector<outside::Event>& told, double time);

enum Stage { kHere, kWarm, kKept, kCold };      // she is in, she was in a while ago, a lamp next door keeps it warm, nothing does

int catIn(double time);                          // 1 to 12: two hours in each, by the clock everybody has
int since(int house, double time);               // minutes since she came to it, 0 to 1439
Stage stage(const Houses& h, int house, double time);
int visits(const Houses& h, double time);        // days with a lamp lit, today with them
int minding(const Houses& h, int house, double time);   // which of the thirteen things is put down there, from 0; -1 for none
inline int before(int house) { return house > 1 ? house - 1 : kHouses; }
inline int after(int house) { return house < kHouses ? house + 1 : 1; }

}  // namespace house
