// Downstairs (docs/downstairs.md): every window is the roof of a building, and the floor of the desk is the
// street between them. Wib and Wob walk about down there. An `eyes` window shows what Wib sees.
//
// The desk is looked at from E units above its middle. A window stays where it is on the screen, at the height
// of its roof, so its walls lean in towards the middle on their way down. One unit is a column wide and half a
// row tall. What each cell of the street looks like is kept until a window or the sun moves; the light the two
// of them carry is added every tick. There is one way to colour a point (surface), used from above and below.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TBackground
#define Uses_TWindow
#define Uses_TFrame
#define Uses_TKeys
#include "app_api.h"
#include "art_view.h"
#include "cell_canvas.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "wibwob_background.h"

#include <cstdlib>
#include <cstring>
#include <deque>
#include <random>
#include <memory>
#include <sstream>

namespace {

using cells::Canvas;
using Clock = ww::Clock;
const float kHigh = 230, kPi = 3.14159265f, kFov = 1.35f, kReach = 46;     // how high we look from; how far their lamp goes
const double kStep = .08;
const int kGap = 7;                                                         // how far behind the second one walks

struct Vec { float x, y, z; };
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float size(Vec a) { return std::sqrt(dot(a, a)); }

struct Box { float lo[3], hi[3]; TWindow* w; std::string title; int hue {0}; };
struct Tall { float now, lift; };                                           // of a window's building; lift while it lands
struct Person { float x {0}, y {0}; int ink; const char* face; };
struct Spot { float lum {0}; int hue {0}, id {-9}; Vec at {}, out {}; float pale {0}; bool sunny {false}; };
struct Line { int who; std::string text; double left; };

struct State {
    bool on {false}, walk {true}, hush {false}, pen {false}, empty {false}, boxed {false}, indoors {false};
    int talk {-1};                                                          // whose mouth a script moves
    double hour {15}, rate {0};
    int W {0}, H {0}, panX {0}, panY {0};
    float deep {0};
    std::vector<Box> town;
    std::map<TWindow*, Tall> tall;
    std::map<TWindow*, int> paint;                                          // the colour somebody gave its walls
    std::vector<TWindow*> bare;                                             // windows whose usual shadow is put away
    std::vector<Spot> spots;
    std::vector<unsigned char> shut;                                        // cells of the street nobody can stand on
    std::vector<TRect> were;
    double drawnHour {-1};
    std::unique_ptr<Canvas> floor;
    Person p[2] {{0, 0, 13, "◕⚆"}, {0, 0, 14, "⚆◕"}};
    bool here {false};
    float yaw {0}, pitch {0}, wantYaw {0}, wantPitch {0};
    int goalX {-1}, goalY {-1};
    double pause {0}, steer {0}, shutFor {0}, since {0}, quiet {0};
    std::deque<Line> lines;
    TPoint arrow {80, 25};
    std::mt19937 dice;
    Clock::time_point last;
    double due {0};
} g;

bool (*floorBelow)(int, TScreenCell*, int) = nullptr;                       // whoever painted the floor before us

float chance(int a, int b) { return (float) art::hash(a, b); }
float clamp(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
float ease(float t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }

// ---------------------------------------------------------------- light

struct Hit { float far; int box, face; };                                   // face: 1 across, 2 along, 3 the top
Hit cast(Vec o, Vec d, float far, int skip = -1, bool any = false) {
    Hit best {far, -1, 0};
    const float from[3] = {o.x, o.y, o.z}, to[3] = {d.x, d.y, d.z};
    for (int k = 0; k < (int) g.town.size(); ++k) {
        if (k == skip) continue;
        const Box& b = g.town[k];
        float lo = 1e-3f, hi = best.far;
        int face = 0;
        for (int q = 0; q < 3 && lo < hi; ++q) {
            if (std::fabs(to[q]) < 1e-7f) { if (from[q] < b.lo[q] || from[q] > b.hi[q]) hi = -1; continue; }
            float in = (b.lo[q] - from[q]) / to[q], out = (b.hi[q] - from[q]) / to[q];
            if (in > out) std::swap(in, out);
            if (in > lo) { lo = in; face = q + 1; }
            hi = std::min(hi, out);
        }
        if (lo < hi && face) { best = {lo, k, face}; if (any) return best; }
    }
    return best;
}

// The sun at this hour, and how much of it there is: 0 at night, 1 by the middle of the morning.
struct Sky { Vec sun; float day; };
Sky sky() {
    const float u = (float) (g.hour - 6) / 14 * kPi, up = std::sin(u);
    if (g.hour <= 6 || g.hour >= 20) return {{0, 0, 1}, 0};
    Vec s {-std::cos(u), -.55f, std::max(.35f, up)};
    return {s * (1 / size(s)), clamp(up * 3, 0, 1)};
}

Spot surface(Vec at, Hit h, const Sky& s, bool near) {
    Spot o;
    o.at = at;
    o.out = {0, 0, 1};
    if (h.box >= 0 && h.face == 1) o.out = {at.x > (g.town[h.box].lo[0] + g.town[h.box].hi[0]) / 2 ? 1.f : -1.f, 0, 0};
    if (h.box >= 0 && h.face == 2) o.out = {0, at.y > (g.town[h.box].lo[1] + g.town[h.box].hi[1]) / 2 ? 1.f : -1.f, 0};
    const Vec off = at + o.out * .03f;
    float sun = s.day * dot(o.out, s.sun);
    if (sun > 0 && cast(off, s.sun, 400, h.box, true).box >= 0) sun = 0;
    sun = std::max(0.f, sun);
    float open = 0;                                                         // how much sky can be seen from here
    for (int q = 0; q < 6; ++q) {
        const float a = q * 1.0472f + .3f;
        open += cast(off, {std::cos(a) * .55f + o.out.x * .6f, std::sin(a) * .55f + o.out.y * .6f, .83f}, 70, h.face == 3 ? h.box : -1, true).box < 0;
    }
    open = .3f + .7f * open / 6;
    const float lamps = .32f - .25f * s.day;                                // rooms with the light on
    if (h.box < 0) {
        float edge = 99;
        for (const Box& b : g.town) if (b.lo[2] < 1) edge = std::min(edge, std::max(std::max(b.lo[0] - at.x, at.x - b.hi[0]), std::max(b.lo[1] - at.y, at.y - b.hi[1])));
        o.pale = edge < 2.4f ? .66f : .56f;
        o.id = edge < 2.4f;
        if (near) { o.id = ((int) std::floor((at.x + g.panX) / 3) * 31 + (int) std::floor((at.y + g.panY * 2) / 3) * 17) % 97 + 200; o.pale += .05f * (chance(o.id, 3) - .5f); }
    } else if (h.face == 3) {
        o.pale = .5f; o.hue = 1; o.id = h.box * 100000 + 1003;
    } else {
        const Box& b = g.town[h.box];
        const int side = h.face == 1 ? 1 : 0;
        const float along = (side ? at.y : at.x) - b.lo[side], length = b.hi[side] - b.lo[side];
        const int bays = std::max(2, (int) std::lround(length / 5));
        const float u = along / length * bays, z = (at.z - b.lo[2]) / 5;
        const int bay = (int) std::floor(u), storey = (int) std::floor(z);
        const float fu = u - bay, fz = z - storey;
        o.pale = h.box % 3 ? .62f : .5f;
        o.hue = b.hue;
        o.id = h.box * 100000 + h.face * 20000 + 1000;
        if (b.hi[2] - at.z < 1) { o.id += 9000; o.pale = .8f; }
        else if (fu > .2f && fu < .8f && fz > .25f && fz < .82f) {
            o.id += storey * 100 + bay + 1;
            if (near) o.id += (fu > .5f ? 30000 : 0) + (fz > .62f ? 50000 : 0);
            if (chance((int) (b.title.size() * 53) + bay, storey * 7 + h.face) < lamps) { o.lum = fz < .55f || !near ? .85f : .7f; o.hue = 2; return o; }
            o.pale = fz > .5f ? .17f : .12f;
            o.hue = b.hue ? b.hue : 1;
        }
    }
    o.sunny = sun > .05f;
    o.lum = o.pale * ((.22f + .3f * s.day) * open + 1.15f * sun);
    return o;
}

Vec facing() { const float c = std::cos(g.pitch); return {std::cos(g.yaw) * c, std::sin(g.yaw) * c, std::sin(g.pitch)}; }
Vec eye() { return {g.p[0].x, g.p[0].y, 1.9f}; }

// Their lamp: ahead of them, as far as it goes, and never through a wall.
void lamp(Spot& o, const Sky& s, float lum, float& out, int& hue) {
    out = lum; hue = o.hue;
    if (g.indoors || g.empty || !o.pale) return;
    const Vec v = o.at + eye() * -1;
    const float far = size(v) + 1e-5f;
    if (far > kReach) return;
    const float ahead = dot(v, facing()) / far - std::cos(kFov / 2 * .92f);
    if (ahead <= 0) return;
    const float own = (.1f + .7f * (1 - s.day * (g.boxed ? .6f : 1))) * std::min(1.f, ahead * 9) * (1 - far * far / kReach / kReach);
    if (own < .02f || cast(eye(), v * (1 / far), far - .2f, -1, true).box >= 0) return;
    out += o.pale * own;
    if (own > .12f && !o.sunny && !o.hue) hue = 2;
}

// ---------------------------------------------------------------- cells

struct Tone { const char* mark; unsigned char ink, paper; };
const std::vector<Tone> kTones[] = {
    {{" ", 0, 0}, {"░", 8, 0}, {"▒", 8, 0}, {"▓", 8, 0}, {"░", 7, 8}, {"▒", 7, 8}, {"▓", 7, 8}, {" ", 7, 7}, {"░", 15, 7}, {"▒", 15, 7}, {"▓", 15, 7}, {" ", 15, 15}},
    {{" ", 0, 0}, {"░", 1, 0}, {"▒", 1, 0}, {"▓", 1, 0}, {" ", 1, 1}, {"░", 9, 1}, {"▒", 9, 1}, {"▓", 9, 1}, {"░", 7, 9}, {"▒", 7, 9}, {"░", 15, 9}, {"▒", 15, 9}, {"▓", 15, 9}, {" ", 15, 15}},
    {{" ", 0, 0}, {"░", 6, 0}, {"▒", 6, 0}, {"▓", 6, 0}, {" ", 6, 6}, {"░", 14, 6}, {"▒", 14, 6}, {"▓", 14, 6}, {"░", 15, 14}, {"▒", 15, 14}, {"▓", 15, 14}, {" ", 15, 15}},
#define WW_WALL(dark, light) {{" ", 0, 0}, {"░", dark, 0}, {"▒", dark, 0}, {"▓", dark, 0}, {" ", dark, dark}, {" ", dark, dark}, {"░", light, dark}, {"▒", light, dark}, {"▓", light, dark}, {" ", light, light}, {" ", light, light}, {"░", 15, light}}
    WW_WALL(1, 9), WW_WALL(2, 10), WW_WALL(3, 11), WW_WALL(4, 12), WW_WALL(5, 13), WW_WALL(6, 14),
#undef WW_WALL
};
const char* const kWalls[] = {"blue", "green", "cyan", "red", "magenta", "yellow"};      // from hue 3 on
float grain(int x, int y) {
    static const int b[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    return b[y & 3][x & 3] / 16.f - .47f;
}

// Shades of one colour, and a line wherever one thing stops and the next begins. id < 0 is left out of the lines.
struct Shot {
    int W, H;
    std::vector<float> lum;
    std::vector<int> hue, id;
    Shot(int w, int h) : W(w), H(h), lum((size_t) w * h), hue(lum.size()), id(lum.size(), -9) {}
    int name(int x, int y) const { return id[(size_t) std::min(y, H - 1) * W + std::min(x, W - 1)]; }
    // The piece of line in a cell, or none: where one thing stops and the next begins.
    const char* line(int x, int y) const {
        static const char* const join[16] = {"", "─", "│", "┐", "─", "─", "┌", "┬", "│", "┘", "│", "┤", "└", "┴", "├", "┼"};
        auto right = [&](int x, int y) { return x + 1 < W && y < H && name(x, y) != name(x + 1, y) && !(x && name(x - 1, y) != name(x, y)); };
        auto under = [&](int x, int y) { return y + 1 < H && x < W && name(x, y) != name(x, y + 1) && !(y && name(x, y - 1) != name(x, y)); };
        const int k = name(x, y) == -5 ? 0 : right(x, y) * 8 + under(x + 1, y) * 4 + right(x, y + 1) * 2 + under(x, y);
        return k == 1 || k == 8 || (k & (k - 1)) ? join[k] : nullptr;
    }
    void draw(Canvas& c) const {
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
            const size_t i = (size_t) y * W + x;
            const auto& tones = kTones[hue[i]];
            const int n = (int) tones.size();
            Tone t = tones[(int) clamp(lum[i] * (n - 1) + .5f + grain(x, y) * .45f, 0, n - 1)];
            if (id[i] == -9) { c.put(x, y, " ", 1, 1); continue; }
            if (const char* mark = line(x, y)) {
                if (*t.mark == '\xE2' && (!strcmp(t.mark, "▓") || !strcmp(t.mark, "▒"))) t.paper = t.ink;
                t.mark = mark;
                t.ink = t.paper == 1 ? 9 : t.paper == 8 || t.paper == 15 ? 7 : t.paper == 6 ? 14 : t.paper == 9 ? 1 : t.paper > 9 && t.paper < 15 ? t.paper - 8 : t.paper > 1 && t.paper < 6 ? t.paper + 8 : 8;
            }
            c.put(x, y, t.mark, t.ink, t.paper);
        }
    }
};

// Wib or Wob from box lines at any size: a block with a notch, an eye in each horn, three legs.
void being(Canvas& c, float middle, float feet, int w, int h, int who, bool talking) {
    w = std::max(7, w) | 1;
    h = std::max(5, h);
    const int leg = std::max(1, (int) std::lround(h * .22)), n = std::max(1, (int) std::lround((h - leg) * .33)), b = h - leg - 1;
    const int a = std::max(2, (int) std::lround(w * .31)), z = w - 1 - a, ink = g.p[who].ink;
    const int left = (int) std::lround(middle) - w / 2, top = (int) std::lround(feet) - h + 1;
    auto dot = [&](int x, int y, const char* s) { c.put(left + x, top + y, s, 0, ink); };       // filled, as they are everywhere else
    for (int y = 0; y <= b; ++y) for (int x = 0; x < w; ++x) if (y >= n || x <= a || x >= z) dot(x, y, " ");
    for (int x = 0; x < w; ++x) { dot(x, x <= a || x >= z ? 0 : n, "─"); dot(x, b, "─"); }
    for (int y = 1; y < b; ++y) { dot(0, y, "│"); dot(w - 1, y, "│"); if (y < n) { dot(a, y, "│"); dot(z, y, "│"); } }
    dot(0, 0, "┌"); dot(z, 0, "┌"); dot(a, 0, "┐"); dot(w - 1, 0, "┐"); dot(a, n, "└"); dot(z, n, "┘"); dot(0, b, "└"); dot(w - 1, b, "┘");
    for (int x : {w / 5, w / 2, w - 1 - w / 5}) { dot(x, b, "┬"); for (int y = b + 1; y < h; ++y) c.put(left + x, top + y, "│", ink); }
    const int look = n > 1 ? std::min(n - 1, std::max(1, (int) std::lround(n * .75))) : 1;
    dot(std::max(1, a / 2), look, who ? "⚆" : "◕");
    dot(std::min(w - 2, (z + w) / 2), look, who ? "◕" : "⚆");
    dot(w / 2, std::min(b - 1, n + std::max(1, (b - n) / 2)), talking ? "▿" : "‿");
}

// ---------------------------------------------------------------- the town

void say(int who, const std::string& text, bool next = false) {             // next: after whatever is being said
    if (g.hush) return;
    if (!next) g.lines.clear();
    g.lines.push_back({who, text, 1.6 + text.size() * .06});
}

std::string titleOf(TWindow* w) {
    const char* t = w->getTitle(60);
    std::string s = t ? t : "";
    if (!s.empty()) return s;
    const char* kind = artKind(w);
    return kind ? kind : "no name";
}

std::vector<TWindow*> windows() {                                           // front first
    std::vector<TWindow*> out;
    TView* first = TProgram::deskTop->first();
    for (TView* v = first; v; v = v->next == first ? nullptr : v->next)
        if (auto* w = dynamic_cast<TWindow*>(v)) if (w->state & sfVisible) out.push_back(w);
    return out;
}

float above() { return kHigh + 4000 * std::pow(1 - g.deep, 3.f); }

// The buildings as they stand this tick. True when anything about them is different.
bool build() {
    TDeskTop* desk = TProgram::deskTop;
    const auto all = windows();
    const float E = above();
    bool same = all.size() == g.town.size() && g.W == desk->size.x && g.H == desk->size.y && g.deep >= 1;
    if (g.W != desk->size.x || g.H != desk->size.y) {
        g.W = desk->size.x; g.H = desk->size.y;
        g.floor = std::make_unique<Canvas>(g.W, g.H, 1);
    }
    std::map<TWindow*, Tall> tall;
    std::vector<TRect> are;
    std::vector<Box> town;
    for (size_t i = 0; i < all.size(); ++i) {
        TWindow* w = all[i];
        if (w->state & sfShadow) { w->setState(sfShadow, False); g.bare.push_back(w); }
        const float want = 12 + 24.f * (all.size() - i) / all.size();       // the one in front is the tallest
        const auto known = g.tall.find(w);
        Tall t = known != g.tall.end() ? known->second : Tall {want, g.since > 1 ? 90.f : 0.f};
        if (known == g.tall.end() && g.since > 1 && g.since > g.quiet) {
            g.quiet = g.since + 20;
            say(0, "that wasn't there.");
            say(1, "it says it's " + titleOf(w) + ".", true);
        }
        const Tall was = t;
        t.now += clamp(want - t.now, -3, 3);
        t.lift = std::max(0.f, t.lift - 14);
        same = same && was.now == t.now && was.lift == t.lift;
        tall[w] = t;
        const TRect r = w->getBounds();
        are.push_back(r);
        const float top = std::min(t.now + t.lift, E * .6f), k = (E - top) / E, cx = g.W / 2.f, cy = (float) g.H;
        town.push_back({{cx + (r.a.x - cx) * k, cy + (r.a.y * 2 - cy) * k, t.lift}, {cx + (r.b.x - cx) * k, cy + (r.b.y * 2 - cy) * k, top}, w, titleOf(w), g.paint.count(w) ? g.paint[w] : 0});
    }
    same = same && are == g.were;
    for (auto p = g.paint.begin(); p != g.paint.end();) p = tall.count(p->first) ? std::next(p) : g.paint.erase(p);      // a new window may get the address of a closed one
    g.tall = tall;
    g.were = are;
    g.town = town;
    return !same;
}

int cellAt(float x, float y) {
    const int i = (int) std::floor(x), j = (int) std::floor(y / 2);
    return i < 0 || j < 0 || i >= g.W || j >= g.H ? -1 : j * g.W + i;
}
bool freeAt(float x, float y) { const int c = cellAt(x, y); return c >= 0 && !g.shut[c]; }

// Why nobody can stand there, and where they could: the nearest cell of the street.
std::string wall(float x, float y) {
    std::string what = "that is off the desk";
    for (const Box& b : g.town) if (b.lo[2] < 2 && x > b.lo[0] - 1.6f && x < b.hi[0] + 1.6f && y > b.lo[1] - 1.8f && y < b.hi[1] + 1.8f) what = "\"" + b.title + "\" stands there";
    int best = -1;
    float least = 1e9f;
    for (int c = 0; c < (int) g.shut.size(); ++c) {
        const float d = std::hypot(c % g.W + .5f - x, c / g.W * 2 + 1 - y);
        if (!g.shut[c] && d < least) { least = d; best = c; }
    }
    return what + (best < 0 ? ", and there is no street left" : "; the nearest free spot is x=" + std::to_string(best % g.W) + " y=" + std::to_string(best / g.W));
}

void survey() {                                                             // the street again: after a window or the sun has moved
    const Sky s = sky();
    const float E = above(), cx = g.W / 2.f, cy = (float) g.H;
    g.spots.assign((size_t) g.W * g.H, {});
    g.shut.assign(g.spots.size(), 0);
    for (int j = 0; j < g.H; ++j) for (int i = 0; i < g.W; ++i) {
        const size_t c = (size_t) j * g.W + i;
        const float x = i + .5f, y = j * 2 + 1;
        for (const Box& b : g.town) if (b.lo[2] < 2 && x > b.lo[0] - 1.6f && x < b.hi[0] + 1.6f && y > b.lo[1] - 1.8f && y < b.hi[1] + 1.8f) g.shut[c] = 1;
        for (size_t k = 0; k < g.were.size() && g.spots[c].id == -9; ++k) if (g.were[k].contains({i, j})) g.spots[c].id = (int) k * 100000 + 1003;
        if (g.spots[c].id != -9) continue;                                  // a window is over it
        const Vec d {(x - cx) / E, (y - cy) / E, -1};
        const Hit h = cast({cx, cy, E}, d, E);
        g.spots[c] = surface(Vec {cx, cy, E} + d * h.far, h, s, false);
    }
    g.drawnHour = g.hour;
}

// ---------------------------------------------------------------- walking

// Steps from a cell to every other, along the street. Nothing is closed to somebody who has a wall on top of them.
std::vector<int> distances(int from, bool through = false) {
    std::vector<int> far(g.shut.size(), -1);
    if (from < 0) return far;
    std::deque<int> next {from};
    far[from] = 0;
    while (!next.empty()) {
        const int c = next.front(), x = c % g.W;
        next.pop_front();
        auto go = [&](int to, bool ok) { if (ok && far[to] < 0 && (through || !g.shut[to])) { far[to] = far[c] + 1; next.push_back(to); } };
        go(c - 1, x > 0); go(c + 1, x + 1 < g.W); go(c - g.W, c >= g.W); go(c + g.W, c + g.W < (int) g.shut.size());
    }
    return far;
}

// One stride towards the place these distances count from. The direction it went in, or false when there is none.
bool stride(Person& p, const std::vector<int>& far, float by, float& way) {
    const int here = cellAt(p.x, p.y);
    if (here < 0 || far[here] <= 0) return false;
    for (int ahead = 3; ahead; --ahead) {                                   // a few cells on, for a rounder walk; fewer at a corner
        int c = here;
        for (int k = 0; k < ahead && far[c] > 0; ++k) {
            const int x = c % g.W;
            int best = c;
            auto look = [&](int to, bool ok) { if (ok && far[to] >= 0 && far[to] < far[best]) best = to; };
            auto across = [&] { look(c - 1, x > 0); look(c + 1, x + 1 < g.W); };
            auto along = [&] { look(c - g.W, c >= g.W); look(c + g.W, c + g.W < (int) far.size()); };
            if (far[c] / 3 % 2) { across(); along(); } else { along(); across(); }
            c = best;
        }
        const float dx = c % g.W + .5f - p.x, dy = c / g.W * 2 + 1 - p.y, n = std::hypot(dx, dy), k = std::min(by, n) / std::max(n, 1e-3f);
        if (n < 1e-3f || (ahead > 1 && !freeAt(p.x + dx * k, p.y + dy * k))) continue;
        p.x += dx * k;
        p.y += dy * k;
        way = std::atan2(dy, dx);
        return true;
    }
    return false;
}

void nearest(Person& p) {                                                   // out from under a building that has come down on them
    const auto far = distances(cellAt(clamp(p.x, 0, g.W - 1), clamp(p.y, 0, g.H * 2 - 1)), true);
    int best = -1;
    for (int c = 0; c < (int) far.size(); ++c) if (!g.shut[c] && (best < 0 || far[c] < far[best])) best = c;
    if (best < 0) return;
    p.x = best % g.W + .5f;
    p.y = best / g.W * 2 + 1;
}

// Somebody else walks Wib: units forward, radians to the right, radians up. For the next few seconds Wib does nothing alone.
void steer(float go, float right, float up) {
    if (g.steer <= 0) g.wantPitch = 0;
    g.steer = 12;
    g.wantYaw += right;
    g.wantPitch = clamp(g.wantPitch + up, -.3f, 1.4f);
    Person& p = g.p[0];
    for (; std::fabs(go) > .01f; go -= clamp(go, -1, 1)) {                  // along the wall when straight on is shut
        const float k = clamp(go, -1, 1), x = k * std::cos(g.wantYaw), y = k * std::sin(g.wantYaw);
        if (freeAt(p.x + x, p.y + y)) { p.x += x; p.y += y; }
        else if (freeAt(p.x + x, p.y)) p.x += x;
        else if (freeAt(p.x, p.y + y)) p.y += y;
        else break;
    }
}

void live(double dt) {
    g.since += dt;
    if (!g.lines.empty() && (g.lines.front().left -= dt) <= 0) g.lines.pop_front();
    int open = 0, air = 0;                                                  // cells they can stand on, and those with no window over them
    for (size_t c = 0; c < g.shut.size(); ++c) if (!g.shut[c]) { ++open; air += size(g.spots[c].out) > 0; }
    const bool in = air < 6;
    if (in != g.indoors) { g.indoors = in; if (in) say(0, "it's dark in here."); }
    if (in) return;
    if (!g.here) {
        g.p[0].x = g.W * .5f; g.p[0].y = (float) g.H;
        nearest(g.p[0]);
        g.p[1] = {g.p[0].x + 4, g.p[0].y, g.p[1].ink, g.p[1].face};
        nearest(g.p[1]);
        g.here = true;
        say(0, "there's a downstairs.");
    }
    for (Person& p : g.p) if (!freeAt(p.x, p.y)) { nearest(p); if (g.since > 2 && g.lines.empty()) say(1, "excuse us."); g.goalX = -1; }

    // Shut in: hardly any of the street can be reached.
    auto fromWib = distances(cellAt(g.p[0].x, g.p[0].y));
    const int reach = (int) std::count_if(fromWib.begin(), fromWib.end(), [](int d) { return d >= 0; });
    const bool boxed = reach < open * .2f;
    if (boxed != g.boxed) {
        g.boxed = boxed;
        g.shutFor = 0;
        g.goalX = -1;
        if (boxed) say(1, "we could stay in the middle."); else say(0, "ooh, that's better.");
    }
    if (boxed && (g.shutFor += dt) > 5 && g.shutFor - dt <= 5) { say(0, "hello?"); say(1, "we think it's an arrow.", true); }
    const bool up = boxed && g.shutFor > 5 && std::fmod(g.shutFor, 16) < 11;

    g.steer = std::max(0., g.steer - dt);
    const float by = (float) (dt * 11);
    float way = g.wantYaw;
    if (g.steer > 0) {                                                      // somebody is walking Wib; Wob comes along
        if (fromWib[std::max(0, cellAt(g.p[1].x, g.p[1].y))] > kGap) stride(g.p[1], fromWib, by * 1.2f, way);
    } else if (g.walk) {
        g.wantPitch = up ? 1.35f : .05f;
        Person& wob = g.p[1];
        if (g.pause > 0) {
            g.pause -= dt;
            if (!up) g.wantYaw += .02f * std::sin((float) g.since * .9f);
        } else {
            if (g.goalX < 0) for (int k = 0; k < 60; ++k) {
                const int c = (int) (g.dice() % g.shut.size());
                if (fromWib[c] < (boxed ? 3 : 24)) continue;
                g.goalX = c % g.W; g.goalY = c / g.W;
                break;
            }
            const auto toGoal = distances(g.goalX < 0 ? -1 : g.goalY * g.W + g.goalX);
            const bool late = fromWib[std::max(0, cellAt(wob.x, wob.y))] > kGap * 3;     // Wob waits for Wib
            if (!late && (g.goalX < 0 || !stride(wob, toGoal, by, way))) { g.goalX = -1; g.pause = 1.5 + g.dice() % 30 / 10.; }
        }
        const auto toWob = distances(cellAt(wob.x, wob.y));
        const int c = cellAt(g.p[0].x, g.p[0].y);
        if (c >= 0 && toWob[c] > kGap && stride(g.p[0], toWob, toWob[c] > kGap * 2 ? by * 1.4f : by, way)) g.wantYaw = way;
        else if (g.pause <= 0) g.wantYaw = std::atan2(wob.y - g.p[0].y, wob.x - g.p[0].x);
    }
    float turn = std::remainder(g.wantYaw - g.yaw, 2 * kPi);
    g.yaw += turn * .22f;
    g.pitch += (g.wantPitch - g.pitch) * .15f;
}

// The street as somebody with a pen would draw it: lines on black, dots where the sun is, strokes where it is not.
void inPen(Canvas& c, const Shot& shot) {
    for (int y = 0; y < g.H; ++y) for (int x = 0; x < g.W; ++x) {
        const size_t i = (size_t) y * g.W + x;
        const Spot& o = g.spots[i];
        const int n = shot.id[i], across = x + g.panX, down = y + g.panY;
        if (n == -9) { c.put(x, y, " ", 7, 0); continue; }
        if (const char* line = shot.line(x, y)) { c.put(x, y, line, o.sunny ? 7 : 8, 0); continue; }
        const char* mark = " ";
        int ink = 1;
        if (n >= 1000) {                                                    // a wall and its windows
            if (o.pale < .2f || shot.hue[i] == 2) { mark = "#"; ink = shot.hue[i] == 2 ? 14 : 9; }
        } else if (o.sunny || shot.hue[i] == 2) {
            static const char* const dust[] = {".", " ", " ", ",", " ", "'", " ", " ", ".", " ", " "};
            mark = dust[(unsigned) (across * 7 + down * 13 + (across * down) % 5) % 11];
            ink = shot.lum[i] > .45f ? 14 : 6;
        } else if (((across + down) % 12 + 12) % (shot.lum[i] > .12f ? 3 : 6) == 0) { mark = "╱"; ink = shot.lum[i] > .12f ? 9 : 1; }
        c.put(x, y, mark, ink, 0);
    }
}

void draw() {
    const Sky s = sky();
    Shot shot(g.W, g.H);
    for (int y = 0; y < g.H; ++y) for (int x = 0; x < g.W; ++x) {
        const size_t i = (size_t) y * g.W + x;
        Spot& o = g.spots[i];
        // The plain desk turns into the street from the middle out.
        const float far = std::hypot(x - g.W / 2.f, y * 2.f - g.H) / (g.W * .6f);
        if (g.deep < 1 && g.deep * 1.5f - .25f < far * .9f + .25f * (grain(x, y) + .5f)) continue;
        lamp(o, s, o.lum, shot.lum[i], shot.hue[i]);
        shot.id[i] = o.id;
    }
    if (g.pen) inPen(*g.floor, shot); else shot.draw(*g.floor);
    if (g.indoors || g.empty || !g.here) return;
    for (const Person& p : g.p) {
        const int c = cellAt(p.x, p.y);
        if (c >= 0 && size(g.spots[c].out) > 0) g.floor->text((int) p.x, (int) (p.y / 2), p.face, 0, p.ink);
    }
    if (!g.lines.empty()) {
        const Line& l = g.lines.front();
        const std::string t = " " + l.text + " ";
        const int wide = cells::length(t), x = (int) clamp(g.p[l.who].x - wide / 2.f, 0, std::max(0, g.W - wide)), y = (int) (g.p[l.who].y / 2);
        g.floor->text(x, y > 2 ? y - 2 : y + 2, t, g.p[l.who].ink, 0, true);
    }
}

bool paint(int y, TScreenCell* row, int width) {
    if (g.on && g.floor && width == g.W && y >= 0 && y < g.H) {
        std::copy_n(g.floor->cells.begin() + (size_t) y * width, width, row);
        return true;
    }
    return floorBelow && floorBelow(y, row, width);
}

// ---------------------------------------------------------------- the street from inside it

// The windows Wib can see from there, nearest first: the ones a ray from the eyes gets to.
std::vector<std::string> seen() {
    std::map<int, float> found;
    if (g.on && !g.indoors) for (int q = -20; q <= 20; ++q) for (float up : {.02f, .25f}) {
        const float a = g.yaw + q / 20.f * kFov / 2;
        const Hit h = cast(eye(), {std::cos(a), std::sin(a), up}, 260);
        if (h.box >= 0 && (!found.count(h.box) || found[h.box] > h.far)) found[h.box] = h.far;
    }
    std::vector<std::pair<float, int>> order;
    for (auto& f : found) order.push_back({f.second, f.first});
    std::sort(order.begin(), order.end());
    std::vector<std::string> out;
    for (auto& o : order) out.push_back(g.town[o.second].title);
    return out;
}

class TEyesView : public TArtView {
public:
    explicit TEyesView(const TRect& r) : TArtView(r, "eyes", 80) {}

    void draw() override {
        if (size.x <= 0 || size.y <= 0) return;
        Canvas c(size.x, size.y, 0);
        if (!g.on || g.indoors || !g.here) {
            for (int y = 0; y < size.y; ++y) for (int x = 0; x < size.x; ++x) c.put(x, y, " ", 7, 0);
            const std::string t = g.on ? "it's dark in here." : "nobody is downstairs.";
            c.text((size.x - (int) t.size()) / 2, size.y / 2, t, g.on ? 13 : 7, 0, true);
        } else look(c);
        for (int y = 0; y < size.y; ++y) writeBuf(0, y, size.x, 1, &c.cells[(size_t) y * size.x]);
    }

    bool press(const KeyDownEvent& k) override {
        switch (k.keyCode) {
            case kbUp: steer(1.8f, 0, 0); break;
            case kbDown: steer(-1.8f, 0, 0); break;
            case kbLeft: steer(0, -.3f, 0); break;
            case kbRight: steer(0, .3f, 0); break;
            case kbPgUp: steer(0, 0, .35f); break;
            case kbPgDn: steer(0, 0, -.35f); break;
            default: return TArtView::press(k);
        }
        return true;
    }

    std::string describeState() const override {
        if (!g.on) return "nobody is downstairs";
        if (g.indoors) return "dark: a window is over all of the street";
        std::string s = "what Wib sees from the street between the windows: ";
        const auto all = ::seen();
        for (size_t i = 0; i < all.size(); ++i) s += (i ? ", " : "") + all[i];
        return s + (all.empty() ? "open street" : "") + (g.boxed ? "; shut in" : "") + ". Arrow keys walk, PgUp looks up";
    }

private:
    void look(Canvas& c) {
        const int w = size.x, h = size.y;
        const Sky s = sky();
        const float t = std::tan(kFov / 2), cy = std::cos(g.yaw), sy = std::sin(g.yaw), cp = std::cos(g.pitch), sp = std::sin(g.pitch);
        const Vec ahead {cy * cp, sy * cp, sp}, side {-sy, cy, 0}, up {-cy * sp, -sy * sp, cp}, from = eye();
        Shot shot(w, h);
        std::vector<float> deep(shot.lum.size(), 1e9f);
        for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) {
            const size_t n = (size_t) j * w + i;
            Vec d = ahead + side * ((i + .5f - w / 2.f) / (w / 2.f) * t) + up * (-(j + .5f - h / 2.f) * 2 / (w / 2.f) * t);
            const float len = ::size(d);
            d = d * (1 / len);
            const Hit k = cast(from, d, d.z < -1e-6f ? from.z / -d.z : 1e9f);
            if (k.box < 0 && (d.z >= -1e-6f || k.far > 260)) {              // sky, and clouds
                const float e = std::max(d.z, 0.f), u = d.x / (e + .15f), v = d.y / (e + .15f);
                float l = .5f + .38f * (1 - e) * (1 - e);
                if (std::sin(u * 2.1f + 1) * std::sin(v * 2.7f) + .5f * std::sin(u * 5 + v * 3) > .6f) l += .2f;
                shot.lum[n] = l * (.3f + .7f * s.day); shot.hue[n] = 1; shot.id[n] = -5;
                continue;
            }
            deep[n] = k.far / len;
            Spot o = surface(from + d * k.far, k, s, k.far < 26);
            lamp(o, s, o.lum, shot.lum[n], shot.hue[n]);
            shot.lum[n] *= 1 - std::min(.35f, k.far / 500);
            shot.id[n] = o.id;
        }
        shot.draw(c);
        auto onto = [&](Vec p, float& x, float& y, float& z) {
            const Vec v = p + from * -1;
            z = dot(v, ahead);
            if (z < 1) return false;
            x = w / 2.f + dot(v, side) / z / t * w / 2; y = h / 2.f - dot(v, up) / z / t * w / 4;
            return true;
        };
        float x, y, z;
        for (const Box& b : g.town) {                                       // each building has its window's name on it
            if (b.lo[2] > 0) continue;
            const float mx = (b.lo[0] + b.hi[0]) / 2, my = (b.lo[1] + b.hi[1]) / 2;
            for (Vec p : {Vec {mx, b.lo[1] - .1f, 8.4f}, Vec {mx, b.hi[1] + .1f, 8.4f}, Vec {b.lo[0] - .1f, my, 8.4f}, Vec {b.hi[0] + .1f, my, 8.4f}})
                if (onto(p, x, y, z) && z < 60 && x > 1 && x < w - 1 && y >= 0 && y < h && deep[(size_t) y * w + (size_t) x] > z - 2.5f) {
                    const std::string sign = " " + b.title + " ";
                    c.text((int) x - cells::length(sign) / 2, (int) y, sign, 15, 4, true);
                }
        }
        const Person& wob = g.p[1];
        if (onto({wob.x, wob.y, 0}, x, y, z) && x > -10 && x < w + 10) {
            const size_t at = (size_t) clamp(y - 1, 0, h - 1) * w + (size_t) clamp(x, 0, w - 1);
            const int tall = (int) std::lround(w / 2.f / t / z * 1.3f);
            if (deep[at] > z - 3) being(c, x, std::min(y, h + tall * .25f), (int) (tall * 1.7f), tall, 1, (g.talk == 1 || (!g.lines.empty() && g.lines.front().who == 1)) && frame % 3);
        }
        if (g.pitch > .7f) {                                                // the pointer, a long way up
            static const char* const arrow[] = {"█", "██", "███", "████", "█████", "██████", "███████", "█████", "██ ██", "█   ██", "    ██"};
            const int ax = (int) clamp(w / 2.f + (g.arrow.x - g.p[0].x) * .3f, 2, w - 9), ay = std::max(0, h / 2 - 7 + (int) std::lround((1.35f - g.pitch) * -20));
            for (int r = 0; r < 11; ++r) cells::glyphs(arrow[r], [&](int i, const std::string& ch) {
                const int px = ax + i, py = ay + r;
                if (ch != " " && px < w && py < h && shot.id[(size_t) py * w + px] == -5) c.put(px, py, " ", 12, 12);
            });
        }
        if (!g.lines.empty()) {
            const std::string say = " " + g.lines.front().text + " ";
            c.text(std::max(0, (w - cells::length(say)) / 2), h - 2, say, g.p[g.lines.front().who].ink, 0, true);
        }
    }
};

TWindow* createEyes(const TRect& r) { return artWindow<TEyesView>(r, "eyes"); }
bool isEyes(TWindow* w) { const char* k = artKind(w); return k && !std::strcmp(k, "eyes"); }

// ---------------------------------------------------------------- on, off, and what can be asked

void turn(bool to) {
    if (to == g.on || !TProgram::deskTop) return;
    if (TWibWobBackground::floor != paint) { floorBelow = TWibWobBackground::floor; TWibWobBackground::floor = paint; }
    g.on = to;
    g.deep = 0;
    g.since = g.quiet = 0;
    g.here = g.boxed = g.indoors = false;
    g.lines.clear();
    g.tall.clear();
    g.town.clear();
    g.W = 0;
    g.panX = api_pan_x(); g.panY = api_pan_y();
    g.last = Clock::now();
    g.dice.seed(ww::dice());
    if (!to) {
        for (TWindow* w : windows()) if (std::find(g.bare.begin(), g.bare.end(), w) != g.bare.end()) w->setState(sfShadow, True);
        g.bare.clear();
    } else { build(); survey(); draw(); }
    if (TProgram::deskTop->background) TProgram::deskTop->background->drawView();
}

void tick(TWwdosApp&) {
    if (!g.on || !TProgram::deskTop) return;
    const auto now = Clock::now();
    g.due += std::min(.3, std::chrono::duration<double>(now - g.last).count());
    g.last = now;
    if (g.due < kStep) return;
    bool moved = false;
    for (; g.due >= kStep; g.due -= kStep) {
        g.deep = std::min(1.f, g.deep + (float) kStep / 2.2f);
        g.hour = std::fmod(g.hour + g.rate * kStep + 24, 24);
        const int px = api_pan_x(), py = api_pan_y();
        for (Person& p : g.p) { p.x -= px - g.panX; p.y -= (py - g.panY) * 2; }
        if (px != g.panX || py != g.panY) g.goalX = -1;
        g.panX = px; g.panY = py;
        moved = build() || moved || g.shut.size() != (size_t) g.W * g.H;
        if (moved && g.shut.size() != (size_t) g.W * g.H) survey();
        live(kStep);
    }
    if (moved || std::fabs(g.hour - g.drawnHour) > .12) survey();
    draw();
    if (TProgram::deskTop->background) TProgram::deskTop->background->drawView();
}

std::string quote(const std::string& s) {
    std::string o = "\"";
    for (char ch : s) if ((unsigned char) ch >= 32) { if (ch == '"' || ch == '\\') o += '\\'; o += ch; }
    return o + "\"";
}

std::string stateJson() {
    std::ostringstream o;
    auto yes = [](bool b) { return b ? "true" : "false"; };
    o << "{\"on\":" << yes(g.on) << ",\"hour\":" << g.hour << ",\"boxed\":" << yes(g.boxed) << ",\"indoors\":" << yes(g.indoors);
    if (g.on && g.here) {
        o << ",\"wib\":[" << (int) g.p[0].x << "," << (int) (g.p[0].y / 2) << "],\"wob\":[" << (int) g.p[1].x << "," << (int) (g.p[1].y / 2)
          << "],\"facing\":" << std::lround(std::remainder(g.yaw, 2 * kPi) * 180 / kPi) << ",\"sees\":[";
        const auto all = seen();
        for (size_t i = 0; i < all.size(); ++i) o << (i ? "," : "") << quote(all[i]);
        o << "],\"says\":" << quote(g.lines.empty() ? "" : g.lines.front().text);
    }
    return o.str() + "}";
}

std::string exec(TWwdosApp& app, const std::string& name, const std::map<std::string, std::string>& kv, bool* handled) {
    if (name.compare(0, 10, "downstairs")) return "";
    auto num = [&](const char* k, double d) { auto i = kv.find(k); return i == kv.end() || i->second.empty() ? d : std::atof(i->second.c_str()); };
    if (name == "downstairs") {
        *handled = true;
        g.hour = std::fmod(std::fmod(num("hour", g.hour), 24) + 24, 24);
        g.rate = num("rate", g.rate);
        g.walk = num("walk", g.walk) != 0;
        g.hush = num("hush", g.hush) != 0;
        g.pen = num("pen", g.pen) != 0;
        g.empty = num("people", !g.empty) == 0;
        if (g.hush) g.lines.clear();
        if (kv.count("talk")) g.talk = kv.at("talk") == "wob" ? 1 : -1;
        turn(kv.count("toggle") ? !g.on : num("on", 1) != 0);
    } else if (name == "downstairs_put") {
        *handled = true;
        if (!g.on || g.indoors) return "err nobody is downstairs";
        const float x = (float) num("x", g.p[0].x) + .5f, y = (float) num("y", g.p[0].y / 2) * 2 + 1;
        if (!freeAt(x, y)) return "err " + wall(x, y);
        g.here = true;
        g.p[0].x = g.p[1].x = x; g.p[0].y = g.p[1].y = y;
        if (freeAt(x + 5, y)) g.p[1].x += 5; else if (freeAt(x - 5, y)) g.p[1].x -= 5;
        if (kv.count("wob_x") || kv.count("wob_y")) {
            const float wx = (float) num("wob_x", g.p[0].x) + .5f, wy = (float) num("wob_y", g.p[0].y / 2) * 2 + 1;
            if (!freeAt(wx, wy)) return "err for Wob: " + wall(wx, wy);
            g.p[1].x = wx; g.p[1].y = wy;
        }
        g.goalX = -1;
        if (kv.count("face")) { g.yaw = g.wantYaw = (float) num("face", 0) * kPi / 180; g.pause = 2; }
    } else if (name == "downstairs_walk") {
        *handled = true;
        if (!g.on || g.indoors || !g.here) return "err nobody is downstairs";
        const double to = kPi / 180;
        steer(clamp((float) num("go", 0), -200, 200), (float) (num("turn", 0) * to), (float) (num("look", 0) * to));
    } else if (name == "downstairs_paint") {
        *handled = true;
        const auto id = kv.find("id"), colour = kv.find("colour");
        TWindow* w = id == kv.end() ? nullptr : ww::deskFind(app, id->second);
        if (!w) return "err downstairs_paint needs id= of a window";
        const std::string c = colour == kv.end() ? "" : colour->second;
        g.paint.erase(w);
        for (int k = 0; k < 6; ++k) if (c == kWalls[k]) g.paint[w] = 3 + k;
        if (!g.paint.count(w) && c != "stone") return "err colour is stone, blue, green, cyan, red, magenta or yellow";
        g.drawnHour = -1;
        g.were.clear();
    } else if (name == "downstairs_state") *handled = true;
    else return "";
    return stateJson();
}

}  // namespace

WW_DESK_FEATURE(downstairs) {
    f.commands = {
        {"downstairs", "Downstairs (docs/downstairs.md): every window is the roof of a building and the floor of the desk is the street between them, where Wib and Wob walk. on=1|0 or toggle=1, hour=0..24, rate=hours a second, walk=0 to have them stand, hush=1 to have them say nothing, people=0 for an empty street, pen=1 to have it drawn in lines, dots and strokes on black, talk=wob moves Wob's mouth while a script speaks (talk=none ends it). open_eyes shows what Wib sees", false},
        {"downstairs_state", "Where Wib and Wob are on the street, which way Wib faces, the windows Wib can see from there (sees), and whether the windows have shut them in (boxed)", false},
        {"downstairs_walk", "Walk Wib yourself, as the arrow keys of an eyes window do: go= columns forward (less than 0 is back), turn= degrees to the right, look= degrees up. Walls stop Wib. Wob follows", false},
        {"downstairs_put", "Stand them on the street at x= y=, facing face= degrees (0 is right, 90 is down the screen); wob_x= wob_y= stands Wob somewhere else", false},
        {"downstairs_paint", "The colour of a window's walls down there: id= colour=stone|blue|green|cyan|red|magenta|yellow", false},
    };
    f.exec = exec;
    f.says = [](const std::string& name, const std::map<std::string, std::string>&) { return name == "downstairs_state" ? std::string() : name; };
    f.windowTypes = {{"eyes", nullptr, isEyes, createEyes, 78, 24}};
    f.menu = {{"~D~ownstairs", "downstairs toggle=1"}, {"What Wib sees down there", "open_eyes"}};
    f.tick = tick;
    f.afterEvent = [](TWwdosApp&, TEvent& e) { if (e.what & evMouse) g.arrow = e.mouse.where; };
}
