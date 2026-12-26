// Windows whose picture is written by another program, and single frames of the whole desk: how a film is made one frame
// at a time, as slowly as it needs, at any size of desk (tools/widefilm.py).
//
//   open_cells path= [title= x= y= w= h=]     a window that shows the cells in a file
//   cells_show                                every such window reads its file again
//   desk_frame file=                          writes what the desk shows, now, to a file
//   desk_cells path=                          the bare desktop behind every window shows the cells in a file; no path: as it was
//
// Both files are the same: two 32-bit numbers, wide and high, then 8 bytes a cell, row by row: the character (32 bits),
// its ink and its paper (8 bits each, EGA 0-15), and 16 bits of nothing. A character of 0 is the right half of a wide one.
#define Uses_TDrawBuffer
#define Uses_TWindow
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TScreen
#define Uses_TColorAttr
#define Uses_TText
#include "art_view.h"

#include "command_params.h"
#include "desk_feature.h"
#include "ega_theme.h"
#include "screen_text.h"
#include "wibwob_background.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

using KV = std::map<std::string, std::string>;
struct FileCell { uint32_t glyph; uint8_t ink, paper; uint16_t none; };
struct Picture { int32_t w = 0, h = 0; std::vector<FileCell> cells; };
const int kMostSide = 2000;

bool readCells(const std::string& path, Picture& p) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    int32_t size[2] = {0, 0};
    bool ok = std::fread(size, 4, 2, f) == 2 && size[0] > 0 && size[1] > 0 && size[0] <= kMostSide && size[1] <= kMostSide;
    if (ok) {
        std::vector<FileCell> cells((size_t)size[0] * size[1]);
        ok = std::fread(cells.data(), sizeof(FileCell), cells.size(), f) == cells.size();
        if (ok) { p.w = size[0]; p.h = size[1]; p.cells = std::move(cells); }
    }
    std::fclose(f);
    return ok;
}

std::string utf8(uint32_t c) {
    std::string s;
    if (c < 0x20) return " ";
    if (c < 0x80) s += (char)c;
    else if (c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 63)); }
    else if (c < 0x10000) { s += (char)(0xE0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
    else { s += (char)(0xF0 | (c >> 18 & 7)); s += (char)(0x80 | (c >> 12 & 63)); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
    return s;
}

uint32_t codepoint(const std::string& s) {
    if (s.empty()) return 0;
    const unsigned char a = (unsigned char)s[0];
    const int more = a >= 0xF0 ? 3 : a >= 0xE0 ? 2 : a >= 0xC0 ? 1 : 0;
    uint32_t c = more == 3 ? a & 7 : more == 2 ? a & 15 : more == 1 ? a & 31 : a;
    for (int i = 1; i <= more && i < (int)s.size(); ++i) c = c << 6 | ((unsigned char)s[i] & 63);
    return c;
}

const uint32_t kEga[16] = {0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
                           0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff};

// The nearest of the sixteen; a colour that is one of them is itself.
uint8_t ega(TColor c, bool ink) {
    if (c.isBIOS()) return (uint8_t)(c.asBIOS() & 15);
    if (c.isDefault()) return ink ? 7 : 0;
    const uint32_t v = c.isRGB() ? c.asRGB() : TColorConversion::XTerm256toRGB(c.asXTerm());
    int best = 0;
    long least = 1L << 30;
    for (int i = 0; i < 16; ++i) {
        const long r = (long)(kEga[i] >> 16) - (long)(v >> 16 & 255), g = (long)(kEga[i] >> 8 & 255) - (long)(v >> 8 & 255), b = (long)(kEga[i] & 255) - (long)(v & 255);
        const long d = r * r + g * g + b * b;
        if (d < least) { least = d; best = i; }
    }
    return (uint8_t)best;
}

class TCellsView : public TArtView {
public:
    TCellsView(const TRect& r, const std::string& p) : TArtView(r, "cells", 1000), path(p) { load(); }
    bool load() { return readCells(path, picture); }
    std::string describeState() const override { return "a picture from outside, " + std::to_string(picture.w) + " by " + std::to_string(picture.h); }
    void draw() override {
        for (int y = 0; y < size.y; ++y) {
            TDrawBuffer b;
            b.moveChar(0, ' ', TColorAttr(TColorBIOS(7), TColorBIOS(0)), size.x);
            for (int x = 0; y < picture.h && x < size.x && x < picture.w; ++x) {
                const FileCell& c = picture.cells[(size_t)y * picture.w + x];
                if (c.glyph) b.moveStr((ushort)x, utf8(c.glyph), TColorAttr(TColorBIOS(c.ink & 15), TColorBIOS(c.paper & 15)));
            }
            writeLine(0, y, size.x, 1, b);
        }
    }
    const std::string path;
protected:
    void step() override {}
    void restart() override {}
private:
    Picture picture;
};

class TCellsWindow : public TTileWindow, public ww::AnyColour {
public:
    WW_COLOUR_PALETTE_OVERRIDE
    TCellsWindow(const TRect& r, const char* title, const std::string& path) : TWindowInit(&TWindow::initFrame), TTileWindow(r, title) {
        insert(view = new TCellsView(inside(), path));
    }
    void sizeLimits(TPoint& lo, TPoint& hi) override { TWindow::sizeLimits(lo, hi); lo = TPoint{4, 3}; hi = TPoint{kMostSide, kMostSide}; }
    TCellsView* view;
};

bool matches(TWindow* w) { return dynamic_cast<TCellsWindow*>(w) != nullptr; }

const char* spawn(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    const std::string path = p.str("path");
    Picture first;
    if (path.empty() || !readCells(path, first)) return "err path is a file of cells that can be read";
    TRect r;
    if (!p.bounds(r)) r = TRect(0, 0, first.w + 2, first.h + 2);
    ww::deskInsert(app, new TCellsWindow(r, p.str("title", "cells").c_str(), path));
    return nullptr;
}

void showOne(TView* v, void*) { if (auto* w = dynamic_cast<TCellsWindow*>(v)) if (w->view->load()) w->view->drawView(); }

std::string frame(const std::string& path) {
    if (path.empty()) return "err missing file";
    const int32_t size[2] = {TScreen::screenWidth, TScreen::screenHeight};
    std::vector<FileCell> out((size_t)size[0] * size[1]);
    ww::featuresScreenShow();
    for (size_t i = 0; i < out.size(); ++i) {
        const TScreenCell& c = TScreen::screenBuffer[i];
        out[i] = {c.character.isWideCharTrail() ? 0 : codepoint(ww::cellText(c)), ega(c.attribute.getForeground(), true), ega(c.attribute.getBackground(), false), 0};
        if (c.attribute.getStyle() & slReverse) std::swap(out[i].ink, out[i].paper);
    }
    ww::featuresScreenLift();
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return "err cannot write " + path;
    const bool ok = std::fwrite(size, 4, 2, f) == 2 && std::fwrite(out.data(), sizeof(FileCell), out.size(), f) == out.size();
    return std::fclose(f) == 0 && ok ? "ok" : "err cannot write " + path;
}

// The bare desktop: a picture from a file, over whatever the desktop would have drawn there.
Picture g_ground;
bool (*g_floorBefore)(int, TScreenCell*, int) = nullptr;

bool paintGround(int y, TScreenCell* row, int width) {
    if (g_ground.cells.empty()) return g_floorBefore && g_floorBefore(y, row, width);
    for (int x = 0; x < width; ++x) {
        const FileCell c = x < g_ground.w && y < g_ground.h ? g_ground.cells[(size_t)y * g_ground.w + x] : FileCell{' ', 7, 0, 0};
        row[x] = TScreenCell {};
        TText::drawStr(TSpan<TScreenCell>(&row[x], 1), 0, utf8(c.glyph ? c.glyph : ' '), 0, TColorAttr(TColorBIOS(c.ink & 15), TColorBIOS(c.paper & 15)));
    }
    return true;
}

std::string ground(const std::string& path) {
    Picture p;
    if (!path.empty() && !readCells(path, p)) return "err path is a file of cells that can be read";
    g_ground = std::move(p);
    if (TWibWobBackground::floor != paintGround) {
        g_floorBefore = TWibWobBackground::floor;
        TWibWobBackground::floor = paintGround;
    }
    TProgram::deskTop->background->drawView();
    return "ok";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    if (name == "open_cells") { const char* err = spawn(app, kv); return err ? err : "ok"; }
    if (name == "cells_show") { TProgram::deskTop->forEach(showOne, nullptr); return "ok"; }
    if (name == "desk_frame") return frame(Params(kv).str("file"));
    if (name == "desk_cells") return ground(Params(kv).str("path"));
    *handled = false;
    return "";
}

}  // namespace

WW_DESK_FEATURE(cells_window) {
    f.commands = {
        {"open_cells", "Open a window that shows a file of cells another program writes: path= [title= x= y= w= h=]", false},
        {"cells_show", "Every window of cells reads its file again", false},
        {"desk_frame", "Write what the desk shows now, sprites and layers included, as a file of cells: file=", false},
        {"desk_cells", "The bare desktop behind the windows shows a file of cells: path= (no path: as it was)", false},
    };
    f.exec = exec;
    f.says = [](const std::string&, const KV&) { return std::string(); };
    f.windowTypes = {{"cells", spawn, matches, nullptr, 82, 27}};
}
