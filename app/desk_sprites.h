// Desk sprites: text figures drawn in front of the desk, clipped to window interiors, so a figure can
// stand inside one window, walk off its edge and arrive in another. docs/desk-sprites.md.
#ifndef DESK_SPRITES_H
#define DESK_SPRITES_H

#include <functional>
#include <map>
#include <string>
#include <vector>

class TWindow;
struct TScreenCell;

namespace sprites {

// Set by the app: a window for an id from get_state, or nullptr.
extern std::function<TWindow*(const std::string&)> findWindow;

// IPC commands sprite, sprite_clear, sprite_state. Returns JSON or "err ...".
std::string command(const std::string& name, const std::map<std::string, std::string>& kv);

// Call once before the screen starts: asks the terminal for its 16 colours (OSC 4) and sets WWDOS_TERM_PALETTE,
// unless the variable is already set or there is no terminal. Waits at most 300 ms.
void readTermPalette();
// "terminal": the 16 colours came from the terminal or the variable. "ega": the EGA table stands in for them.
const char* paletteSource();

// A layer of loose cells drawn behind the sprites, in front of every window (app/wild.cpp uses it). The provider
// fills the cells in desk coordinates each time the desk is laid out; it decides itself what is hidden.
struct LayerCell {
    int x, y;
    std::string ch;
    int fg = 7, bg = -1;        // as for a sprite; bg -1 takes what is under the cell
    std::string expect;         // when set: draw ch only while the cell underneath still shows this character
};
extern std::function<void(std::vector<LayerCell>&)> layer;
// The screen as it is without sprites and layer (screen rows and columns). It copies the screen: call it once and
// keep the reference while reading.
const std::vector<TScreenCell>& underneath();

void layout();   // place every sprite now (call after the windows moved, e.g. a pan step)
void tick();     // advance moves and frame cycles; call from idle

}  // namespace sprites

#endif
