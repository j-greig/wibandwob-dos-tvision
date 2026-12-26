// The house of twelve rooms: what happens in it (docs/house.md), worked out from what a source told and the time, and nothing
// else. Two desks that were told the same agree about everything in it, and the cat is in one room of it.
#pragma once

#include <vector>

#include "house_table.h"
#include "outside.h"

namespace house {

const int kOut = kRooms + 1;            // where she is when she has gone out of the front door

struct Room {
    unsigned char is[4] = {};           // the bytes the contract holds for it, by Byte
    int brought = 0;                    // what she last brought in here, one of kThings
    double woke = 0;                    // when it was lit, 0 while it is not
    bool has(unsigned way) const { return is[kWay] & way; }
};

struct House {
    Room rooms[kRooms + 1];             // from 1
    int lit = 0;
    int cat = 0, from = 0;              // the room she is in, and the one she came from in this step
    double moved = 0;                   // when she set out: she is in `from` for the first half of the walk
    int marble = 0, rolledFrom = 0;
    double rolled = 0;
    bool gives(Gives g) const { return lit >= g; }
};

const double kStep = 20, kWalk = 8;     // seconds from one room to the next, and how long of it she is seen walking

// The house as it is at a time. Goes forward from where it was asked last, so time running on costs nothing.
class Life {
public:
    const House& at(const std::vector<outside::Event>& told, unsigned revision, double time);
private:
    void hear(const outside::Event& e);
    void step(double time);
    House h;
    unsigned revision = 0;
    size_t next = 0;
    long long steps = -1;
    double first = 0, called = -1e18;
    int target = 0;
    bool fresh = true;
};

int catIn(const House& h, double time);      // 1 to 12, or kOut
int marbleIn(const House& h, double time, double* across = nullptr);   // and how far over the floor, 0 to 1
int rings(const House& h, double time);      // the room whose telephone rings, or 0
int answers(const House& h, double time);    // the room where somebody has picked it up, or 0
int sings(const House& h, double time);      // the room whose part of the tune it is, or 0
double drips(const House& h, double time);   // where the drop is: 3.25 is a quarter of the way down in room 3; 0 for nowhere
bool night(const House& h, double time);

}  // namespace house
