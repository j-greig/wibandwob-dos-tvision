// "One cat" in windows (docs/house.md): `house_room` is one of the twelve houses, `house` is all of them. How they stand is
// worked out in house_life.cpp from what the source "house" told this desk, the drawings come out of a file (one_cat.h), and
// here the two are put on the screen.
#define Uses_TKeys
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TText
#include "house.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>

#include "art_view.h"
#include "cell_canvas.h"
#include "command_params.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_windows.h"
#include "ega_theme.h"
#include "one_cat.h"

namespace house {
namespace {
using KV = std::map<std::string, std::string>;
using cells::Canvas;
using onecat::Cell;

const double kBehind = 45;      // the houses are shown this long ago, so that what a chain has to say is there in time

struct { double from = 0, since = 0, pace = 1; bool set = false; } g_clock;
double wall() { return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count(); }
double time() { return g_clock.set ? g_clock.from + (wall() - g_clock.since) * g_clock.pace : wall() - kBehind; }

Houses now(double t) { return at(outside::heard("house"), t); }

// ---------------------------------------------------------------- the drawings

struct { onecat::Set set; std::string path, trouble; bool looked = false; unsigned revision = 0; } g_drawings;

// WWDOS_HOUSES names the file; without it, the one in the private modules. They are not in this repo: docs/house.md.
std::string use(const std::string& path) {
    onecat::Set s;
    const std::string wrong = onecat::load(path, s);
    g_drawings.looked = true;
    if (wrong.empty()) { g_drawings.set = s; g_drawings.path = path; ++g_drawings.revision; }
    return wrong;
}
const onecat::Set* drawings() {
    if (!g_drawings.looked) {
        const char* named = std::getenv("WWDOS_HOUSES");
        g_drawings.trouble = use(named && *named ? named : "modules-private/one-cat/houses.txt");
    }
    return g_drawings.set.houses.empty() ? nullptr : &g_drawings.set;
}

onecat::Look look(const Houses& h, int n, double t, int breath = 0) {
    onecat::Look l;
    const Stage s = stage(h, n, t);
    const int m = s == kHere ? 0 : s == kKept ? 359 : since(n, t);
    l.state = s == kHere ? "c" : s == kCold ? "x" : "w";
    if (n == 1) l.state += std::to_string(s == kHere ? breath : s == kCold ? m / 120 : std::min(15, (m - 120) / 15));   // the first house changes as it cools
    l.visits = visits(h, t);
    l.given = h.open[n];
    l.minding = minding(h, n, t);
    return l;
}

int ink(char c) { static const std::string all = "kbgcrmnwKBGCRMYW"; const size_t i = all.find(c); return i == std::string::npos ? 7 : (int)i; }

// ---------------------------------------------------------------- what is said under a house

std::string span(int m) { return (m >= 60 ? std::to_string(m / 60) + "h " : "") + std::to_string(m % 60) + "m"; }

std::string words(const onecat::Set& s, const Houses& h, int n, double t) {
    const onecat::Drawn& d = s.houses[n - 1];
    const int m = since(n, t), kept = minding(h, n, t);
    const bool b = h.lamp[before(n)], a = h.lamp[after(n)];
    std::string out = h.open[n] ? d.arrived + " " : "";
    switch (stage(h, n, t)) {
        case kHere: out += h.all() && m >= 120 ? "Every lamp is lit. She is here, and in the other eleven." : "She is here. She leaves in " + span(120 - m) + "."; break;
        case kWarm: out += "She left " + span(m - 120) + " ago. Still warm."; break;
        case kKept: out += std::string("She is out. The lamp") + (a && b ? "s in houses " : " in house ") + (b ? std::to_string(before(n)) : "") + (a && b ? " and " : "")
                        + (a ? std::to_string(after(n)) : "") + (a && b ? " are" : " is") + " keeping this one warm. Nothing is lost."; break;
        case kCold: out += "Cold. This house has lost " + d.loses + ". She is back in " + span(1440 - m) + "."; break;
    }
    if (kept < 0 || kept >= (int)s.things.size()) return out;
    std::string thing = s.things[kept].name;
    if (kept == 0) return out + " This house is minding her bell.";
    if (kept == n) { thing[0] = (char)std::toupper((unsigned char)thing[0]); return out + " " + thing + " has come home."; }
    return out + " This house is minding " + thing + " from house " + std::to_string(kept) + ".";
}

std::vector<std::string> wrap(const std::string& s, int w) {
    std::vector<std::string> out(1);
    std::string word;
    for (char c : s + " ") {
        if (c != ' ') { word += c; continue; }
        if (!out.back().empty() && (int)(out.back().size() + 1 + word.size()) > w) out.emplace_back();
        out.back() += (out.back().empty() ? "" : " ") + word;
        word.clear();
    }
    return out;
}

// ---------------------------------------------------------------- a house made small

// Two patches of colour to a cell: each is the ink of the part of the drawing it stands for, as strong as there is ink there.
// She is written in at her own size, or nobody would find her.
void small(Canvas& c, const TRect& r, const onecat::Set& s, const onecat::Drawn& d, const std::vector<Cell>& from, bool here) {
    const int w = r.b.x - r.a.x, h = (r.b.y - r.a.y) * 2;
    const auto patch = [&](int x, int y) {
        int sum[3] = {}, all = 0;
        const int x0 = x * s.W / w, x1 = std::max(x0 + 1, (x + 1) * s.W / w), y0 = y * s.H / h, y1 = std::max(y0 + 1, (y + 1) * s.H / h);
        for (int j = y0; j < y1; ++j) for (int i = x0; i < x1; ++i) {
            const Cell& k = from[(size_t)j * s.W + i];
            ++all;
            // A mark on bare black counts as a full patch of ink, or thin lines would be lost; on paper, or as a shade, as much as it covers.
            const int shade = k.ch >= 0x2591 && k.ch <= 0x2593 ? (k.ch - 0x2590) * 25 : k.ch == ' ' ? 0 : k.paper == 'k' ? 125 : k.ch == 0x2588 ? 100 : 30;
            const uint32_t rgb = ww::egaRGB(ink(k.ink)), under = ww::egaRGB(ink(k.paper));
            for (int b = 0; b < 3; ++b) sum[b] += ((int)(rgb >> (16 - 8 * b) & 255) * shade + (int)(under >> (16 - 8 * b) & 255) * std::max(0, 100 - shade)) / 25;
        }
        int part[3];
        for (int b = 0; b < 3; ++b) part[b] = std::min(255, sum[b] / 4 / all);
        return TColorRGB((uint8_t)part[0], (uint8_t)part[1], (uint8_t)part[2]);
    };
    for (int y = 0; y < h; y += 2) for (int x = 0; x < w; ++x) {
        const int cx = r.a.x + x, cy = r.a.y + y / 2;
        if (cx < c.W && cy < c.H) TText::drawStr(TSpan<TScreenCell>(&c.cells[(size_t)cy * c.W + cx], 1), 0, "▀", 0, TColorAttr(patch(x, y), patch(x, y + 1)));
    }
    if (!here) return;
    static const char* const kAsleep = "/ᐠ-ﻌ-ᐟ\\";
    const int wide = cells::length(kAsleep), x = std::max(0, std::min(w - wide, d.atX * w / s.W - wide / 2)), y = std::min(h / 2 - 1, d.atY * h / 2 / s.H);
    c.text(r.a.x + x, r.a.y + y, kAsleep, 15, 0);
}

// ---------------------------------------------------------------- windows

class THouseView : public TArtView {
public:
    THouseView(const TRect& r, int one, int across) : TArtView(r, one ? "house_room" : "house", 450), one(one), across(across) { eventMask |= evMouseDown; }

    void draw() override {
        const double t = time();
        const Houses h = now(t);
        Canvas c(size.x, size.y, 0);
        for (auto& cell : c.cells) TText::drawStr(TSpan<TScreenCell>(&cell, 1), 0, " ", 0, TColorAttr(TColorRGB(0), TColorRGB(0)));
        const onecat::Set* s = drawings();
        if (!s) {
            int y = std::max(0, size.y / 2 - 2);
            for (const auto& l : wrap("The drawings are not on this desk: " + g_drawings.trouble + ". docs/house.md says where they come from.", std::max(8, size.x - 4))) c.text(2, y++, l, 7);
        }
        else if (one) house(c, *s, h, t);
        else for (int n = 1; n <= kHouses; ++n) {
            const TRect b = place(n);
            const Stage k = stage(h, n, t);
            small(c, TRect(b.a.x, b.a.y, b.b.x, b.b.y - 1), *s, s->houses[n - 1], sheet(*s, h, n, t, 0), k == kHere);
            c.text(b.a.x, b.b.y - 1, h.lamp[n] ? "(@)" : "( )", h.lamp[n] ? 14 : 8);
            const std::string name = std::to_string(n) + " " + s->houses[n - 1].name;
            c.text(b.a.x + 4, b.b.y - 1, name.substr(0, (size_t)std::max(0, b.b.x - b.a.x - 4)), k == kHere ? 15 : k == kCold ? 8 : 7);
        }
        for (int y = 0; y < size.y; ++y) writeBuf(0, y, size.x, 1, &c.cells[(size_t)y * size.x]);
    }

    void handleEvent(TEvent& ev) override {
        TArtView::handleEvent(ev);
        if (ev.what != evMouseDown) return;
        if (one) {                               // take hold of the house and move it
            TPoint was = makeLocal(ev.mouse.where);
            do {
                const TPoint p = makeLocal(ev.mouse.where);
                if (p != was) { move(was.x - p.x, was.y - p.y); was = p; }
            } while (mouseEvent(ev, evMouseMove));
        } else if (ev.mouse.eventFlags & meDoubleClick) {
            const TPoint p = makeLocal(ev.mouse.where);
            for (int n = 1; n <= kHouses; ++n) if (place(n).contains(p)) { asked = n; break; }
        } else return;
        clearEvent(ev);
    }

    std::string describeState() const override {
        const double t = time();
        const Houses h = now(t);
        const std::string she = "; Scramble is " + (h.all() ? std::string("in every house") : "in house " + std::to_string(catIn(t)));
        const onecat::Set* s = drawings();
        if (one && s) return "house " + std::to_string(one) + ", " + s->houses[one - 1].name + ". " + words(*s, h, one, t) + she;
        int lit = 0;
        for (int n = 1; n <= kHouses; ++n) lit += h.lamp[n];
        return (one ? "house " + std::to_string(one) : "twelve houses") + ", " + std::to_string(lit) + " lamps lit" + she;
    }

    int columns() const {
        if (across) return across;
        // The grid whose houses come nearest to the shape they are drawn in, 124 by 88.
        int best = 1; double off = 1e9;
        for (int n : {1, 2, 3, 4, 6, 12}) { const double k = std::fabs(std::log((double)size.x / n / std::max(1.0, (double)size.y / (kHouses / n) - 1) / 1.41)); if (k < off) { off = k; best = n; } }
        return best;
    }
    TRect place(int r) const {
        const int n = columns(), rows = (kHouses + n - 1) / n, i = (r - 1) % n, j = (r - 1) / n;
        return TRect(i * (size.x + 1) / n, j * (size.y + 1) / rows, (i + 1) * (size.x + 1) / n - 1, (j + 1) * (size.y + 1) / rows - 1);
    }

    const int one, across;
    int asked = 0;                               // a house that was double clicked

protected:
    bool press(const KeyDownEvent& k) override {
        if (one) switch (k.keyCode) {
            case kbLeft: move(-4, 0); return true;
            case kbRight: move(4, 0); return true;
            case kbUp: move(0, -2); return true;
            case kbDown: move(0, 2); return true;
            case kbPgUp: move(0, -size.y / 2); return true;
            case kbPgDn: move(0, size.y / 2); return true;
            case kbHome: held = false; drawView(); return true;
        }
        return TArtView::press(k);
    }
    void restart() override {}

private:
    // A sheet takes a while to put together and seldom changes: kept until something about it does. The small movements are laid on each time.
    const std::vector<Cell>& sheet(const onecat::Set& s, const Houses& h, int n, double t, int tick) {
        const onecat::Look l = look(h, n, t, tick ? (int)std::lround((1 - std::cos(tick * .45 / 1.1)) * 1.5) : 0);
        const std::string is = l.state + "." + std::to_string(l.visits) + "." + std::to_string(l.given) + "." + std::to_string(l.minding) + "." + std::to_string(tick) + "." + std::to_string(g_drawings.revision);
        Kept& k = kept[one ? 0 : n - 1];
        if (k.is != is) { k.is = is; k.cells = onecat::sheet(s, n - 1, l, tick); }
        return k.cells;
    }

    void house(Canvas& c, const onecat::Set& s, const Houses& h, double t) {
        const auto& from = sheet(s, h, one, t, frame + 1);
        std::vector<std::string> said = wrap(words(s, h, one, t), std::max(8, size.x - 2));
        const int foot = size.y > (int)said.size() + 10 ? (int)said.size() : 0, H = size.y - foot;
        W = s.W; tall = s.H; room = H;
        if (!held) { x = s.houses[one - 1].atX - size.x / 2; y = s.houses[one - 1].atY - H / 2; }     // where she sleeps
        x = size.x >= s.W ? (s.W - size.x) / 2 : std::max(0, std::min(s.W - size.x, x));
        y = H >= s.H ? (s.H - H) / 2 : std::max(0, std::min(s.H - H, y));
        for (int j = 0; j < H; ++j) for (int i = 0; i < size.x; ++i) {
            if (x + i < 0 || y + j < 0 || x + i >= s.W || y + j >= s.H) continue;
            const Cell& k = from[(size_t)(y + j) * s.W + x + i];
            if (k.ch != ' ' || k.paper != 'k') c.put(i, j, onecat::utf8(k.ch), ink(k.ink), ink(k.paper));
        }
        for (int j = 0; j < foot; ++j) c.text(1, H + j, said[j], 14);
    }

    void move(int dx, int dy) {
        x = std::max(0, std::min(std::max(0, W - size.x), x + dx));
        y = std::max(0, std::min(std::max(0, tall - room), y + dy));
        held = true;
        drawView();
    }

    struct Kept { std::string is; std::vector<Cell> cells; } kept[kHouses];
    int x = 0, y = 0, W = 0, tall = 0, room = 0;
    bool held = false;                           // somebody has moved it; otherwise it is looked at where she sleeps
};

struct THouseWindow : TTileWindow {
    THouseWindow(const TRect& r, const char* title, int one, int across) : TWindowInit(&TWindow::initFrame), TTileWindow(r, title) { insert(view = new THouseView(inside(), one, across)); }
    void sizeLimits(TPoint& min, TPoint& max) override { TWindow::sizeLimits(min, max); min = view && !view->one ? TPoint{44, 20} : TPoint{22, 11}; }
    THouseView* view = nullptr;
};

std::string open(TWwdosApp& app, const KV& kv, bool whole) {
    const Params p(kv);
    const int n = whole ? 0 : p.num("n", 1), across = p.num("across");
    if (n < 0 || n > kHouses || (!whole && !n)) return "err n is a house from 1 to 12";
    if (across && (across < 0 || kHouses % across)) return "err across is how many houses stand side by side: 1, 2, 3, 4, 6 or 12";
    TRect box;
    const TRect desk = TProgram::deskTop->getExtent();
    const TRect* given = p.bounds(box);
    const onecat::Set* s = drawings();
    const TRect r = given ? *given : whole ? ww::centred(desk, desk.b.x, desk.b.y) : ww::centred(desk, std::min(desk.b.x, 126), std::min(desk.b.y, 92));
    const std::string title = whole ? "One cat" : std::to_string(n) + ". " + (s ? s->houses[n - 1].name : "House " + std::to_string(n));
    ww::deskInsert(app, new THouseWindow(r, title.c_str(), n, across));
    return "ok";
}

template <bool whole> const char* spawn(TWwdosApp& app, const KV& kv) {
    static std::string err;
    err = open(app, kv, whole);
    return err.rfind("err", 0) == 0 ? err.c_str() : nullptr;
}
template <bool whole> bool matches(TWindow* w) { auto* h = dynamic_cast<THouseWindow*>(w); return h && (h->view->one == 0) == whole; }

std::string state() {
    static const char* const kStage[] = {"here", "warm", "kept warm", "cold"};
    const double t = time();
    const Houses h = now(t);
    const onecat::Set* s = drawings();
    std::string out = "{\"time\":" + std::to_string((long long)t) + ",\"sold\":" + std::to_string(h.sold) + ",\"cat\":" + (h.all() ? "\"everywhere\"" : std::to_string(catIn(t)))
        + ",\"stairs\":" + (h.all() ? "true" : "false") + ",\"visits\":" + std::to_string(visits(h, t)) + ",\"drawings\":\"" + json_escape(s ? g_drawings.path : "") + "\",\"houses\":[";
    for (int n = 1; n <= kHouses; ++n) {
        const int m = minding(h, n, t);
        out += std::string(n > 1 ? "," : "") + "{\"n\":" + std::to_string(n) + ",\"sold\":" + (n <= h.sold ? "true" : "false") + ",\"lamp\":" + (h.lamp[n] ? "true" : "false") + ",\"is\":\"" + kStage[stage(h, n, t)]
            + "\",\"wall\":\"" + (h.open[n] ? "open" : "shut") + "\",\"minding\":" + std::to_string(m)
            + (s ? ",\"name\":\"" + json_escape(s->houses[n - 1].name) + "\",\"says\":\"" + json_escape(words(*s, h, n, t)) + "\"" : "") + "}";
    }
    return out + "]}";
}

std::string clock(const Params& p) {
    for (const char* k : {"at", "pace"}) {
        const std::string v = p.str(k);
        if (v.find_first_not_of("0123456789.") != std::string::npos) return std::string("err ") + k + " is a number: at=<seconds since 1970> pace=<times as fast>";
    }
    if (p.on("now")) { g_clock.set = false; g_clock.pace = 1; return "ok"; }
    const double t = time(), pace = p.has("pace") ? std::atof(p.str("pace").c_str()) : g_clock.pace;
    if (!(pace >= 0 && pace <= 86400)) return "err pace is 0 to 86400";
    g_clock.from = p.has("at") ? std::atof(p.str("at").c_str()) : t;
    g_clock.since = wall();
    g_clock.pace = pace;
    g_clock.set = true;
    return "ok";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    if (name == "open_house") return open(app, kv, true);
    if (name == "open_house_room") return open(app, kv, false);
    if (name == "house_state") return state();
    if (name == "house_clock") return clock(p);
    if (name == "house_drawings") {
        const std::string wrong = use(p.str("path"));
        if (!wrong.empty()) return "err " + wrong;
        for (TWindow* w : ww::deskWindows()) if (auto* h = dynamic_cast<THouseWindow*>(w)) h->view->drawView();
        return "ok";
    }
    *handled = false;
    return "";
}

void tick(TWwdosApp& app) {
    for (TWindow* w : ww::deskWindows())
        if (auto* h = dynamic_cast<THouseWindow*>(w)) if (const int r = h->view->asked) { h->view->asked = 0; open(app, {{"n", std::to_string(r)}}, false); }
}

KV keep(TWindow* w) {
    auto* h = dynamic_cast<THouseWindow*>(w);
    if (!h) return {};
    if (h->view->one) return {{"n", std::to_string(h->view->one)}};
    return {{"across", std::to_string(h->view->across)}};
}
}  // namespace
}  // namespace house

WW_DESK_FEATURE(house) {
    f.commands = {{"open_house", "One cat: all twelve houses, made small (optional across=1|2|3|4|6|12 side by side, x, y, w, h). Which lamps are lit comes from outside: tools/gap/source.mjs", false},
                  {"open_house_room", "One of the twelve houses at full size: n=1..12 (optional x, y, w, h). Arrows or a drag move it, Home goes back to where Scramble sleeps", false},
                  {"house_state", "Which lamps are lit, which walls have opened, where Scramble is, and what each house says", false},
                  {"house_clock", "For tests and films: at=<seconds since 1970> pace=<how many times as fast>, or now=1 for the real time", false},
                  {"house_drawings", "Use the drawings in a file from now on: path=<file written by tools/gap/one_cat.mjs>", true}};
    f.exec = house::exec;
    f.tick = house::tick;
    f.keep = house::keep;
    f.windowTypes = {{"house", house::spawn<true>, house::matches<true>, nullptr, 80, 48}, {"house_room", house::spawn<false>, house::matches<false>, nullptr, 80, 48}};
}
