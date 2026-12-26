// Windows made of glass (glass.h, docs/glass.md).
//
// A pane needs what the windows behind it draw, which Turbo Vision throws away. The desktop keeps a buffer, and each
// window keeps one of its own that is right even where the window is covered. So look() puts aside the panes and
// everything in front of them, lets the desktop draw itself into its buffer with the screen held back, and copies what
// each pane covers, the back pane first, so a pane shows the pane behind it.
#define Uses_TDrawBuffer
#define Uses_TWindow
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TScreenCell
#define Uses_TColorAttr
#include "art_view.h"

#include "glass.h"
#include "command_params.h"
#include "desk_feature.h"
#include "desk_sprites.h"
#include "ega_theme.h"
#include "screen_text.h"

#include <cstring>
#include <sstream>

namespace {

using KV = std::map<std::string, std::string>;

struct Glass {
    int colour = 15;            // papers keep only the bits that this has too: 15 is clear
    unsigned hide = 0;          // a bit for each ink that does not come through
    int ink = -1;               // every other ink comes through as this; -1 is its own
    bool flipX = false, flipY = false;
};

const char* const kColours[16] = {"black", "blue", "green", "cyan", "red", "magenta", "brown", "grey",
                                  "dark grey", "light blue", "light green", "light cyan", "light red", "pink", "yellow", "clear"};

std::string inks(unsigned set) {
    std::string s;
    for (int i = 0; i < 16; ++i) if (set >> i & 1) s += (s.empty() ? "" : ",") + std::to_string(i);
    return s;
}

// "4,12" or "" for none; false when a word is not a colour number.
bool readInks(const std::string& s, unsigned& set) {
    set = 0;
    std::istringstream in(s);
    for (std::string n; std::getline(in, n, ',');) {
        if (n.empty() || n.size() > 2 || n.find_first_not_of("0123456789") != std::string::npos || std::stoi(n) > 15) return false;
        set |= 1u << std::stoi(n);
    }
    return true;
}

// "" or what is wrong. Only what kv names is changed.
std::string readGlass(const KV& kv, Glass& g) {
    const Params p(kv);
    for (const char* k : {"colour", "ink"}) if (p.has(k)) {
        unsigned one = 0;
        const std::string v = p.str(k);
        if (v == (k[0] == 'c' ? "clear" : "own")) { (k[0] == 'c' ? g.colour : g.ink) = k[0] == 'c' ? 15 : -1; continue; }
        if (v.empty() || v.find(',') != std::string::npos || !readInks(v, one)) return std::string("err ") + k + " is a colour from 0 to 15";
        (k[0] == 'c' ? g.colour : g.ink) = std::stoi(v);
    }
    if (p.has("hide") && !readInks(p.str("hide"), g.hide)) return "err hide is colour numbers from 0 to 15 with commas, or empty";
    if (p.has("keep")) {
        if (!readInks(p.str("keep"), g.hide)) return "err keep is colour numbers from 0 to 15 with commas";
        g.hide = ~g.hide & 0xffff;
    }
    if (p.has("flip")) {
        const std::string f = p.str("flip");
        if (f.find_first_not_of("xy") != std::string::npos) return "err flip is x, y, xy or empty";
        g.flipX = f.find('x') != std::string::npos;
        g.flipY = f.find('y') != std::string::npos;
    }
    return "";
}

// The character that looks like s in a mirror, where there is one. s itself when there is none.
std::string mirrored(std::string s, bool x, bool y) {
    static const char* const side[][2] = {{"/", "\\"}, {"(", ")"}, {"<", ">"}, {"[", "]"}, {"{", "}"}, {"b", "d"}, {"p", "q"}, {"\u2571", "\u2572"},
        {"\u250c", "\u2510"}, {"\u2514", "\u2518"}, {"\u251c", "\u2524"}, {"\u256d", "\u256e"}, {"\u2570", "\u256f"},
        {"\u2554", "\u2557"}, {"\u255a", "\u255d"}, {"\u2560", "\u2563"}, {"\u258c", "\u2590"}};
    static const char* const down[][2] = {{"/", "\\"}, {"b", "p"}, {"d", "q"}, {"M", "W"}, {"^", "v"}, {"'", ","}, {"\u2571", "\u2572"},
        {"\u250c", "\u2514"}, {"\u2510", "\u2518"}, {"\u252c", "\u2534"}, {"\u256d", "\u2570"}, {"\u256e", "\u256f"},
        {"\u2554", "\u255a"}, {"\u2557", "\u255d"}, {"\u2566", "\u2569"}, {"\u2580", "\u2584"}};
    auto turn = [&](const char* const (*pairs)[2], size_t n) {
        for (size_t i = 0; i < n; ++i) { if (s == pairs[i][0]) { s = pairs[i][1]; return; } if (s == pairs[i][1]) { s = pairs[i][0]; return; } }
    };
    if (x) turn(side, sizeof side / sizeof *side);
    if (y) turn(down, sizeof down / sizeof *down);
    return s;
}

class TGlassView : public TArtView {
public:
    TGlassView(const TRect& r, const Glass& g) : TArtView(r, "glass", 1000), glass(g) {}

    // Takes what is behind from the desktop's buffer; true when it shows something else than before.
    bool take(const TGroup* desk, TPoint at) {
        std::vector<TScreenCell> now((size_t)size.x * size.y);
        const TScreenCell blank(' ', TColorAttr(TColorBIOS(7), TColorBIOS(0)));
        for (int y = 0; y < size.y; ++y) for (int x = 0; x < size.x; ++x) {
            const int fx = at.x + (glass.flipX ? size.x - 1 - x : x), fy = at.y + (glass.flipY ? size.y - 1 - y : y);
            const bool on = fx >= 0 && fy >= 0 && fx < desk->size.x && fy < desk->size.y;
            now[(size_t)y * size.x + x] = through(on ? desk->buffer[(size_t)fy * desk->size.x + fx] : blank);
        }
        for (int y = 0; y < size.y; ++y) whole(&now[(size_t)y * size.x]);
        if (now.size() == cells.size() && (now.empty() || !std::memcmp((const void*)now.data(), (const void*)cells.data(), now.size() * sizeof(TScreenCell)))) return false;
        cells.swap(now);
        was = size;
        return true;
    }
    void draw() override {
        TDrawBuffer b;
        b.moveChar(0, ' ', TColorAttr(TColorBIOS(7), TColorBIOS(glass.colour & 15)), size.x);
        for (int y = 0; y < size.y; ++y) {
            writeLine(0, y, size.x, 1, b);
            if (y < was.y && !cells.empty()) writeLine(0, y, std::min(size.x, was.x), 1, &cells[(size_t)y * was.x]);
        }
    }
    std::string describeState() const override {
        std::string s = std::string("a pane of ") + (glass.colour == 15 ? "clear" : kColours[glass.colour]) + " glass";
        if (glass.hide) s += ", inks " + inks(glass.hide) + " do not come through";
        if (glass.ink >= 0) s += std::string(", the rest is ") + (glass.ink == 15 ? "white" : kColours[glass.ink]);
        if (glass.flipX) s += ", left is right";
        if (glass.flipY) s += ", up is down";
        return s;
    }
    Glass glass;
protected:
    void step() override {}
    void restart() override {}
    bool key(char c) override {
        static const int panes[] = {15, 14, 11, 13, 10, 12, 9, 7};
        if (c == 'c') { int i = 0; while (i < 7 && panes[i] != glass.colour) ++i; glass.colour = panes[(i + 1) % 8]; }
        else if (c == 'h') { int i = 0; while (i < 16 && !(glass.hide >> i & 1)) ++i; glass.hide = i == 15 ? 0 : 1u << (i == 16 ? 0 : i + 1); }
        else if (c == 'f') { glass.flipX = !glass.flipX; if (!glass.flipX) glass.flipY = !glass.flipY; }
        else return false;
        return true;        // look() draws it before the screen is next shown
    }
private:
    TScreenCell through(const TScreenCell& c) const {
        TColorAttr a = c.attribute;
        int fg = ww::ega(a.getForeground(), true), bg = ww::ega(a.getBackground(), false);
        const bool reversed = a.getStyle() & slReverse;
        if (reversed) std::swap(fg, bg);
        const bool gone = glass.hide >> fg & 1;
        if (glass.colour == 15 && !gone && glass.ink < 0 && !glass.flipX && !glass.flipY) return c;
        TScreenCell out = c;
        a = TColorAttr(TColorBIOS(glass.ink >= 0 ? glass.ink : fg), TColorBIOS(bg & glass.colour));
        a.setStyle(c.attribute.getStyle() & ~slReverse);
        out.attribute = a;
        if (gone) return TScreenCell(' ', a);
        if ((glass.flipX || glass.flipY) && !c.character.isWide() && !c.character.isWideCharTrail()) {
            const std::string s = ww::cellText(c), turned = mirrored(s, glass.flipX, glass.flipY);
            if (turned != s) out.character.initWithMultiByteChar(TStringView(turned));
        }
        return out;
    }
    // A wide character has two cells. A mirror puts them the wrong way round, and an edge can cut one in two.
    void whole(TScreenCell* row) const {
        for (int x = 0; x < size.x; ++x) {
            if (glass.flipX && x + 1 < size.x && row[x].character.isWideCharTrail() && row[x + 1].character.isWide()) std::swap(row[x], row[x + 1]);
            if (row[x].character.isWide() && x + 1 < size.x && row[x + 1].character.isWideCharTrail()) { ++x; continue; }
            if (row[x].character.isWide() || row[x].character.isWideCharTrail()) row[x] = TScreenCell(' ', row[x].attribute);
        }
    }
    std::vector<TScreenCell> cells;
    TPoint was {0, 0};          // the size that cells was taken at
};

int g_panes = 0;
bool g_looking = false;

class TGlassWindow : public TTileWindow, public ww::AnyColour {
public:
    WW_COLOUR_PALETTE_OVERRIDE
    TGlassWindow(const TRect& r, const char* title, const Glass& g) : TWindowInit(&TWindow::initFrame), TTileWindow(r, title) {
        ++g_panes;
        setState(sfShadow, False);      // the light goes through
        insert(view = new TGlassView(inside(), g));
    }
    ~TGlassWindow() override { --g_panes; }
    void sizeLimits(TPoint& lo, TPoint& hi) override { TWindow::sizeLimits(lo, hi); lo = TPoint{4, 3}; }
    TGlassView* view;
};

bool matches(TWindow* w) { return dynamic_cast<TGlassWindow*>(w) != nullptr; }

const char* spawn(TWwdosApp& app, const KV& kv) {
    static std::string wrong;
    const Params p(kv);
    Glass g;
    if (!(wrong = readGlass(kv, g)).empty()) return wrong.c_str();
    TRect r;
    if (!p.bounds(r)) {
        const TPoint d = TProgram::deskTop->size;
        const int w = p.num("w", std::min(44, d.x)), h = p.num("h", std::min(14, d.y));
        const int x = p.num("x", (d.x - w) / 2), y = p.num("y", (d.y - h) / 2);
        r = TRect(x, y, x + w, y + h);
    }
    ww::deskInsert(app, new TGlassWindow(r, p.str("title", "glass").c_str(), g));
    return nullptr;
}

TGlassWindow* front() {
    TDeskTop* desk = TProgram::deskTop;
    TView* v = desk->first();
    if (v) do {
        if (auto* w = dynamic_cast<TGlassWindow*>(v)) return w;
        v = v->next;
    } while (v != desk->first());
    return nullptr;
}

std::string exec(TWwdosApp& app, const std::string&, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    auto* w = p.has("id") ? dynamic_cast<TGlassWindow*>(ww::deskFind(app, p.str("id"))) : front();
    if (!w) return p.has("id") ? "err that window is not glass" : "err no glass is open: open_glass";
    Glass g = w->view->glass;
    const std::string wrong = readGlass(kv, g);
    if (!wrong.empty()) return wrong;
    w->view->glass = g;
    std::ostringstream o;
    o << "{\"id\":\"" << ww::deskIdOf(app, w) << "\",\"colour\":" << g.colour << ",\"hide\":[" << inks(g.hide) << "],\"ink\":" << g.ink
      << ",\"flip\":\"" << (g.flipX ? "x" : "") << (g.flipY ? "y" : "") << "\"}";
    return o.str();
}

}  // namespace

namespace glass {

bool looking() { return g_looking; }

void look() {
    TDeskTop* desk = TProgram::deskTop;
    if (!g_panes || g_looking || !desk || !desk->buffer || desk->lockFlag || !desk->first()) return;

    std::vector<TView*> order;                  // the desktop's views from the back to the front
    TView* v = desk->first();
    do { order.push_back(v); v = v->next; } while (v != desk->first());
    std::reverse(order.begin(), order.end());
    size_t from = 0;
    auto pane = [&](size_t i) { return order[i]->state & sfVisible ? dynamic_cast<TGlassWindow*>(order[i]) : nullptr; };
    while (from < order.size() && !pane(from)) ++from;
    if (from == order.size()) return;

    g_looking = true;
    const size_t n = (size_t)desk->size.x * desk->size.y;
    const std::vector<TScreenCell> before(desk->buffer, desk->buffer + n);
    std::vector<TView*> aside;                  // what is put away, the front one first
    for (size_t i = order.size(); i-- > from;) if (order[i]->state & sfVisible) { order[i]->state &= ~sfVisible; aside.push_back(order[i]); }
    std::vector<TGlassView*> changed;
    ++desk->lockFlag;                           // it draws into its buffer and no further
    while (!aside.empty()) {
        auto* w = dynamic_cast<TGlassWindow*>(aside.back());
        if (w) {
            desk->redraw();
            if (w->view->take(desk, w->origin + w->view->origin)) changed.push_back(w->view);
        }
        aside.back()->state |= sfVisible;
        aside.pop_back();
        if (w) w->view->drawView();             // into its window's buffer, for a pane in front of it
    }
    --desk->lockFlag;
    std::copy(before.begin(), before.end(), desk->buffer);
    g_looking = false;
    for (TGlassView* c : changed) c->drawView();
    if (!changed.empty()) sprites::again();     // a sprite keeps the paper it found
}

}  // namespace glass

WW_DESK_FEATURE(glass) {
    f.commands = {
        {"glass", "Change a pane of glass, the front one or id=, or ask what it is: colour=0-15 tints the papers behind it (15 is clear), hide=4,12 inks that do not come through, keep=0 only these do, ink=0-15|own what the others look like, flip=x|y|xy a mirror. open_glass takes the same", false},
    };
    f.exec = exec;
    f.windowTypes = {{"glass", spawn, matches, nullptr, 44, 14}};
    f.menu = {{"A pane of glass (~v~iew)", "open_glass colour=14"}};
    f.keep = [](TWindow* w) -> KV {
        auto* g = dynamic_cast<TGlassWindow*>(w);
        if (!g) return {};
        const Glass& s = g->view->glass;
        return {{"colour", std::to_string(s.colour)}, {"hide", inks(s.hide)}, {"ink", s.ink < 0 ? "own" : std::to_string(s.ink)},
                {"flip", std::string(s.flipX ? "x" : "") + (s.flipY ? "y" : "")}};
    };
}
