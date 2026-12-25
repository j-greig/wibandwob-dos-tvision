// Breathe in (docs/dive.md): Wib and Wob go down into the sea in a window full of air.
//
// Air keeps Boyle's law: ten metres down there is half as much room, twenty down a third. What they
// say has to fit in the room, so the deeper it goes the fewer of their words are left.
#ifndef WW_DIVE_H
#define WW_DIVE_H

#define Uses_TEvent
#define Uses_TRect
#include <tvision/tv.h>

#include <map>
#include <string>
#include <vector>

struct TScreenCell;
class TWindow;

namespace dive {

const ushort cmDive = 9982;

extern void (*heard)(const std::string& what);      // "metres N" every ten, "lose|find wib|wob WORD", "there N"

bool on();
void toggle();
void tick();
bool paint(int y, TScreenCell* row, int width);     // one row of the sea; false when nobody is in it

// A sentence with only its most important n words, still in order. keep names the words that go last,
// the very last first; the rest go by how little a sentence misses them.
std::string fewer(const std::string& sentence, size_t n, const std::string& keep = "");
// As many of its words as wrap into this many columns and rows.
std::vector<std::string> fit(const std::string& sentence, int columns, int rows, const std::string& keep = "");

TWindow* createRoom(const TRect& bounds);
bool isRoom(TWindow* w);

bool isCommand(const std::string& name);
std::string command(const std::string& name, const std::map<std::string, std::string>& kv);

}  // namespace dive

#endif
