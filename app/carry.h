// Moving house (docs/carry.md): Wib and Wob carry every open window on a plank between them, and
// the pile is what stops them seeing each other.
//
// Windows get weight: they fall, stack, slide when one end is higher, and go off the ends. The
// country they walk through is the desktop's own background (TWibWobBackground::floor).
#ifndef WW_CARRY_H
#define WW_CARRY_H

#define Uses_TEvent
#include <tvision/tv.h>

#include <map>
#include <string>

struct TScreenCell;

namespace carry {

const ushort cmCarry = 9981;

extern void (*heard)(const std::string& what);      // "land X W", "off ahead|behind ID", "bump wib|wob", "see 0|1", "place N", "there"

bool on();
void toggle();
void tick();
bool paint(int y, TScreenCell* row, int width);     // one row of the country; false when nobody is carrying

bool isCommand(const std::string& name);
std::string command(const std::string& name, const std::map<std::string, std::string>& kv);

}  // namespace carry

#endif
