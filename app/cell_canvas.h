// A picture made of cells, with a paper colour under each: what a feature draws the floor of the desk
// or a window's inside with, then copies out a row at a time. Colours are the sixteen of EGA.
#ifndef WW_CELL_CANVAS_H
#define WW_CELL_CANVAS_H

#define Uses_TText
#define Uses_TScreenCell
#define Uses_TColorAttr
#include "ega_theme.h"
#include <tvision/tv.h>

#include <string>
#include <vector>

namespace cells {

// f(column, glyph) for each glyph of a line, every one a cell wide.
template <class F> int glyphs(const std::string& text, F&& f) {
    int x = 0;
    for (const char* s = text.c_str(); *s; ++x) {
        const int n = (*s & 0x80) == 0 ? 1 : (*s & 0xE0) == 0xC0 ? 2 : (*s & 0xF0) == 0xE0 ? 3 : 4;
        f(x, std::string(s, n));
        s += n;
    }
    return x;
}
inline int length(const std::string& s) { return glyphs(s, [](int, const std::string&) {}); }

struct Canvas {
    int W, H;
    std::vector<TScreenCell> cells;
    std::vector<unsigned char> back;
    Canvas(int w, int h, int bg) : W(w), H(h), cells((size_t) w * h), back((size_t) w * h, (unsigned char) bg) {}

    void put(int x, int y, const std::string& ch, int fg, int bg = -1) {
        if (x < 0 || y < 0 || x >= W || y >= H) return;
        const size_t i = (size_t) y * W + x;
        if (bg >= 0) back[i] = (unsigned char) bg;
        TText::drawStr(TSpan<TScreenCell>(&cells[i], 1), 0, ch.c_str(), 0, TColorAttr(0));
        cells[i].attribute = TColorAttr(TColor(ww::egaRGB(fg)), TColor(ww::egaRGB(back[i])));
    }
    // Spaces are left alone unless solid; a backquote is a space that is drawn.
    void text(int x, int y, const std::string& s, int fg, int bg = -1, bool solid = false) {
        glyphs(s, [&](int i, const std::string& ch) { if (solid || ch != " ") put(x + i, y, ch == "`" ? " " : ch, fg, bg); });
    }
};

}  // namespace cells

#endif
