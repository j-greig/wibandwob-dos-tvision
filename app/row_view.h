// A view that shows rows of text, and the grid to compose them on. For windows whose picture is a few
// characters that seldom change: show() draws only when the rows differ from the ones on the desk.
#pragma once

#define Uses_TDrawBuffer
#define Uses_TView
#include <tvision/tv.h>

#include <algorithm>
#include <string>
#include <vector>

#include "ega_theme.h"

namespace ww {

// A UTF-8 string as characters of one cell; a mark of no width stays with the character before it.
inline std::vector<std::string> cellsOf(const std::string& s) {
    std::vector<std::string> out;
    for (size_t p = 0; p < s.size();) {
        size_t n = 1;
        while (p + n < s.size() && ((unsigned char)s[p + n] & 0xC0) == 0x80) ++n;
        const std::string one = s.substr(p, n);
        if (!out.empty() && strwidth(one.c_str()) == 0) out.back() += one;
        else out.push_back(one);
        p += n;
    }
    return out;
}

struct Grid {
    int w, h;
    std::vector<std::vector<std::string>> cells;
    Grid(int cols, int rows) : w(std::max(0, cols)), h(std::max(0, rows)), cells((size_t)h, std::vector<std::string>((size_t)w, " ")) {}
    void put(int x, int y, const std::string& text) {   // what falls outside is left out
        if (y < 0 || y >= h) return;
        for (const auto& c : cellsOf(text)) {
            if (x >= 0 && x < w) cells[(size_t)y][(size_t)x] = c;
            ++x;
        }
    }
    void centre(int y, const std::string& text) { put((w - (int)cellsOf(text).size()) / 2, y, text); }
    std::vector<std::string> rows() const {
        std::vector<std::string> out;
        for (const auto& row : cells) {
            std::string s;
            for (const auto& c : row) s += c;
            while (!s.empty() && s.back() == ' ') s.pop_back();
            out.push_back(s);
        }
        return out;
    }
};

class TRowView : public TView {
public:
    explicit TRowView(const TRect& r) : TView(r) { growMode = gfGrowHiX | gfGrowHiY; }
    void show(const std::vector<std::string>& now) {
        if (now == rows) return;
        rows = now;
        drawView();
    }
    void draw() override {
        TColorAttr a(TColorBIOS(7), TColorBIOS(0));
        contentAttr(this, 15, a);
        TDrawBuffer b;
        for (int y = 0; y < size.y; ++y) {
            b.moveChar(0, ' ', a, size.x);
            if (y < (int)rows.size()) b.moveStr(0, rows[(size_t)y].c_str(), a, size.x);
            writeLine(0, y, size.x, 1, b);
        }
    }
    std::vector<std::string> rows;
};

}  // namespace ww
