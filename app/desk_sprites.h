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
class TColorRGB;

namespace sprites {

// Set by the app: a window for an id from get_state, or nullptr.
extern std::function<TWindow*(const std::string&)> findWindow;

// IPC commands sprite, sprite_clear, sprite_state. Returns JSON or "err ...".
std::string command(const std::string& name, const std::map<std::string, std::string>& kv);

// The sprite Scramble is while she walks the desk (warm_spot.cpp). She goes where she likes: nobody's layout.
const char* const kScramble = "scramble-on-the-desk";

// Set by a feature whose windows show something of their own that no figure may stand in front of (desk_ahead.cpp).
// A sprite with front=1 still does.
extern bool (*covers)(TWindow* w);

// Call once before the screen starts: asks the terminal for its 16 colours (OSC 4) and sets WWDOS_TERM_PALETTE,
// unless the variable is already set or there is no terminal. Waits at most 300 ms.
void readTermPalette();
// "terminal": the 16 colours came from the terminal or the variable. "ega": the EGA table stands in for them.
const char* paletteSource();

// What the terminal shows behind a glyph drawn in the place of cell: the cell's background, or for a shade glyph
// (░ ▒ ▓ █) the mix of its two colours. false when the colour has no RGB value.
bool backgroundUnder(const TScreenCell& cell, TColorRGB& out);

// Layers of loose cells drawn behind the sprites, in front of every window (wild.cpp, pour.cpp, desk_string.cpp). A
// provider adds its cells, in desk coordinates, each time the desk is laid out; it decides itself what is hidden.
struct LayerCell {
    int x, y;
    std::string ch;
    int fg = 7, bg = -1;        // as for a sprite; bg -1 takes what is under the cell
    std::string expect;         // when set: draw ch only while the cell underneath still shows this character
};
using Layer = std::function<void(std::vector<LayerCell>&)>;
void layerOn(const std::string& name, Layer draw);     // one for each name; on again replaces it
void layerOff(const std::string& name);
bool size(const std::string& name, int& w, int& h);    // of a sprite's first frame; false when there is none
// The screen as it is without sprites and layer (screen rows and columns). It copies the screen: call it once and
// keep the reference while reading.
const std::vector<TScreenCell>& underneath();
void again();    // what is under them has changed: takes its colours afresh

void layout();   // place every sprite now (call after the windows moved, e.g. a pan step)
void tick();     // advance moves and frame cycles; call from idle

}  // namespace sprites

#endif
