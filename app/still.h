// Stand still very fast (docs/still.md): nothing on the floor of the desk moves while you can see it.
// What a window has covered is somewhere else once the window has gone by.
#ifndef WW_STILL_H
#define WW_STILL_H

#define Uses_TEvent
#define Uses_TRect
#include <tvision/tv.h>

#include <map>
#include <string>

struct TScreenCell;
class TWindow;

namespace still {

const ushort cmStill = 9983;

extern void (*heard)(const std::string& what);      // "change CELLS COLUMN", "there N NAME", "bus", "shut", "open"

bool on();
void toggle();
void tick();
bool paint(int y, TScreenCell* row, int width);     // one row of the floor; false when it is off

TWindow* createBus(const TRect& bounds);
bool isBus(TWindow* w);

bool isCommand(const std::string& name);
std::string command(const std::string& name, const std::map<std::string, std::string>& kv);

}  // namespace still

#endif
