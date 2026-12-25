// A sun over the desktop (docs/sun.md): every window casts a shadow that swings and stretches with
// the hour, and whoever is on the floor has to live with it.
//
// The floor is the desktop's own background (wibwob_background.cpp asks paint() for it), so windows
// always cover it. The shade is worked out from the windows as they stand: nothing is stored.
#ifndef WW_SUN_H
#define WW_SUN_H

#define Uses_TEvent
#include <tvision/tv.h>

#include <map>
#include <string>

struct TScreenCell;

namespace sun {

const ushort cmSun = 9980;

extern void (*heard)(const std::string& what);      // "up", "down", "drip N", "home N", "gone", "cat X"

bool on();
void toggle();
void tick();
bool paint(int y, TScreenCell* row, int width);     // one row of the floor; false when the sun is off

bool isCommand(const std::string& name);
std::string command(const std::string& name, const std::map<std::string, std::string>& kv);

}  // namespace sun

#endif
