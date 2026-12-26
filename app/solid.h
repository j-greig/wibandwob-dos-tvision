// Solid windows: no two of them stand in the same place, so one that comes pushes the others along. docs/solid.md.
#pragma once

#include <string>

class TWindow;

namespace solid {

// Makes room after windows have changed. Called on every idle pass and event; a feature that moves windows itself calls
// it after each move, so that no frame shows one window half over another.
// byHand: in an event, where a change belongs to whoever made the event; otherwise it is the desk's own.
void settle(bool byHand = false);

// True for a window that was pushed in the last second: its move belongs to the step of whoever pushed it (desk undo).
bool pushedLately(const std::string& id);
// True once after w was pushed. A window on its way somewhere gives that up when it is pushed (desk_glide.cpp), or two
// that want the same place would take it from each other for ever.
bool gaveWay(TWindow* w);

}  // namespace solid
