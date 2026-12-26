// What the Gap (crossing.cpp) needs of Scramble's walks (warm_spot.cpp). There is one of her: while she is on another
// desk she is not on this one.
#pragma once

namespace warm {

bool on();                      // the warm spot is running (WWDOS_WARM)
double warmest();               // warmth of the warmest window, 0 to 100
bool catRests();                // here and lying down, or not out at all: she could get up and go
bool catLeaving();
bool catGone();                 // she has walked off this desk since catLeaves
void catElsewhere(bool away);   // true: she is on another desk, or between two
void catLeaves(bool right);     // she gets up and walks off that edge
void catComes(bool right);      // she walks in from that edge, to the warm spot

}  // namespace warm
