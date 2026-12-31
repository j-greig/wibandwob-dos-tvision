// The back of the desk (desk_back.h, docs/yarn.md). Each window turns round in its place, one after another from the left,
// and shows its back: what is written on its front seen through from behind, a strip of tape with its name, and a socket
// for every string. The strings hang in front of the backs. Wib and Wob live here and walk along them.
//
// It is one view over the whole desk, under menus and dialogs. The windows are still there behind it and the keys still go
// to the one in front, so what is typed can be watched from the back. The mouse is yarn.cpp's.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TEvent
#define Uses_TKeys
#define Uses_TText
#define Uses_TView
#include "command_params.h"
#include "core/json_utils.h"
#include "describe.h"
#include "desk_arrange.h"
#include "desk_back.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "desk_sprites.h"
#include "desk_windows.h"
#include "ega_theme.h"
#include "pan_mode.h"
#include "wibwob_background.h"
#include "yarn.h"

#include <algorithm>
#include <cmath>
#include <sstream>

extern TView* TheTopView;

namespace {

using KV = std::map<std::string, std::string>;
using ww::Clock;

const double kTurnSeconds = .62;       // one window
const double kWaveSeconds = .5;        // from the first of them to the last
const double kStroll = 13;             // columns a walker goes in a second, unless pace= says other
const double kPi = 3.14159265358979;
const int kFrameMs = 40;

double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }

struct Ink {                                                          // a colour that can be mixed
    double r = 0, g = 0, b = 0;
    Ink() = default;
    explicit Ink(double grey) : r(grey), g(grey), b(grey) {}
    Ink(uint32_t c) : r(c >> 16 & 255), g(c >> 8 & 255), b(c & 255) {}
    Ink(TColorRGB c) : Ink((uint32_t)c) {}
    Ink to(Ink o, double k) const { Ink n; n.r = r + (o.r - r) * k; n.g = g + (o.g - g) * k; n.b = b + (o.b - b) * k; return n; }
    double far(Ink o) const { return std::fabs(r - o.r) + std::fabs(g - o.g) + std::fabs(b - o.b); }
    Ink times(double k) const { return Ink(0u).to(*this, k); }
    TColor colour() const {
        const auto c = [](double v) { return (uint32_t)std::max(0.0, std::min(255.0, v)); };
        return TColor(TColorRGB(c(r) << 16 | c(g) << 8 | c(b)));
    }
};

struct Cells {
    int W, H;
    std::vector<TScreenCell> c;
    Cells(int w, int h) : W(w), H(h), c((size_t)std::max(0, w) * std::max(0, h)) {}
    TScreenCell* at(int x, int y) { return x < 0 || y < 0 || x >= W || y >= H ? nullptr : &c[(size_t)y * W + x]; }
    static void set(TScreenCell& to, const char* ch, Ink fg, Ink bg) { TText::drawStr(TSpan<TScreenCell>(&to, 1), 0, ch, 0, TColorAttr(fg.colour(), bg.colour())); }
    static Ink paper(const TScreenCell& cell) { TColorRGB rgb; return sprites::backgroundUnder(cell, rgb) ? Ink(rgb) : Ink(0u); }
    static Ink pen(TScreenCell cell) {
        cell.character = ' ';
        cell.attribute = TColorAttr(cell.attribute.getBackground(), cell.attribute.getForeground());
        return paper(cell);
    }
    // Without a paper of its own a glyph stands on what is there.
    void text(int x, int y, const std::string& s, Ink fg, const Ink* bg = nullptr) {
        for (size_t i = 0; i < s.size();) {
            size_t n = 1;
            while (i + n < s.size() && ((unsigned char)s[i + n] & 0xC0) == 0x80) ++n;
            const std::string ch = s.substr(i, n);
            const int w = std::max(1, (int)strwidth(ch.c_str()));
            TScreenCell *to = at(x, y), *end = at(x + w - 1, y);
            if (to && end) TText::drawStr(TSpan<TScreenCell>(to, w), 0, ch.c_str(), 0, TColorAttr(fg.colour(), (bg ? *bg : paper(*to)).colour()));
            i += n;
            x += w;
        }
    }
};
const Ink kBlack(0u), kDark(0x555555u), kGrey(0xaaaaaau), kWhite(0xffffffu);       // all that is made of here, but for strings and tape

struct Walker {
    const char* name;
    const char* right;
    const char* left;
    bool here = false, away = false, toB = true, crossing = false;
    std::string yarn, window;
    double s = 0, x = 0, y = 0, toX = 0, toY = 0;
    int turn = 0;
};

class TBack;

struct State {
    bool on = false;
    std::map<std::string, double> turned;          // by window, 0 to 1, in time
    Clock::time_point since, last, drawn;
    TBack* view = nullptr;
    std::map<std::string, double> lamps;           // window, side and socket: seconds it goes on glowing
    double pace = kStroll;
    Walker walkers[2] {{"wib", "༼つ◕‿◕‿◕༽つ", "⊂༼◕‿◕‿◕⊂༽"}, {"wob", "つ◕‿◕‿⚆༽つ", "⊂༼⚆‿◕‿◕⊂"}};
} g;
TWwdosApp* g_app = nullptr;

std::string lampOf(const std::string& w, bool out, int i) { return w + (out ? ">" : "<") + std::to_string(i); }

// ---------------------------------------------------------------- one back

// The row of a socket inside its window.
int socketRow(int h, int i, int n) {
    const int first = 3, last = std::max(first, h - 3), room = n > 0 ? (last - first) / n : 2;
    return room >= 2 ? first + i * 2 : room == 1 ? first + i : first + std::min(i, last - first);
}

Cells backOf(TWindow* w, const std::string& id) {
    const int W = w->size.x, H = w->size.y;
    Cells c(W, H);
    const TScreenCell* front = w->buffer;
    const Ink skin = front ? Cells::paper(front[0]) : kBlack;
    for (auto& cell : c.c) Cells::set(cell, " ", kDark, kBlack);
    if (front) for (int y = 1; y < H - 1; ++y) for (int x = 1; x < W - 1; ++x) {          // through the paper, the wrong way round
        const TScreenCell& f = front[y * W + W - 1 - x];
        const Ink pen = Cells::pen(f), paper = Cells::paper(f);
        if (paper.far(skin) > 90 && paper.far(kBlack) > 90) {         // a picture: its light comes through
            const bool grey = paper.far(Ink((paper.r + paper.g + paper.b) / 3)) < 90;
            Cells::set(*c.at(x, y), grey ? "▒" : "░", grey ? kDark : paper, kBlack);
            continue;
        }
        if (f.character.isWide() || f.character.isWideCharTrail() || pen.far(paper) < 90) continue;
        TScreenCell& to = *c.at(x, y);
        to = f;
        to.attribute = TColorAttr(kDark.colour(), kBlack.colour());
    }
    for (int x = 1; x < W - 1; ++x) { Cells::set(*c.at(x, 0), "─", kGrey, kBlack); Cells::set(*c.at(x, H - 1), "─", kGrey, kBlack); }
    for (int y = 1; y < H - 1; ++y) { Cells::set(*c.at(0, y), "│", kGrey, kBlack); Cells::set(*c.at(W - 1, y), "│", kGrey, kBlack); }
    for (int k = 0; k < 4; ++k) Cells::set(*c.at(k & 1 ? W - 1 : 0, k & 2 ? H - 1 : 0), "+", kWhite, kBlack);
    const arrange::Place p = arrange::placeOf(w);
    // The tape with its name is the colour of its front.
    const Ink tape = skin.r + skin.g + skin.b < 60 ? kGrey : skin;
    const std::string name = ww::clipText(p.title.empty() ? p.type : p.title, W - 8);
    c.text((W - strwidth(name.c_str())) / 2 - 1, 1, " " + name + " ", tape.r * .3 + tape.g * .6 + tape.b * .1 > 130 ? kBlack : kWhite, &tape);
    std::string plate = id + " " + p.type;
    for (char& ch : plate) ch = ch == '_' ? ' ' : (char)toupper((unsigned char)ch);
    if (H > 7 && (int)plate.size() < W - 4) c.text((W - (int)plate.size()) / 2, H - 1, " " + plate + " ", kDark, &kBlack);

    const auto all = yarn::plugs(id);
    for (int out = 0; out < 2; ++out) {
        std::vector<yarn::Plug> here;
        for (auto& q : all) if (q.out == !!out) here.push_back(q);
        const int n = (int)here.size();
        for (int i = 0; i <= n; ++i) {
            const int y = socketRow(H, i, n);
            if (y > H - 2) break;
            const auto lamp = g.lamps.find(lampOf(id, out, i));
            const bool lit = lamp != g.lamps.end();
            std::string label = out ? "out" : "in";
            if (i < n) { TWindow* o = arrange::find(here[i].other); label = o ? ww::clipText(arrange::titleOf(o), std::max(3, W / 2 - 7)) : ""; }
            const int x = out ? W - 3 : 2;
            const Ink ink = lit ? kWhite : i < n ? kGrey : kDark;
            const std::string hole = i < n ? "●" : "○";
            label = out ? " " + label + " " + hole + " " : " " + hole + " " + label + " ";
            c.text(out ? x + 2 - strwidth(label.c_str()) : x - 1, y, label, ink, &kBlack);
            c.text(x, y, hole, lit ? kWhite : i < n ? Ink(ww::egaRGB(here[i].ink)) : kDark);
        }
    }
    return c;
}

// ---------------------------------------------------------------- the view

double depth() {                                                      // how far the whole desk has gone round
    double most = 0;
    for (auto& t : g.turned) most = std::max(most, smooth(t.second));
    return g.turned.empty() ? (g.on ? 1 : 0) : most;
}

class TBack : public TView {
public:
    TBack(const TRect& r) : TView(r) { growMode = gfGrowHiX | gfGrowHiY; options = 0; eventMask = 0; }
    void draw() override {
        Cells c(size.x, size.y);
        auto* floor = dynamic_cast<TWibWobBackground*>(TProgram::deskTop->background);
        const double dark = 1 - depth();
        for (int y = 0; y < size.y; ++y) {
            if (floor) floor->rowOf(y, c.at(0, y), size.x);
            for (int x = 0; x < size.x; ++x) {
                TScreenCell& cell = *c.at(x, y);
                cell.attribute = TColorAttr(Cells::pen(cell).times(dark).colour(), Ink(Cells::paper(cell)).times(dark).colour());
            }
        }
        std::vector<TWindow*> windows = ww::deskWindows();            // front first
        for (size_t k = windows.size(); k-- > 0;) window(c, windows[k]);
        for (int y = 0; y < size.y; ++y) yarn::row(y, c.at(0, y), size.x);
        for (TWindow* w : windows) plugs(c, w);
        for (auto& w : g.walkers) if (w.here && depth() > .6) walker(c, w);
        for (int y = 0; y < size.y; ++y) writeBuf(0, y, size.x, 1, c.at(0, y));
    }

private:
    void window(Cells& c, TWindow* w) {
        if (!(w->state & sfVisible)) return;
        const std::string id = ww::deskIdOf(*g_app, w);
        const TRect r = w->getBounds();
        const int W = r.b.x - r.a.x, H = r.b.y - r.a.y;
        const double face = std::cos(kPi * smooth(back::turned(id))), half = std::fabs(face) * W / 2, middle = (r.a.x + r.b.x) / 2.0;
        Cells from(0, 0);
        const TScreenCell* cells = w->buffer;
        if (face < 0) { from = backOf(w, id); cells = from.c.data(); }
        if (!cells) return;
        const double shade = .45 + .55 * std::fabs(face);             // edge on it is dark
        for (int x = std::max(0, (int)std::lround(middle - half)); x < std::min(size.x, (int)std::lround(middle + half)); ++x) {
            const int col = std::max(0, std::min(W - 1, (int)std::floor((x + .5 - middle) / half * W / 2 + W / 2.0)));
            for (int y = 0; y < H; ++y) if (TScreenCell* to = c.at(x, r.a.y + y)) {
                *to = cells[y * W + col];
                if (std::fabs(face) > .99) continue;
                if (to->character.isWide() || to->character.isWideCharTrail()) { const auto a = to->attribute; *to = TScreenCell(); to->character = ' '; to->attribute = a; }
                to->attribute = TColorAttr(Cells::pen(*to).times(shade).colour(), Cells::paper(*to).times(shade).colour());
            }
        }
    }
    // Every plug again, over its string, where no other window is in front of it.
    void plugs(Cells& c, TWindow* w) {
        const std::string id = ww::deskIdOf(*g_app, w);
        if (!(w->state & sfVisible) || back::turned(id) < 1) return;
        const TRect box = arrange::placeOf(w).normal;
        const auto all = yarn::plugs(id);
        int at[2] {0, 0}, n[2] {0, 0};
        for (auto& p : all) ++n[p.out];
        for (auto& p : all) {
            double x, y;
            const int i = at[p.out]++;
            back::socket(id, box, p.out, i, n[p.out], x, y);
            if (back::socketAt(x, y).window != id) continue;
            c.text((int)std::floor(x) - pan::offset().x, (int)std::floor(y / 2) - pan::offset().y, "●", g.lamps.count(lampOf(id, p.out, i)) ? kWhite : Ink(ww::egaRGB(p.ink)));
        }
    }
    void walker(Cells& c, const Walker& w) {
        const std::string face = w.away ? w.left : w.right;
        const int x = (int)std::lround(w.x - strwidth(face.c_str()) / 2.0) - pan::offset().x, y = (int)std::floor(w.y / 2) - 1 - pan::offset().y;
        c.text(x, y, face, kWhite);
    }
};

void front() {                                                        // over every window, under menus and dialogs
    if (!g.view || (TheTopView && TheTopView != TProgram::application)) return;
    TView* first = TProgram::deskTop->first();
    if (first && first != g.view) g.view->putInFrontOf(first);
}

// ---------------------------------------------------------------- who lives there

bool socketOf(const std::string& window, const std::string& yarn, bool out, double& x, double& y) {
    TWindow* w = arrange::find(window);
    if (!w) return false;
    int i = -1, n = 0;
    for (auto& p : yarn::plugs(window)) if (p.out == out) { if (p.id == yarn) i = n; ++n; }
    if (i < 0) return false;
    back::socket(window, arrange::placeOf(w).normal, out, i, n, x, y);
    return true;
}

// On to the next string from where they stand: one that leaves, else back along one that came.
bool choose(Walker& w) {
    const auto all = yarn::plugs(w.window);
    std::vector<yarn::Plug> can;
    for (auto& p : all) if (p.id != w.yarn) can.push_back(p);
    if (can.empty()) can = all;
    if (can.empty()) return false;
    const bool leaves = std::any_of(can.begin(), can.end(), [](const yarn::Plug& p) { return p.out; });
    if (leaves) can.erase(std::remove_if(can.begin(), can.end(), [](const yarn::Plug& p) { return !p.out; }), can.end());
    const yarn::Plug p = can[(size_t)w.turn++ % can.size()];
    w.yarn = p.id;
    w.toB = p.out;
    w.crossing = true;
    return socketOf(w.window, w.yarn, w.toB, w.toX, w.toY);
}

void stroll(Walker& w, int number, double dt) {
    if (!w.here) return;
    if (w.window.empty()) {                                           // in at the first window that has a string
        int skip = number;
        for (TWindow* v : arrange::windows()) {
            const std::string id = ww::deskIdOf(*g_app, v);
            const auto all = yarn::plugs(id);
            if (all.empty() || !all[0].out || skip-- > 0) continue;
            w.window = id;
            w.yarn.clear();
            w.turn = number;
            const TRect r = arrange::placeOf(v).normal;
            w.x = (r.a.x + r.b.x) / 2.0;
            w.y = r.b.y * 2.0 - 5;
            if (!choose(w)) w.window.clear();
            break;
        }
        return;
    }
    if (w.crossing) {
        if (!socketOf(w.window, w.yarn, w.toB, w.toX, w.toY)) { w.window.clear(); return; }
        const double far = std::hypot(w.toX - w.x, w.toY - w.y), go = g.pace * dt;
        if (std::fabs(w.toX - w.x) > .5) w.away = w.toX < w.x;
        if (far > go) { w.x += (w.toX - w.x) * go / far; w.y += (w.toY - w.y) * go / far; return; }
        w.crossing = false;
        w.s = w.toB ? 0 : yarn::total(w.yarn);
    }
    const double total = yarn::total(w.yarn);
    if (total <= 0) { w.window.clear(); return; }
    w.s += (w.toB ? 1 : -1) * g.pace * dt;
    const double was = w.x;
    yarn::at(w.yarn, std::max(0.0, std::min(total, w.s)), w.x, w.y);
    if (std::fabs(w.x - was) > .02) w.away = w.x < was;
    if (w.s > 0 && w.s < total) { yarn::weigh(w.yarn, w.s, 7); return; }
    std::string other;                                                // they are across
    for (auto& p : yarn::plugs(w.window)) if (p.id == w.yarn) other = p.other;
    w.window = other;
    if (other.empty() || !choose(w)) w.window.clear();
}

// ---------------------------------------------------------------- commands

void turn(bool on) {
    if (g.on == on) return;
    g.on = on;
    g.since = g.last = Clock::now();
    if (g.view) return;
    g.view = new TBack(TProgram::deskTop->getExtent());
    for (TWindow* w : ww::deskWindows()) g.turned[ww::deskIdOf(*g_app, w)] = 0;
    TProgram::deskTop->insert(g.view);
    yarn::again();
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    if (name != "desk_back" && name != "desk_back_state") return "";
    *handled = true;
    g_app = &app;
    const Params p(kv);
    if (name == "desk_back") {
        if (p.has("pace")) {
            const int pace = p.num("pace", 0);
            if (pace < 1 || pace > 60) return "err pace= is 1 to 60 columns a second";
            g.pace = pace;
        }
        if (p.has("walk")) {
            const std::string who = p.str("walk");
            if (who != "wib" && who != "wob" && who != "both" && who != "off") return "err walk= is wib, wob, both or off";
            for (auto& w : g.walkers) {
                const bool here = who == "both" || who == w.name;
                if (here && !w.here) w.window.clear();
                w.here = here;
            }
        }
        if (p.has("on") || !(p.has("walk") || p.has("pace"))) turn(p.has("on") ? p.on("on") : !g.on);
        if (p.on("now")) for (auto& t : g.turned) t.second = g.on;
    }
    std::ostringstream o;
    o << "{\"on\":" << (g.on ? "true" : "false") << ",\"turned\":" << std::lround(depth() * 100) << ",\"walking\":[";
    bool first = true;
    for (auto& w : g.walkers) if (w.here) {
        o << (first ? "" : ",") << "{\"who\":\"" << w.name << "\",\"on\":" << json_quote(w.crossing ? w.window : w.yarn) << ",\"x\":" << std::lround(w.x) << ",\"y\":" << std::lround(w.y / 2) << "}";
        first = false;
    }
    return o.str() + "]}";
}

void tick(TWwdosApp& app) {
    g_app = &app;
    if (!g.view) return;
    const auto now = Clock::now();
    const double dt = std::min(.25, std::chrono::duration<double>(now - g.last).count()), since = std::chrono::duration<double>(now - g.since).count();
    if (dt <= 0) return;
    g.last = now;
    bool still = true;
    std::map<std::string, double> turned;
    for (TWindow* w : ww::deskWindows()) {
        const std::string id = ww::deskIdOf(app, w);
        const auto was = g.turned.find(id);
        double t = was == g.turned.end() ? 1 : was->second;           // one that is opened meanwhile has its back to us already
        const double wait = kWaveSeconds * std::max(0.0, std::min(1.0, (w->origin.x + w->size.x / 2.0) / std::max<int>(1, TProgram::deskTop->size.x)));
        if (since > wait) t = std::max(0.0, std::min(1.0, t + (g.on ? dt : -dt) / kTurnSeconds));
        if (t != (g.on ? 1 : 0)) still = false;
        if (was == g.turned.end() || t != was->second) yarn::again();
        turned[id] = t;
    }
    g.turned.swap(turned);
    if (!g.on && still) {
        TProgram::deskTop->remove(g.view);
        TObject::destroy(g.view);
        g.view = nullptr;
        g.turned.clear();
        g.lamps.clear();
        yarn::again();
        return;
    }
    for (auto i = g.lamps.begin(); i != g.lamps.end();) i = (i->second -= dt) <= 0 ? g.lamps.erase(i) : std::next(i);
    if (g.on) for (int i = 0; i < 2; ++i) stroll(g.walkers[i], i, dt);
    if (std::chrono::duration<double, std::milli>(now - g.drawn).count() < kFrameMs) return;
    g.drawn = now;
    front();
    g.view->drawView();
    sprites::again();
}

void afterEvent(TWwdosApp& app, TEvent& e) {
    if (e.what != evKeyDown || e.keyDown.keyCode != kbAltO || (TheTopView && TheTopView != TProgram::application)) return;
    e.what = evNothing;
    ww::featureRunAs(app, "desk_back", resident::personWho());
}

}  // namespace

namespace back {

bool any() { return g.view != nullptr; }
double turned(const std::string& window) {
    if (!g.view) return 0;
    const auto t = g.turned.find(window);
    return t == g.turned.end() ? 1 : t->second;
}
void socket(const std::string& window, const TRect& box, bool out, int i, int n, double& x, double& y) {
    const double face = std::cos(kPi * smooth(turned(window))), middle = (box.a.x + box.b.x) / 2.0;
    const double at = (out ? box.b.x - 3 : box.a.x + 2) + .5;
    x = middle + (at - middle) * std::max(0.0, -face);
    y = (box.a.y + socketRow(box.b.y - box.a.y, i, n)) * 2 + 1;
}
Hit socketAt(double x, double y) {
    const TPoint here {(int)std::floor(x) - pan::offset().x, (int)std::floor(y / 2) - pan::offset().y};
    for (TWindow* w : ww::deskWindows()) {
        if (!(w->state & sfVisible) || !w->getBounds().contains(here)) continue;
        Hit h;
        h.window = ww::deskIdOf(*g_app, w);
        const TRect box = arrange::placeOf(w).normal;
        const auto all = yarn::plugs(h.window);
        for (int out = 0; out < 2; ++out) {
            const int n = (int)std::count_if(all.begin(), all.end(), [&](const yarn::Plug& p) { return p.out == !!out; });
            for (int i = 0; i <= n; ++i) {
                double sx, sy;
                socket(h.window, box, out, i, n, sx, sy);
                if (std::fabs(sx - x) < 2.1 && std::floor(sy / 2) == std::floor(y / 2)) { h.out = out; h.i = i; return h; }
            }
        }
        return h;
    }
    return {};
}
void lit(const std::string& window, bool out, int i) { if (g.view) g.lamps[lampOf(window, out, i)] = .12; }
void redraw() { if (g.view) g.drawn = {}; }

}  // namespace back

WW_DESK_FEATURE(desk_back) {
    f.commands = {
        {"desk_back", "Turn the desk round and look at the backs of the windows, where the strings are plugged in (docs/yarn.md), or round again (Alt-O). on=1|0, now=1 at once, walk=wib|wob|both|off: who is walking along the strings there. pace=13: how many columns a second", false},
        {"desk_back_state", "Which way round the desk is, and where Wib and Wob are walking behind it", false},
    };
    f.exec = exec;
    f.says = [](const std::string& name, const KV& kv) -> std::string {
        if (name == "desk_back_state") return "";
        const Params p(kv);
        return "desk_back" + (p.has("on") ? " on=" + p.str("on") : "") + (p.has("walk") ? " walk=" + p.str("walk") : "");
    };
    f.menu = {{"Turn the desk ro~u~nd  Alt-O", "desk_back"}};
    f.start = [](TWwdosApp& app) { g_app = &app; };
    f.tick = tick;
    f.afterEvent = afterEvent;
    f.screenShow = front;                                             // a window that has just come to the front does not show it for a moment
}
