// Buttons with a big label: eight styles, drawn in cells (`button Play as big slab` in a desk app, docs/desk-apps.md).
// The same pictures as the web page's big.js, but for the letters of `key`.
#pragma once

#include <string>
#include <vector>

namespace big {

struct Look {
    std::string style;             // one of styles(); "" is no big button
    bool arrow = false;            // a slab has one anyway
    int face = -1, ink = -1;       // EGA colours in place of the style's own
};
struct Cell { std::string ch = " "; int ink = 0, paper = -1; };       // paper -1: what is behind shows
struct Picture {
    int w = 0, h = 0;
    std::vector<Cell> cells;
    const Cell& at(int x, int y) const { return cells[(size_t)y * w + x]; }
};

const std::vector<std::string>& styles();
std::vector<std::string> letters(const std::string& style, const std::string& words);      // the label alone, FIGlet's way
Picture draw(const std::string& words, const Look& look, bool pressed = false);            // the same size pressed or not

// The look, or a smaller one when that is too wide; style "" when none fits.
Look fitting(const std::string& words, Look look, int width);

} // namespace big
