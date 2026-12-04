// Desk sprites: text figures drawn in front of the desk, clipped to window interiors, so a figure can
// stand inside one window, walk off its edge and arrive in another. docs/desk-sprites.md.
#ifndef DESK_SPRITES_H
#define DESK_SPRITES_H

#include <functional>
#include <map>
#include <string>

class TWindow;

namespace sprites {

// Set by the app: a window for an id from get_state, or nullptr.
extern std::function<TWindow*(const std::string&)> findWindow;

// IPC commands sprite, sprite_clear, sprite_state. Returns JSON or "err ...".
std::string command(const std::string& name, const std::map<std::string, std::string>& kv);

void layout();   // place every sprite now (call after the windows moved, e.g. a pan step)
void tick();     // advance moves and frame cycles; call from idle

}  // namespace sprites

#endif
