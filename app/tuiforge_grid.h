// A tuiforge render: a directory of three files, one line for each row of the picture.
//   tui.txt  the glyphs, UTF-8
//   tui.fg   the CGA colour of each glyph, one hex digit
//   tui.bg   the CGA colour behind it
// tuiforge_viewer and mycelium_pc draw these; the second paints on top.
#ifndef TUIFORGE_GRID_H
#define TUIFORGE_GRID_H

#define Uses_TView
#define Uses_TWindow
#define Uses_TDrawBuffer
#define Uses_TRect
#include <tvision/tv.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

struct TuiCell {
    std::string glyph {" "};    // one code point
    uchar fg {7}, bg {0};
    void swapColours() { std::swap(fg, bg); }
};

struct TuiGrid {
    enum { width = 80 };
    explicit TuiGrid(int height) : height(height), cells(width * height) {}
    int height;
    std::vector<TuiCell> cells;
    bool loaded {false};

    const TuiCell& at(int row, int col) const { return cells[row * width + col]; }
    TuiCell& at(int row, int col) { return cells[row * width + col]; }
    bool load(const std::string& dir);
    void draw(TView& view) const;       // rows and columns the grid lacks are black
};

// Calls put(cell, text, i) for the cells in turn; it says how many bytes of the text the cell took.
template <class Put>
void eachTuiCell(TuiGrid& g, const std::string& text, Put put) {
    size_t i = 0;
    for (int row = 0; i < text.size() && row < g.height; ++row) {
        for (int col = 0; i < text.size() && text[i] != '\n' && col < g.width;)
            i += text[i] == '\r' ? 1 : put(g.at(row, col++), i);
        i = std::min(text.find('\n', i), text.size() - 1) + 1;
    }
}

inline bool TuiGrid::load(const std::string& dir) {
    std::string text[3];
    const char* const names[] = {"/tui.txt", "/tui.fg", "/tui.bg"};
    for (int k = 0; k < 3; ++k) {
        std::ifstream in(dir + names[k], std::ios::binary);
        text[k].assign(std::istreambuf_iterator<char>(in), {});
        if (text[k].empty()) return false;
    }
    eachTuiCell(*this, text[0], [&](TuiCell& c, size_t i) {
        const uchar lead = text[0][i];
        size_t bytes = lead >> 5 == 6 ? 2 : lead >> 4 == 14 ? 3 : lead >> 3 == 30 ? 4 : 1;
        if (i + bytes > text[0].size()) bytes = 1;
        c.glyph = text[0].substr(i, bytes);
        return bytes;
    });
    for (int k = 1; k < 3; ++k)
        eachTuiCell(*this, text[k], [&](TuiCell& c, size_t i) {
            const char h = text[k][i];
            (k == 1 ? c.fg : c.bg) = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10
                                   : h >= 'A' && h <= 'F' ? h - 'A' + 10 : 0;
            return size_t(1);
        });
    return loaded = true;
}

inline void TuiGrid::draw(TView& view) const {
    TDrawBuffer b;
    for (int y = 0; y < view.size.y; ++y) {
        b.moveChar(0, ' ', TColorAttr(0x07), view.size.x);
        for (int x = 0; y < height && x < std::min<int>(view.size.x, width); ++x) {
            const TuiCell& c = at(y, x);
            if (!c.fg && !c.bg) b.moveChar(x, ' ', TColorAttr(0x07), 1);      // black on black: colour 0x00 is taken for none given, and shows grey
            else b.moveStr(x, c.glyph, TColorAttr(c.bg << 4 | c.fg));
        }
        view.writeLine(0, y, view.size.x, 1, b);
    }
}

// A window that holds a grid at its own size: it moves and zooms, and nothing in it grows.
class TuiGridWindow : public TWindow {
public:
    TuiGridWindow(const TRect& r, const char* title)
        : TWindowInit(&TWindow::initFrame), TWindow(r, title, wnNoNumber) {
        flags = wfMove | wfZoom;
        options |= ofTileable;
    }
protected:
    TRect inside() { TRect r = getExtent(); r.grow(-1, -1); return r; }
};

// width by height in the middle of a desktop, or at its corner when it does not fit.
inline TRect centredOn(const TRect& desk, int width, int height) {
    const int x = desk.a.x + std::max(0, (desk.b.x - desk.a.x - width) / 2);
    const int y = desk.a.y + std::max(0, (desk.b.y - desk.a.y - height) / 2);
    return TRect(x, y, x + width, y + height);
}

#endif
