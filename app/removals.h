// Pass the kitchen (docs/removals.md): a house where every room is a window, and nobody gets up. Whoever wants a room
// asks for it, and it is carried over to them.
#ifndef WW_REMOVALS_H
#define WW_REMOVALS_H

#include <string>

struct TScreenCell;

namespace removals {

extern void (*heardOutside)(const std::string& what);   // "shot ...", "lift ROOM SIZE", "dock ROOM SIZE", "say WHO TEXT", "pass THING", "shape NAME"
bool paint(int y, TScreenCell* row, int width);         // one row of the floor; false when it is off

}  // namespace removals

#endif
