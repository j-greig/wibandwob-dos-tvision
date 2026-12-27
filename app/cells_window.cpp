// Windows whose picture is written by another program, and single frames of the whole desk: how a film is made one frame
// at a time, as slowly as it needs, at any size of desk (tools/widefilm.py).
//
//   open_cells path= [title= x= y= w= h=]     a window that shows the cells in a file
//   cells_show                                every such window reads its file again
//   desk_frame file= [caret=1]                  writes what the desk shows, now, to a file
//   desk_layers file= [of=w1,w2]              the same in layers: what is behind the windows on their way, then each window
//                                             from the lowest of them up, so a painter can put them between the cells
//   desk_cells path=                          the bare desktop behind every window shows the cells in a file; no path: as it was
//
// Both files are the same: two 32-bit numbers, wide and high, then 8 bytes a cell, row by row: the character (32 bits),
// its ink and its paper (8 bits each, EGA 0-15), and 16 bits of nothing. A character of 0 is the right half of a wide one.
// With more colours than the sixteen (land, docs/land.md), ink and paper out of 256 are in those 16 bits, low byte ink, and
// after the cells come the letters "P256" and 256 times red, green, blue. A reader that knows only the sixteen still works.
// desk_frame writes such a file; open_cells and desk_cells show one. desk_layers writes one after the other, each with the same table.
#define Uses_TDrawBuffer
#define Uses_TWindow
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TScreen
#define Uses_TColorAttr
#define Uses_TText
#include "art_view.h"

#include "command_params.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "desk_sprites.h"
#include "desk_windows.h"
#include "core/json_utils.h"
#include "ega_theme.h"
#include "screen_text.h"
#include "wibwob_background.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

using KV = std::map<std::string, std::string>;
struct FileCell { uint32_t glyph; uint8_t ink, paper; uint16_t none; };
struct Picture { int32_t w = 0, h = 0; std::vector<FileCell> cells; std::vector<uint32_t> colours; };      // colours: of the 256, if it needs them
const int kMostSide = 2000;

bool readCells(const std::string& path, Picture& p) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    int32_t size[2] = {0, 0};
    bool ok = std::fread(size, 4, 2, f) == 2 && size[0] > 0 && size[1] > 0 && size[0] <= kMostSide && size[1] <= kMostSide;
    if (ok) {
        std::vector<FileCell> cells((size_t)size[0] * size[1]);
        ok = std::fread(cells.data(), sizeof(FileCell), cells.size(), f) == cells.size();
        if (ok) {
            p.w = size[0]; p.h = size[1]; p.cells = std::move(cells); p.colours.clear();
            uint8_t tail[4 + 256 * 3];
            if (std::fread(tail, 1, sizeof tail, f) == sizeof tail && !std::memcmp(tail, "P256", 4))
                for (int i = 0; i < 256; ++i) p.colours.push_back((uint32_t)tail[4 + i * 3] << 16 | (uint32_t)tail[5 + i * 3] << 8 | tail[6 + i * 3]);
        }
    }
    std::fclose(f);
    return ok;
}

TColorAttr attrOf(const Picture& p, const FileCell& c) {
    if (p.colours.empty()) return TColorAttr(TColorBIOS(c.ink & 15), TColorBIOS(c.paper & 15));
    auto of = [&](int n) { return n < 16 && p.colours[n] == ((uint32_t)ww::egaRGB(n) & 0xFFFFFF) ? TColor(TColorBIOS(n)) : TColor(TColorRGB(p.colours[n])); };
    return TColorAttr(of(c.none & 255), of(c.none >> 8));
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
                if (c.glyph) b.moveStr((ushort)x, utf8(c.glyph), attrOf(picture, c));
            }
            writeLine(0, y, size.x, 1, b);
        }
    }
    int wide() const { return picture.w; }
    int high() const { return picture.h; }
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
    void toFit() {                              // as large as its picture
        TRect r = getBounds();
        r.b = {r.a.x + view->wide() + 2, r.a.y + view->high() + 2};
        if (fit && r != getBounds()) { TPoint lo, hi; sizeLimits(lo, hi); r.b.x = r.a.x + std::max((int)lo.x, r.b.x - r.a.x); r.b.y = r.a.y + std::max((int)lo.y, r.b.y - r.a.y); changeBounds(r); }
    }
    TCellsView* view;
    bool fit = false;
};

bool matches(TWindow* w) { return dynamic_cast<TCellsWindow*>(w) != nullptr; }

const char* spawn(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    const std::string path = p.str("path");
    Picture first;
    if (path.empty() || !readCells(path, first)) return "err path is a file of cells that can be read";
    TRect r;
    if (!p.bounds(r)) { r = TRect(0, 0, p.wide(first.w + 2), p.high(first.h + 2)); r.move(p.num("x"), p.num("y")); }
    auto* w = new TCellsWindow(r, p.str("title", "cells").c_str(), path);
    w->fit = p.on("fit");
    ww::deskInsert(app, w);
    return nullptr;
}

void showOne(TView* v, void*) { if (auto* w = dynamic_cast<TCellsWindow*>(v)) if (w->view->load()) { w->toFit(); w->view->drawView(); } }

FileCell fileCell(const TScreenCell& c) {
    FileCell out = {c.character.isWideCharTrail() ? 0 : codepoint(ww::cellText(c)), ww::ega(c.attribute.getForeground(), true), ww::ega(c.attribute.getBackground(), false), 0};
    if (c.attribute.getStyle() & slReverse) std::swap(out.ink, out.paper);
    return out;
}

// The colours of what is written, as numbers from one table of at most 256, the sixteen first.
struct Colours {
    std::map<uint32_t, uint8_t> number;
    std::vector<uint32_t> table;

    Colours() { for (int i = 0; i < 16; ++i) { table.push_back((uint32_t)ww::egaRGB(i) & 0xFFFFFF); number.insert({table.back(), (uint8_t)i}); } }
    uint8_t of(uint32_t v) {
        const auto known = number.find(v);
        if (known != number.end()) return known->second;
        uint8_t n = (uint8_t)table.size();
        if (table.size() < 256) table.push_back(v);
        else {
            long least = 1L << 30;
            for (int i = 0; i < 256; ++i) {
                const long r = (long)(table[i] >> 16) - (long)(v >> 16), g = (long)(table[i] >> 8 & 255) - (long)(v >> 8 & 255), b = (long)(table[i] & 255) - (long)(v & 255);
                if (r * r + g * g + b * b < least) { least = r * r + g * g + b * b; n = (uint8_t)i; }
            }
        }
        number[v] = n;
        return n;
    }
    FileCell cell(const TScreenCell& s) {
        auto rgb = [](TColor c, uint8_t near) { return c.isRGB() ? (uint32_t)c.asRGB() & 0xFFFFFF : (uint32_t)ww::egaRGB(near) & 0xFFFFFF; };
        FileCell c = fileCell(s);
        const TColorAttr a = s.attribute;
        const bool turned = a.getStyle() & slReverse;       // fileCell has turned ink and paper round already
        uint8_t ink = of(rgb(a.getForeground(), turned ? c.paper : c.ink)), paper = of(rgb(a.getBackground(), turned ? c.ink : c.paper));
        if (turned) std::swap(ink, paper);
        c.none = (uint16_t)(ink | paper << 8);
        return c;
    }
    void give(Picture& p) const {                           // the table, when the sixteen were not enough
        if (table.size() > 16) { p.colours = table; p.colours.resize(256); }
        else for (FileCell& c : p.cells) c.none = 0;
    }
};

// bare: the screen buffer as it is, without the layers that go over it.
Picture screenNow(bool bare, Colours& colours) {
    Picture p;
    p.w = TScreen::screenWidth;
    p.h = TScreen::screenHeight;
    p.cells.resize((size_t)p.w * p.h);
    if (!bare) ww::featuresScreenShow();
    for (size_t i = 0; i < p.cells.size(); ++i) p.cells[i] = colours.cell(TScreen::screenBuffer[i]);
    if (!bare) ww::featuresScreenLift();
    return p;
}

// The terminal draws the caret, so no buffer has it. Half a second there, half a second not, by the desk's clock.
void addCaret(Picture& p) {
    TView* v = TProgram::application;
    for (;;) {
        TGroup* g = dynamic_cast<TGroup*>(v);
        if (!g || !g->current) break;
        v = g->current;
    }
    const auto half = std::chrono::duration_cast<std::chrono::milliseconds>(ww::Clock::now().time_since_epoch()).count() / 500;
    if (!v || !(v->state & sfCursorVis) || !v->getState(sfFocused) || half % 2) return;
    if (v->cursor.x < 0 || v->cursor.y < 0 || v->cursor.x >= v->size.x || v->cursor.y >= v->size.y) return;
    const TPoint at = v->makeGlobal(v->cursor);
    if (at.x < 0 || at.y < 0 || at.x >= p.w || at.y >= p.h) return;
    FileCell& c = p.cells[(size_t)at.y * p.w + at.x];
    if (c.glyph == ' ' || c.glyph == 0) c.glyph = '_';
    else { std::swap(c.ink, c.paper); c.none = (uint16_t)(c.none >> 8 | c.none << 8); }
}

std::string write(const std::string& path, const std::vector<Picture>& all) {      // one after the other
    if (path.empty()) return "err missing file";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return "err cannot write " + path;
    bool ok = true;
    for (const Picture& p : all) {
        const int32_t size[2] = {p.w, p.h};
        ok = ok && std::fwrite(size, 4, 2, f) == 2 && std::fwrite(p.cells.data(), sizeof(FileCell), p.cells.size(), f) == p.cells.size();
        if (ok && !p.colours.empty()) {
            std::vector<uint8_t> tail = {'P', '2', '5', '6'};
            for (uint32_t v : p.colours) for (int shift : {16, 8, 0}) tail.push_back((uint8_t)(v >> shift));
            ok = std::fwrite(tail.data(), 1, tail.size(), f) == tail.size();
        }
    }
    return std::fclose(f) == 0 && ok ? "ok" : "err cannot write " + path;
}

const uint32_t kClear = 0xFFFFFFFF;          // a cell of a layer that shows what is under it

// The first picture is the desk without the lowest window that is named (or on its way) and all that is in front of it;
// then each of those windows, from the back to the front; last what is over them all: sprites, weather, pointers.
std::string layers(TWwdosApp& app, const std::string& path, const std::string& of) {
    TDeskTop* desk = TProgram::deskTop;
    std::vector<TWindow*> wins;
    for (TWindow* w : ww::deskWindows()) if (w->state & sfVisible) wins.insert(wins.begin(), w);      // the back one first
    size_t from = wins.size();
    for (size_t i = wins.size(); i-- > 0;) {
        double x, y;
        if (of.empty() ? ww::betweenCells(wins[i], x, y) : ("," + of + ",").find("," + ww::deskIdOf(app, wins[i]) + ",") != std::string::npos) from = i;
    }
    Colours colours;
    std::vector<Picture> all = {screenNow(false, colours)};
    std::string said = "{\"layers\":[";
    if (from < wins.size()) {
        if (!desk->buffer || desk->lockFlag) return "err the desk is busy drawing";
        const Picture whole = all[0];
        const size_t n = (size_t)desk->size.x * desk->size.y;
        auto onDesk = [&](Picture& p, const TScreenCell* cells) {       // the desktop's part of the screen, from its own buffer
            for (int y = 0; y < desk->size.y; ++y) for (int x = 0; x < desk->size.x; ++x)
                p.cells[(size_t)(y + desk->origin.y) * p.w + x + desk->origin.x] = colours.cell(cells[(size_t)y * desk->size.x + x]);
        };
        const std::vector<TScreenCell> before(desk->buffer, desk->buffer + n);
        Picture plain = whole;                // with every window, and nothing over them
        ++desk->lockFlag;                     // it draws into its buffer and no further, as in glass.cpp
        desk->redraw();
        onDesk(plain, desk->buffer);
        for (size_t i = from; i < wins.size(); ++i) wins[i]->state &= ~sfVisible;
        desk->redraw();
        onDesk(all[0], desk->buffer);
        for (size_t i = from; i < wins.size(); ++i) {
            TWindow* w = wins[i];
            w->state |= sfVisible;
            w->drawView();
            Picture p;
            p.w = w->size.x;
            p.h = w->size.y;
            for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w; ++x) {
                const int dx = w->origin.x + x, dy = w->origin.y + y;
                const bool on = dx >= 0 && dy >= 0 && dx < desk->size.x && dy < desk->size.y;
                p.cells.push_back(w->buffer ? colours.cell(w->buffer[(size_t)y * w->size.x + x]) : on ? colours.cell(desk->buffer[(size_t)dy * desk->size.x + dx]) : FileCell{' ', 7, 0, 7});
            }
            all.push_back(std::move(p));
            double x = w->origin.x, y = w->origin.y;
            ww::betweenCells(w, x, y);
            char at[96];
            std::snprintf(at, sizeof at, ",\"x\":%.4f,\"y\":%.4f", x + desk->origin.x, y + desk->origin.y);
            said += (said.back() == '[' ? "" : ",") + ("{\"id\":" + json_quote(ww::deskIdOf(app, w))) + at + ",\"w\":" + std::to_string(w->size.x) +
                    ",\"h\":" + std::to_string(w->size.y) + ",\"shadow\":" + (w->state & sfShadow ? "true" : "false") + "}";
        }
        --desk->lockFlag;
        std::copy(before.begin(), before.end(), desk->buffer);
        Picture over = whole;
        // A bubble's white cell over a white window looks the same as the window and is over it all the same.
        std::vector<bool> stands(over.cells.size());
        for (TView* v = TProgram::application->first(); v && v != desk; v = v->nextView())
            if (v->state & sfVisible) for (int y = std::max(0, (int)v->origin.y); y < std::min(over.h, v->origin.y + v->size.y); ++y)
                for (int x = std::max(0, (int)v->origin.x); x < std::min(over.w, v->origin.x + v->size.x); ++x) stands[(size_t)y * over.w + x] = true;
        for (size_t i = 0; i < over.cells.size(); ++i) if (!stands[i] && !std::memcmp(&whole.cells[i], &plain.cells[i], sizeof(FileCell))) over.cells[i] = {kClear, 0, 0, 0};
        for (size_t i = from; i < wins.size(); ++i) {     // a window's own sprites go where it goes, to the pixel
            Picture p;
            for (const auto& b : sprites::bound()) {
                if (b.win != wins[i] || b.x < 0 || b.y < 0 || b.x >= over.w || b.y >= over.h) continue;
                if (p.cells.empty()) { p.w = over.w; p.h = over.h; p.cells.assign(over.cells.size(), {kClear, 0, 0, 0}); }
                std::swap(p.cells[(size_t)b.y * p.w + b.x], over.cells[(size_t)b.y * p.w + b.x]);
            }
            if (p.cells.empty()) continue;
            double x = wins[i]->origin.x, y = wins[i]->origin.y;
            ww::betweenCells(wins[i], x, y);
            char at[160];
            std::snprintf(at, sizeof at, ",\"x\":%.4f,\"y\":%.4f,\"w\":%d,\"h\":%d,\"shadow\":false,\"sprites\":true}", x - wins[i]->origin.x, y - wins[i]->origin.y, p.w, p.h);
            said += ",{\"id\":" + json_quote(ww::deskIdOf(app, wins[i])) + at;
            all.push_back(std::move(p));
        }
        all.push_back(std::move(over));
    }
    for (Picture& p : all) colours.give(p);
    const std::string wrote = write(path, all);
    return wrote == "ok" ? said + "]}" : wrote;
}

// The bare desktop: a picture from a file, over whatever the desktop would have drawn there.
Picture g_ground;
bool (*g_floorBefore)(int, TScreenCell*, int) = nullptr;

bool paintGround(int y, TScreenCell* row, int width) {
    if (g_ground.cells.empty()) return g_floorBefore && g_floorBefore(y, row, width);
    for (int x = 0; x < width; ++x) {
        const bool in = x < g_ground.w && y < g_ground.h;
        const FileCell c = in ? g_ground.cells[(size_t)y * g_ground.w + x] : FileCell{' ', 7, 0, 0};
        if (!c.glyph && x && row[x].character.isWideCharTrail()) continue;      // the wide character before it wrote this cell
        row[x] = TScreenCell {};
        if (x + 1 < width) row[x + 1] = TScreenCell {};
        TText::drawStr(TSpan<TScreenCell>(&row[x], std::min(2, width - x)), 0, utf8(c.glyph ? c.glyph : ' '), 0, in ? attrOf(g_ground, c) : TColorAttr(TColorBIOS(7), TColorBIOS(0)));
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
    if (name == "desk_frame") {
        const Params q(kv);
        Colours colours;
        Picture now = screenNow(q.num("bare", 0) != 0, colours);
        colours.give(now);
        if (q.num("caret", 0) != 0) addCaret(now);
        return write(q.str("file"), {now});
    }
    if (name == "desk_layers") return layers(app, Params(kv).str("file"), Params(kv).str("of"));
    if (name == "desk_cells") return ground(Params(kv).str("path"));
    *handled = false;
    return "";
}

}  // namespace

WW_DESK_FEATURE(cells_window) {
    f.commands = {
        {"open_cells", "Open a window that shows a file of cells another program writes: path= [title= x= y= w= h=]; fit=1: at each cells_show it is as large as the picture is then", false},
        {"cells_show", "Every window of cells reads its file again", false},
        {"desk_frame", "Write what the desk shows now, sprites and layers included, as a file of cells: file= [caret=1, the blinking caret of the text that is being typed in]", false},
        {"desk_layers", "desk_frame in layers, for a painter that puts windows between the cells: file= [of=w1,w2, else the windows on their way]. Answers where each window stands, with fractions", false},
        {"desk_cells", "The bare desktop behind the windows shows a file of cells: path= (no path: as it was)", false},
    };
    f.exec = exec;
    f.says = [](const std::string&, const KV&) { return std::string(); };
    f.windowTypes = {{"cells", spawn, matches, nullptr, 82, 27}};
}
