// Desk weather: rain, drizzle and snow that cross the whole desk (docs/desk-weather.md).
//
// The sky belongs to the screen and the water belongs to the windows. Drops fall down the bare desk, land on the
// window under them, pool along its title bar, drain over its corners, run down the outside of its frame and drip
// on whatever is below. The simulation moves in steps of 80 ms and draws all its chances from one seeded generator,
// so a seed, a set of windows and a number of steps always give the same weather.
//
// The layer is in the screen buffer only while the screen flushes (DeskFeature::screenShow, screenLift), so
// nothing that reads the desk between two flushes ever meets a raindrop. It writes on three kinds of cell and no
// other: a bare desk cell that still holds the desk's own pattern, a plain line of a frame's side, and a plain
// line of a title bar. A cell under a window's inside, a title, a menu or a figure is left alone.
#define Uses_TBackground
#define Uses_TDeskTop
#define Uses_TFrame
#define Uses_TGroup
#define Uses_TProgram
#define Uses_TScreen
#define Uses_THardwareInfo
#define Uses_TWindow
#include <tvision/tv.h>

#include "desk_clock.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_mosh.h"
#include "desk_sprites.h"
#include "ega_theme.h"
#include "screen_text.h"
#include "sound/ears.h"
#include "sound/sound_host.h"
#include "sound/stream.h"
#include "wibwob_background.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

extern int api_pan_x();
extern int api_pan_y();

namespace {

using KV = std::map<std::string, std::string>;
using Clock = ww::Clock;

const int kStepMs = 80;
const int kFull = 7;          // eighths of a cell a pool or a drift can hold in one column
const int kWetSteps = 40;     // a window is being rained on when something landed on it this recently (3.2 s)

enum Kind { Clear, Drizzle, Rain, Snow };
const char* kKinds[] = {"clear", "drizzle", "rain", "snow"};
const char* kVerbs[] = {"", "drizzling", "raining", "snowing"};
const int kRates[] = {0, 12, 30, 12};   // drops for 1000 columns in one step, unless rate= says otherwise

struct Drop {
    double x, y, speed;       // desk cells; speed in rows for one step
    int units;                // eighths of a cell of water, laid on one column
    bool sky, snow;           // sky: slanted by the wind (a drip falls straight)
};
struct Trickle { bool right; double y; };                // down one side of a window, y in rows from its top
struct Bead { int col, wait; };                          // hanging under a window's bottom edge
const int kTrickleUnits = 3;                             // what a trickle and a bead carry

struct Wet {                                             // what the weather has left on one window
    std::string id;
    TRect at;                                            // its bounds when last seen, in desk cells
    std::vector<double> water, snow;                     // eighths of a cell, by column
    double spill[2] = {0, 0};                            // gone over a corner, not yet a trickle
    std::vector<Trickle> trickles;
    std::vector<Bead> beads;
    long hit = -kWetSteps;
    double sum(const std::vector<double>& v) const { double s = 0; for (double d : v) s += d; return s; }
    bool dry() const { return trickles.empty() && beads.empty() && sum(water) < 0.5 && sum(snow) < 0.5; }
};

struct Front { Kind kind = Clear; bool west = true; double done = 0; int steps = 0; };   // done: steps so far

struct Weather {
    bool heard = true;                                   // sound=0 rains without a sound
    bool on = false, clock = true, own = false;          // own: the desk makes its own weather, front after front
    Kind steady = Clear;                                 // falls everywhere, until told otherwise
    Front front;
    int calm = 0;                                        // steps of clear sky left before the next front of its own
    int rate = 0;                                        // 0: the kind's own
    double wind = 0;                                     // cells to the right for one row down
    uint32_t seed = 1, rng = 1;
    long step = 0;
    std::vector<Drop> drops;
    std::map<TWindow*, Wet> wet;
    int panX = 0, panY = 0;
    Clock::time_point last;
} g;

TWwdosApp* g_app = nullptr;

double chance() {   // xorshift, [0,1)
    g.rng ^= g.rng << 13; g.rng ^= g.rng >> 17; g.rng ^= g.rng << 5;
    return g.rng / 4294967296.0;
}
void sow(uint32_t seed) { g.seed = seed; g.rng = seed * 2654435761u ^ 0x5bd1e995u; if (!g.rng) g.rng = 1; }

// ---------------------------------------------------------------- the ground: which window owns each desk cell

const int kBare = -1, kSolid = -2;                       // kSolid: a mosh shard, which water passes behind
struct Ground {
    int w = 0, h = 0;
    std::vector<TWindow*> wins;                          // front to back
    std::vector<TRect> at;
    std::vector<int16_t> own;
    int owner(int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? kBare : own[(size_t)y * w + x]; }
};

Ground survey() {
    Ground s;
    TDeskTop* desk = TProgram::deskTop;
    if (!desk || !desk->first()) return s;
    s.w = desk->size.x; s.h = desk->size.y;
    s.own.assign((size_t)std::max(0, s.w * s.h), (int16_t)kBare);
    std::vector<std::pair<TRect, int>> stack;
    TView* v = desk->first();
    do {
        auto* win = dynamic_cast<TWindow*>(v);
        if (win && (win->state & sfVisible)) {
            bool shard = deskmosh::isShard(win);
            stack.push_back({win->getBounds(), shard ? kSolid : (int)s.wins.size()});
            if (!shard) { s.wins.push_back(win); s.at.push_back(win->getBounds()); }
        }
        v = v->next;
    } while (v != desk->first());
    for (auto it = stack.rbegin(); it != stack.rend(); ++it)
        for (int y = std::max(0, it->first.a.y); y < std::min(s.h, it->first.b.y); ++y)
            for (int x = std::max(0, it->first.a.x); x < std::min(s.w, it->first.b.x); ++x)
                s.own[(size_t)y * s.w + x] = (int16_t)it->second;
    return s;
}

// ---------------------------------------------------------------- the simulation

void letFall(double x, double y, int units) {
    if (units > 0 && g.drops.size() < 4000) g.drops.push_back({x, y, 1.0, units, false, false});
}

// Everything on a window comes down from where the window was.
void tip(Wet& w) {
    int n = (int)w.water.size();
    for (int c = 0; c < n; c += 2) {
        double u = w.water[c] + w.snow[c] + (c + 1 < n ? w.water[c + 1] + w.snow[c + 1] : 0);
        letFall(w.at.a.x + c, w.at.a.y - 1, (int)std::lround(u));
    }
    for (auto& t : w.trickles) letFall(t.right ? w.at.b.x : w.at.a.x - 1, w.at.a.y + (int)t.y, kTrickleUnits);
    for (auto& b : w.beads) letFall(w.at.a.x + b.col, w.at.b.y, kTrickleUnits);
    w = Wet();
}

// Follow the windows: a pan carries the water and the drops with it, any other move tips the pool off.
void follow(const Ground& s) {
    int px = api_pan_x(), py = api_pan_y(), dx = px - g.panX, dy = py - g.panY;
    g.panX = px; g.panY = py;
    if (dx || dy) for (auto& d : g.drops) { d.x -= dx; d.y -= dy; }
    std::map<TWindow*, Wet> now;
    for (size_t i = 0; i < s.wins.size(); ++i) {
        TWindow* win = s.wins[i];
        std::string id = g_app ? ww::deskIdOf(*g_app, win) : std::string();
        Wet w;
        auto it = g.wet.find(win);
        if (it != g.wet.end() && it->second.id == id) { w = std::move(it->second); g.wet.erase(it); }
        TPoint was = w.at.a, is = s.at[i].a;
        bool moved = is != was && (is.x != was.x - dx || is.y != was.y - dy);
        if (moved && !w.water.empty()) tip(w);
        size_t cols = (size_t)std::max(0, s.at[i].b.x - is.x);
        for (size_t c = cols; c < w.water.size(); ++c) letFall(is.x + (int)c, is.y - 1, (int)(w.water[c] + w.snow[c]));
        w.water.resize(cols, 0.0);
        w.snow.resize(cols, 0.0);
        w.id = id;
        w.at = s.at[i];
        now[win] = std::move(w);
    }
    for (auto& gone : g.wet) tip(gone.second);
    g.wet.swap(now);
}

Kind sky() { return g.front.steps ? g.front.kind : g.steady; }
int rateNow() { return g.rate ? g.rate : kRates[sky()]; }

// How hard it falls on column x, 0 to 1.3. A front is a band seven tenths of the desk wide: a squall at its
// leading edge, thinning behind.
double falling(double x, int cols) {
    if (!g.front.steps) return g.steady == Clear ? 0 : 1;
    double band = cols * 0.7, lead = g.front.done / g.front.steps * (cols + band);
    double u = (lead - (g.front.west ? x : cols - 1 - x)) / band;
    if (u < 0 || u > 1) return 0;
    return u < 0.08 ? u / 0.08 * 1.3 : 1.3 * (1 - u) + 0.25 * u;
}

// Rain is heard as hard as it falls over the whole desk; snow is silent.
void sounds() {
    double hard = 0;
    TDeskTop* desk = TProgram::deskTop;
    if (g.on && g.heard && desk && (sky() == Rain || sky() == Drizzle)) {
        for (int i = 0; i < 16; ++i) hard += falling((i + 0.5) * desk->size.x / 16, desk->size.x) / 16;
        hard = std::min(1.0, std::sqrt(rateNow() * hard / 120.0));
    }
    sound::mixer().setRain(sound::synthAudioEnabled() ? hard : 0);
    sound::ears().rain(hard, sound::clockMs());
}

void startFront(Kind kind, bool west, int ms) {
    g.front = {kind, west, 0, std::max(1, ms / kStepMs)};
    g.steady = Clear;
}

// The desk's own weather: a clear spell of one to four minutes, then a front.
void ownWeather() {
    if (!g.own || g.front.steps || --g.calm > 0) return;
    double k = chance();
    bool west = chance() < 0.6;
    startFront(k < 0.4 ? Drizzle : k < 0.8 ? Rain : Snow, west, 60000 + (int)(chance() * 40000));
    g.wind = (west ? 1 : -1) * chance() * 0.6;
}
int calmSpell() { return (60000 + (int)(chance() * 180000)) / kStepMs; }

void rainDown(const Ground& s) {
    Kind k = sky();
    if (k == Clear) return;
    // Slanted drops also start beyond the windward edge, or that corner of the desk would stay dry.
    int lean = k == Snow ? 0 : (int)(std::abs(g.wind) * s.h);
    int from = g.wind > 0 ? -lean : 0, to = g.wind < 0 ? s.w + lean : s.w;
    for (int x = from; x < to; ++x) {
        double hard = falling(std::max(0, std::min(s.w - 1, x)), s.w);
        if (hard <= 0 || chance() >= rateNow() * hard / 1000.0) continue;
        double speed = k == Snow ? 0.25 + 0.15 * chance() : k == Drizzle ? 0.7 + 0.2 * chance() : 1.2 + 0.6 * chance();
        g.drops.push_back({(double)x, -1, speed, 1, true, k == Snow});
    }
}

void land(const Ground& s, int win, int col, const Drop& d) {
    Wet& w = g.wet[s.wins[(size_t)win]];
    w.hit = d.sky ? g.step : w.hit;
    if (col < 0 || col >= (int)w.water.size()) return;
    w.water[(size_t)col] += d.snow ? 0 : d.units;
    if (!d.snow) return;
    // A flake rolls into the lower column beside it, so a drift has no spikes.
    int n = (int)w.snow.size(), c = col;
    if (c > 0 && w.snow[c - 1] < w.snow[c]) --c;
    else if (c + 1 < n && w.snow[c + 1] < w.snow[c]) ++c;
    w.snow[c] = std::min<double>(kFull, w.snow[c] + 0.5);
}

// Moves a drop one row; false when it is gone. Behind a window it falls unseen and comes out underneath.
bool fallOneRow(const Ground& s, Drop& d) {
    int x = (int)std::lround(d.x), y = (int)std::floor(d.y);
    int here = s.owner(x, y);
    if (d.sky && !d.snow) d.x += g.wind;
    if (d.snow) {
        double r = chance();
        int side = r < 0.15 ? -1 : r > 0.85 ? 1 : 0;
        if (std::abs(g.wind) > 0.05 && chance() < std::abs(g.wind)) side = g.wind > 0 ? 1 : -1;
        if (s.owner(x + side, y) == kBare && s.owner(x + side, y + 1) == s.owner(x, y + 1)) d.x += side;
    }
    d.y += 1;
    int nx = (int)std::lround(d.x), ny = y + 1;
    if (ny >= s.h) return false;
    int there = s.owner(nx, ny);
    if (there < 0 || there == here) return true;
    const TRect& r = s.at[(size_t)there];
    if (ny == r.a.y) { land(s, there, nx - r.a.x, d); return false; }
    if (here == kBare && nx != x) {                      // blown against a side of the frame
        Wet& w = g.wet[s.wins[(size_t)there]];
        w.hit = g.step;
        w.trickles.push_back({nx < x, (double)(ny - r.a.y)});
        return false;
    }
    return true;
}

void soak(Wet& w) {
    int n = (int)w.water.size(), h = w.at.b.y - w.at.a.y;
    if (!n) return;
    // Snow melts once it stops snowing, and faster in the rain.
    double melt = sky() == Snow && falling(w.at.a.x + n / 2, TProgram::deskTop->size.x) > 0 ? 0
                : g.step - w.hit < kWetSteps ? 0.06 : 0.02;
    for (int c = 0; melt > 0 && c < n; ++c) {
        double m = std::min(melt, w.snow[c]);
        w.snow[c] -= m; w.water[c] += m;
    }
    // The pool levels itself and leaves over both corners.
    for (int pass = 0; pass < 4; ++pass)
        for (int c = 0; c + 1 < n; ++c) {
            double move = (w.water[c] - w.water[c + 1]) * 0.45;
            w.water[c] -= move; w.water[c + 1] += move;
        }
    double over = 0;
    for (int c = 0; c < n; ++c) {
        if (w.water[c] > kFull) { over += w.water[c] - kFull; w.water[c] = kFull; }
        w.water[c] = std::max(0.0, w.water[c] - 0.002);  // the air takes the last of it
    }
    for (int side = 0; side < 2; ++side) {
        double& edge = w.water[side ? n - 1 : 0];
        double out = edge * 0.3;
        edge -= out;
        w.spill[side] += out + over / 2;
        while (w.spill[side] >= kTrickleUnits) { w.spill[side] -= kTrickleUnits; w.trickles.push_back({side == 1, 0}); }
    }
    // Trickles take two steps for a row, then hang under the bottom edge for a moment as beads.
    for (size_t i = 0; i < w.trickles.size();) {
        Trickle& t = w.trickles[i];
        t.y += 0.5;
        if (t.y < h) { ++i; continue; }
        int in = std::min(n - 1, (int)(chance() * 5));
        w.beads.push_back({t.right ? n - 1 - in : in, 3 + (int)(chance() * 10)});
        w.trickles.erase(w.trickles.begin() + (long)i);
    }
    for (size_t i = 0; i < w.beads.size();) {
        Bead& b = w.beads[i];
        if (--b.wait > 0) { ++i; continue; }
        // It starts on the window's last row, so a title bar directly under it still catches it.
        letFall(w.at.a.x + b.col, w.at.b.y - 1, kTrickleUnits);
        w.beads.erase(w.beads.begin() + (long)i);
    }
}

void advance() {
    Ground s = survey();
    if (s.own.empty()) return;
    follow(s);
    ++g.step;
    ownWeather();
    if (g.front.steps && ++g.front.done > g.front.steps) {
        g.front = Front();
        g.calm = calmSpell();
    }
    rainDown(s);
    size_t keep = 0;
    for (size_t i = 0; i < g.drops.size(); ++i) {
        Drop d = g.drops[i];
        double before = std::floor(d.y), part = d.y - before + d.speed;
        d.y = before;
        bool lives = d.x > -s.w && d.x < 2 * s.w && d.y > -s.h;
        for (; lives && part >= 1; part -= 1) lives = fallOneRow(s, d);
        if (!lives) continue;
        d.y += part;
        g.drops[keep++] = d;
    }
    g.drops.resize(keep);
    bool dry = g.drops.empty();
    for (auto* win : s.wins) { Wet& w = g.wet[win]; soak(w); dry = dry && w.dry(); }
    if (dry && sky() == Clear && !g.own) g.on = false;   // the last of it has gone; nothing is left to draw
}

// ---------------------------------------------------------------- drawing

struct Mark { int x, y; const char* glyph; bool snow; int frameOf; };   // frameOf: window whose frame line it is on, or kBare
const char* kEighths[] = {"", "▁", "▂", "▃", "▄", "▅", "▆", "▇"};

std::vector<Mark> marks(const Ground& s) {
    std::vector<Mark> out;
    for (size_t i = 0; i < s.wins.size(); ++i) {
        auto it = g.wet.find(s.wins[i]);
        if (it == g.wet.end()) continue;
        const Wet& w = it->second;
        const TRect& r = s.at[i];
        int n = std::min((int)w.water.size(), r.b.x - r.a.x), h = r.b.y - r.a.y;
        const char* title = s.wins[i]->getTitle(n);
        int len = title ? strwidth(title) : 0, t0 = (n - len) / 2 - 1, t1 = t0 + len + 1;
        for (int c = 0; c < n; ++c) {
            // A ripple crosses the surface, one column in nine at a time.
            double water = w.water[c] >= 1 && (c + g.step / 4) % 9 == 0 ? w.water[c] + 0.6 : w.water[c];
            int level = std::min(kFull, (int)(water + w.snow[c] + 0.25));
            if (level < 1) continue;
            bool snow = w.snow[c] >= 0.75;
            // It stands in the row above the title bar where that row is bare desk, else it shows in the bar's line.
            if (r.a.y > 0 && s.owner(r.a.x + c, r.a.y - 1) == kBare) out.push_back({r.a.x + c, r.a.y - 1, kEighths[level], snow, kBare});
            else if ((c < t0 || c > t1) && (c + g.step / 6) % 3) out.push_back({r.a.x + c, r.a.y, snow ? "*" : "≈", snow, (int)i});
        }
        for (const auto& t : w.trickles) {
            int y = r.a.y + (int)t.y;
            const char* drop = t.y - (int)t.y < 0.5 ? "'" : ".";
            int outside = t.right ? r.b.x : r.a.x - 1;
            if (y >= r.b.y) continue;
            if (outside >= 0 && outside < s.w && s.owner(outside, y) == kBare) out.push_back({outside, y, drop, false, kBare});
            else if (y > r.a.y) out.push_back({t.right ? r.b.x - 1 : r.a.x, y, ":", false, (int)i});
        }
        for (const auto& b : w.beads) if (h > 0) out.push_back({r.a.x + b.col, r.b.y, "'", false, kBare});
    }
    const char* rain = g.wind > 0.3 ? "\\" : g.wind < -0.3 ? "/" : "|";
    for (const auto& d : g.drops) {
        double part = d.y - std::floor(d.y);
        const char* glyph = d.snow ? ((int)d.x % 3 ? "·" : "*") : !d.sky || d.speed < 1 ? (part < 0.5 ? "'" : ".") : rain;
        out.push_back({(int)std::lround(d.x), (int)std::floor(d.y), glyph, d.snow, kBare});
    }
    return out;
}

int light(uint32_t c) { return (int)(((c >> 16) & 255) * 299 + ((c >> 8) & 255) * 587 + (c & 255) * 114) / 1000; }

// Water and snow in the theme's own colours, as 24-bit values (docs/development/terminals.md), light on a dark
// cell and dark on a light one.
void paint(TScreenCell& cell, const Mark& m) {
    TColorRGB under;
    int back = 0;
    if (sprites::backgroundUnder(cell, under)) {
        back = light(under);
        if (m.frameOf == kBare) cell.attribute.setBackground(under);
    }
    int pick = m.snow ? 15 : ww::isEga() ? 11 : 7;
    if (std::abs(light((uint32_t)ww::egaRGB(pick)) - back) < 60) pick = back < 128 ? 15 : ww::isEga() && !m.snow ? 1 : 0;
    cell.attribute.setForeground(ww::egaRGB(pick));
    cell.attribute.setStyle(0);
    cell.character.initWithMultiByteChar(TStringView(m.glyph));
}

struct Shown { size_t at; TScreenCell truth, drawn; };
std::vector<Shown> g_up;                                 // in the buffer now
std::vector<Shown> g_last;                               // what the last show left on the terminal
TScreenCell* g_buffer = nullptr;
size_t g_cells = 0;
double g_showUs = 0;
long g_sent = 0;                                         // cells handed to the terminal since the start

void lift() {
    if (g_up.empty()) return;
    if (TScreen::screenBuffer == g_buffer && (size_t)TScreen::screenWidth * TScreen::screenHeight == g_cells)
        for (const auto& u : g_up) if (g_buffer[u.at] == u.drawn) g_buffer[u.at] = u.truth;
    g_up.clear();
}

void send(size_t at) {
    int W = TScreen::screenWidth;
    THardwareInfo::screenWrite((ushort)(at % W), (ushort)(at / W), TScreen::screenBuffer + at, 1);
    ++g_sent;
}

void show() {
    lift();
    if (!g.on && g_last.empty()) return;
    TDeskTop* desk = TProgram::deskTop;
    if (!desk || !TScreen::screenBuffer) return;
    auto t0 = Clock::now();
    int W = TScreen::screenWidth, H = TScreen::screenHeight;
    if (g_buffer != TScreen::screenBuffer || g_cells != (size_t)W * H) g_last.clear();   // a new, blank screen
    g_buffer = TScreen::screenBuffer;
    g_cells = (size_t)W * H;
    if (g.on) {
        Ground s = survey();
        auto* back = dynamic_cast<TWibWobBackground*>(desk->background);
        std::string bare = " ";
        if (desk->background) {
            TScreenCell c{};
            c.character.initWithChar(back ? back->getPattern() : desk->background->pattern);
            bare = ww::cellText(c);
        }
        // A floor that a feature paints (the sun, downstairs) is bare desk all the same; a sprite on it is not.
        std::vector<std::vector<TScreenCell>> floors((size_t)s.h);
        auto floorAt = [&](int x, int y) -> const TScreenCell* {
            auto& row = floors[(size_t)y];
            if (row.empty()) {
                row.resize((size_t)s.w + 1);
                if (!TWibWobBackground::floor || !TWibWobBackground::floor(y, row.data(), s.w)) row.resize(1);
            }
            return row.size() > 1 ? &row[(size_t)x] : nullptr;
        };
        for (const Mark& m : marks(s)) {
            int x = desk->origin.x + m.x, y = desk->origin.y + m.y;
            if (m.x < 0 || m.y < 0 || m.x >= s.w || m.y >= s.h || x >= W || y >= H) continue;
            if (s.owner(m.x, m.y) != m.frameOf) continue;
            size_t at = (size_t)y * W + x;
            const TScreenCell& now = g_buffer[at];
            std::string text = ww::cellText(now);
            if (m.frameOf == kBare) {
                // The desk's own pattern in its own colours, or in a window's shadow: anything else was put there.
                const TScreenCell* floor = floorAt(m.x, m.y);
                if (text != (floor ? ww::cellText(*floor) : bare)) continue;
                if (floor ? now.attribute != floor->attribute && !(now.attribute.getStyle() & slWindowShadow) : back && now.attribute != back->baseAttr() && !(now.attribute.getStyle() & slWindowShadow)) continue;
            } else if (!s.wins[(size_t)m.frameOf]->frame || (text != "═" && text != "─" && text != "║" && text != "│")) continue;
            Shown u{at, now, now};
            paint(u.drawn, m);
            g_buffer[at] = u.drawn;                      // a second mark on this cell now fails the test above
            g_up.push_back(u);
        }
        std::sort(g_up.begin(), g_up.end(), [](const Shown& a, const Shown& b) { return a.at < b.at; });
    }
    // Hand over only what differs from the last time: new marks, and cells a mark has left.
    size_t o = 0;
    for (const auto& u : g_up) {
        for (; o < g_last.size() && g_last[o].at < u.at; ++o) send(g_last[o].at);
        bool same = o < g_last.size() && g_last[o].at == u.at;
        if (!same || !(g_last[o].drawn == u.drawn)) send(u.at);
        if (same) ++o;
    }
    for (; o < g_last.size(); ++o) send(g_last[o].at);
    g_last = g_up;
    double us = std::chrono::duration<double, std::micro>(Clock::now() - t0).count();
    g_showUs = g_showUs == 0 ? us : g_showUs * 0.98 + us * 0.02;
}

// ---------------------------------------------------------------- the command

std::string plain(TWindow* w) {
    const char* t = w->getTitle(200);
    return t && *t ? t : "an untitled window";
}
std::string number(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }

std::string state() {
    Ground s = survey();
    if (g.on) follow(s);
    Kind k = sky();
    std::string wins, on, pools, drifts;
    double water = 0;
    for (auto* win : s.wins) {
        auto it = g.wet.find(win);
        if (!g.on || it == g.wet.end()) continue;
        const Wet& w = it->second;
        bool wet = g.step - w.hit < kWetSteps;
        if (w.dry() && !wet) continue;
        double sum = w.sum(w.water), snow = w.sum(w.snow), deep = 0;
        for (size_t c = 0; c < w.water.size(); ++c) deep = std::max(deep, w.water[c] + w.snow[c]);
        water += sum;
        wins += std::string(wins.empty() ? "" : ",") + "{\"id\":\"" + json_escape(w.id) + "\",\"title\":\"" + json_escape(plain(win)) +
                "\",\"falling_on\":" + (wet ? "true" : "false") + ",\"water\":" + number(sum) + ",\"snow\":" + number(snow) +
                ",\"deepest\":" + number(deep) + ",\"trickles\":" + std::to_string(w.trickles.size() + w.beads.size()) + "}";
        if (wet) on += (on.empty() ? "" : ", ") + plain(win);
        if (sum >= 1) pools += (pools.empty() ? "" : ", ") + plain(win);
        if (snow >= 1) drifts += (drifts.empty() ? "" : ", ") + plain(win);
    }
    std::string says;
    if (!g.on) says = "the weather is off";
    else if (!on.empty() && k != Clear) says = std::string("it is ") + kVerbs[k] + " on " + on;
    else if (k != Clear && g.front.steps && g.front.done < g.front.steps * 0.2) says = std::string("a front of ") + kKinds[k] + " is coming from the " + (g.front.west ? "west" : "east");
    else if (k != Clear) says = std::string("it is ") + kVerbs[k] + " on the bare desk";
    else says = g.drops.empty() ? "the sky is clear" : "the sky is clear and the last drops are falling";
    if (!pools.empty()) says += "; water lies on " + pools;
    if (!drifts.empty()) says += "; snow lies on " + drifts;
    std::string out = std::string("{\"on\":") + (g.on ? "true" : "false") + ",\"says\":\"" + json_escape(says) + "\",\"sky\":\"" + kKinds[k] +
        "\",\"own\":" + (g.own ? "true" : "false") + ",\"front\":";
    if (g.front.steps) {
        double cols = std::max(1, s.w), band = cols * 0.7, p = g.front.done / g.front.steps, lead = p * (cols + band);
        int a = (int)std::max(0.0, lead - band), b = (int)std::min(cols, lead);
        if (!g.front.west) { int t = a; a = (int)cols - b; b = (int)cols - t; }
        out += std::string("{\"from\":\"") + (g.front.west ? "west" : "east") + "\",\"x0\":" + std::to_string(a) + ",\"x1\":" + std::to_string(b) +
               ",\"passed\":" + std::to_string((int)(p * 100)) + ",\"ms_left\":" + std::to_string((int)(g.front.steps - g.front.done) * kStepMs) + "}";
    } else out += "null";
    if (g.own && !g.front.steps) out += ",\"next_front_ms\":" + std::to_string(g.calm * kStepMs);
    char wind[16]; std::snprintf(wind, sizeof wind, "%.2f", g.wind);
    return out + ",\"wind\":" + wind + ",\"rate\":" + std::to_string(rateNow()) + ",\"seed\":" + std::to_string(g.seed) +
           ",\"step\":" + std::to_string(g.step) + ",\"step_ms\":" + std::to_string(kStepMs) + ",\"clock\":" + (g.clock ? "true" : "false") +
           ",\"drops\":" + std::to_string(g.drops.size()) + ",\"water\":" + number(water) + ",\"windows\":[" + wins +
           "],\"cells_sent\":" + std::to_string(g_sent) + ",\"show_us\":" + number(g_showUs) + "}";
}

void begin() {
    if (g.on) return;
    g.on = true;
    g.step = 0;
    g.drops.clear();
    g.wet.clear();
    g.panX = api_pan_x();
    g.panY = api_pan_y();
    g.last = Clock::now();
}

std::string exec(TWwdosApp&, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    auto str = [&](const char* k, const char* def) { auto it = kv.find(k); return it == kv.end() || it->second.empty() ? std::string(def) : it->second; };
    auto has = [&](const char* k) { return kv.find(k) != kv.end(); };
    std::string action = name == "get_weather" ? "state" : str("action", "state");
    if (action == "state") return state();
    if (action == "toggle") action = g.on ? "off" : "own";

    // Read everything before changing anything, so a refused command leaves the weather as it was.
    int rate = std::atoi(str("rate", "0").c_str()), ms = std::atoi(str("ms", "75000").c_str());
    double wind = std::atof(str("wind", "0").c_str());
    std::string from = str("from", "west"), kindName = action == "front" ? str("kind", "rain") : action;
    int kind = -1;
    for (int i = Drizzle; i <= Snow; ++i) if (kindName == kKinds[i]) kind = i;
    bool known = action == "off" || action == "clear" || action == "own" || action == "step" || action == "front" || kind > 0;
    if (!known) return "err action is state, rain, drizzle, snow, front, own, clear, step, toggle or off";
    if (action == "front" && kind < 0) return "err kind is rain, drizzle or snow";
    if (from != "west" && from != "east") return "err from is west or east";
    if (has("rate") && (rate < 1 || rate > 200)) return "err rate goes from 1 to 200 drops for 1000 columns a step";
    if (has("ms") && (ms < 400 || ms > 3600000)) return "err ms goes from 400 to 3600000";
    if (!(wind >= -1 && wind <= 1)) return "err wind goes from -1 (leaning west) to 1 (leaning east)";

    if (action == "off") {
        g.on = g.own = false;
        g.steady = Clear;
        g.front = Front();
        g.drops.clear();
        g.wet.clear();
        g.clock = true;
        sounds();
        show();                                          // hands the true cells back to the terminal
        return state();
    }
    if (action == "step") {
        if (!g.on) return "err the weather is off";
        int n = std::max(1, std::min(20000, std::atoi(str("n", "1").c_str())));
        for (int i = 0; i < n && g.on; ++i) advance();
        sounds();
        return state();
    }
    if (action == "clear") {                             // the sky stops; what lies on the desk drains away
        g.own = false;
        g.steady = Clear;
        g.front = Front();
        sounds();
        return state();
    }
    begin();
    if (has("seed")) sow((uint32_t)std::strtoul(str("seed", "1").c_str(), nullptr, 10));
    else if (g.step == 0) sow((uint32_t)ww::dice());
    g.clock = str("clock", "1") != "0";
    g.own = action == "own";
    g.rate = rate;
    g.wind = has("wind") ? wind : action == "front" ? (from == "west" ? 0.4 : -0.4) : 0;
    g.front = Front();
    g.steady = Clear;
    if (g.own) g.calm = 1;                               // the first front sets out at once, so asking shows something
    else if (action == "front") startFront((Kind)kind, from == "west", ms);
    else g.steady = (Kind)kind;
    g.heard = str("sound", "1") != "0";
    sounds();
    return state();
}

void tick(TWwdosApp&) {
    if (!g.on || !g.clock) return;
    auto now = Clock::now();
    // A desk that was busy for a while does not run through the weather it missed.
    for (int n = 0; n < 4 && now - g.last >= std::chrono::milliseconds(kStepMs); ++n) {
        g.last += std::chrono::milliseconds(kStepMs);
        advance();
        sounds();
    }
    if (now - g.last >= std::chrono::milliseconds(kStepMs)) g.last = now;
}

}  // namespace

WW_DESK_FEATURE(weather) {
    f.commands = {
        {"weather", "Weather over the whole desk (docs/desk-weather.md): action=rain|drizzle|snow falls everywhere until told otherwise, front crosses once (kind=rain|drizzle|snow from=west|east ms=), own makes its own weather, front after front, clear stops the sky and lets the desk dry, off takes it all away now, toggle, state; rain is heard, as hard as it falls (sound=0: not), snow is silent; rate=1..200 wind=-1..1 seed=; clock=0 holds time and step n= moves it. Answers with get_weather's state", false},
        {"get_weather", "What is falling, where the front is, and which windows it falls on with the water and snow lying on each; says= is one sentence. Changes nothing", false},
    };
    f.exec = exec;
    f.start = [](TWwdosApp& app) { g_app = &app; };
    f.tick = tick;
    f.menu = {{"Wea~t~her on/off", "weather action=toggle"}};
    f.screenShow = show;
    f.screenLift = lift;
}
