// Moving house (carry.h, docs/carry.md).
//
// Everything is worked out in steps of a 25th of a second, so the same lifts give the same journey.
// Positions are desk cells; the country moves past underneath. y grows downwards.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TBackground
#define Uses_TWindow
#define Uses_TText
#include "desk_clock.h"
#include "carry.h"
#include "carry_country.h"
#include "desk_sprites.h"
#include "ega_theme.h"
#include "resident_input.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <vector>

int api_pan_x();
int api_pan_y();

namespace carry {

void (*heard)(const std::string& what) = nullptr;

namespace {

using Clock = ww::Clock;
const double kStep = 1. / 25;
const double kFall = 70, kSlide = 46;           // cells a second, every second
const double kGrip = .17, kGripUp = .25;        // the slope that starts a window sliding, on the plank and on another window
const int kReach = 14;                          // how far an end can be lifted

enum Where { carried, falling, ground, ahead };
struct Box {
    TWindow* win;
    TRect home;                                 // where it stood before the move
    double x, y, vx {0}, vy {0};
    int w, h;
    Where where {carried};
    double world {0};                           // for ground: where in the country
    int up {0};                                 // and how far off it
    int sx, sy;                                 // where we last put it
    bool resting {false};
    bool shadow {false};                        // it had one, and gets it back
};
struct Being { double lift {0}, want {0}, foot {0}; std::string says, mouth = "◡"; };

struct State {
    bool on {false}, there {false}, sees {false}, asleep {true}, self {true}, down {false}, level {false};
    double at {0}, pace {8}, cam {0};
    int place {-1}, roof {0}, beat {0};
    bool bright {false};        // heads filled with their own colour, for a film
    Being wib, wob;
    double catX {0}, catY {0}, catV {0};
    std::string catSays;
    std::vector<Box> boxes;
    Clock::time_point last;
    double due {0};
} g;

int W() { return TProgram::deskTop->size.x; }
int H() { return TProgram::deskTop->size.y; }
double end() { return country::length() - W(); }
double past() { return std::max(0., g.at - end()); }                     // they stop; the view goes on a little
double most() { return end() + std::min(18, W() / 5); }
double left() { return std::max(5, W() / 8) - past(); }
double right() { return W() - 1 - std::max(5, W() / 8) - past(); }
double floorAt(double x) { return H() - 8 + g.cam - country::height(g.at + x); }
// The plank: from hand to hand, and as high as each of them holds it.
double p0() { return left() + 4; }
double p1() { return right() - 4; }
double hold(const Being& b) { return b.foot - (g.down ? 0 : 1) - b.lift; }
double plank(double x) { return hold(g.wib) + (hold(g.wob) - hold(g.wib)) * std::max(0., std::min(1., (x - p0()) / (p1() - p0()))); }
double slope() { return 2 * (hold(g.wob) - hold(g.wib)) / (p1() - p0()); }
void tell(const std::string& s) { if (heard) heard(s); }
// The browser desktop hands out no ids to ask for; there a window goes by its title.
std::string idOf(TWindow* w) {
    if (resident::hooks().idOf) return resident::hooks().idOf(w);
    const char* t = w->getTitle(0);
    return t ? t : "";
}

std::vector<TWindow*> windows() {
    std::vector<TWindow*> out;
    TDeskTop* desk = TProgram::deskTop;
    if (!desk || !desk->first()) return out;
    TView* v = desk->first();
    do {
        if (auto* w = dynamic_cast<TWindow*>(v)) if (w->state & sfVisible) out.push_back(w);
        v = v->next;
    } while (v != desk->first());
    return out;
}

// The lowest spot on the plank for a window of this size, on top of what is there, ends first.
void pack(Box& b) {
    const double lo = p0(), hi = std::max(lo, p1() - b.w);
    double best = -1e9;
    const double middle = (lo + hi) / 2;
    for (double x = lo; x <= hi; x += 1) {
        double top = 1e9;
        for (double c : {x, x + b.w - 1.}) top = std::min(top, plank(c));
        for (const Box& o : g.boxes) if (&o != &b && o.where == carried && o.resting && o.x < x + b.w && x < o.x + o.w) top = std::min(top, o.y);
        const double score = top + std::fabs(x - middle) * .01;
        if (score > best) { best = score; b.x = x; b.y = top - b.h; }
    }
    if (b.w > p1() - p0()) b.x = (p0() + p1() - b.w) / 2;
    b.resting = true;
}

void place(Box& b) {
    const int x = (int) std::lround(b.x), y = (int) std::lround(b.y);
    if (x == b.sx && y == b.sy) return;
    b.sx = x; b.sy = y;
    b.win->moveTo(x, y);
}

// Windows that have been closed leave the pile; new ones are dropped on it from where they opened.
void count() {
    const auto open = windows();
    g.boxes.erase(std::remove_if(g.boxes.begin(), g.boxes.end(), [&](const Box& b) { return std::find(open.begin(), open.end(), b.win) == open.end(); }), g.boxes.end());
    for (TWindow* w : open) {
        if (std::any_of(g.boxes.begin(), g.boxes.end(), [&](const Box& b) { return b.win == w; })) continue;
        const TRect r = w->getBounds();
        Box b {w, r, (double) r.a.x, (double) r.a.y};
        b.w = r.b.x - r.a.x; b.h = r.b.y - r.a.y; b.sx = r.a.x; b.sy = r.a.y;
        b.shadow = w->state & sfShadow;
        if (b.shadow) w->setState(sfShadow, False);     // a black edge would look like part of the load
        g.boxes.push_back(b);
    }
}

void stepBox(Box& b, std::vector<Box*>& done) {
    const double s = slope();
    const TRect r = b.win->getBounds();
    b.w = r.b.x - r.a.x; b.h = r.b.y - r.a.y;
    if ((b.win->state & sfDragging) || r.a.x != b.sx || r.a.y != b.sy) {
        // A hand has it. It falls from wherever it is let go.
        b.x = b.sx = r.a.x; b.y = b.sy = r.a.y; b.vx = b.vy = 0;
        // Let go below the plank, it is dropped.
        b.where = b.y > plank(b.x + b.w / 2.) + 1 && !(b.win->state & sfDragging) ? falling : carried;
        b.resting = false;
        return;
    }
    if (b.where == ahead) {
        if (b.world - g.at < W() + 2) b.where = ground; else return;
    }
    if (b.where == ground) {
        b.x = b.world - g.at;
        b.y = floorAt(b.x + b.w / 2.) - b.h + 1 - b.up;
        if (b.x < -b.w - 2) b.x = -b.w - 2;
        if (b.x > W() + 2) b.x = W() + 2;
        return;
    }
    b.vy += kFall * kStep;
    if (b.where == falling) {
        b.x += b.vx * kStep; b.y += b.vy * kStep;
        const double f = floorAt(b.x + b.w / 2.) - b.h + 1;
        if (b.y >= f) {
            b.y = f;
            if (b.vy > 12) { tell("land " + std::to_string((int) (b.x + b.w / 2.)) + " " + std::to_string(b.w)); b.vy *= -.35; } else b.vy = 0;
            // Behind them it stays where it fell. In front it is downhill, and it goes.
            if (b.x + b.w / 2. < right()) { if (!b.vy) { b.where = ground; b.world = g.at + b.x; } b.vx = g.there ? 0 : -g.pace; }
            else b.vx = std::max(b.vx, 22.);
        }
        if (b.x > W() + 1) {
            // It gets there first, and there is only the roof to put it on.
            b.where = ahead;
            b.world = country::houseAt() - b.w / 2.;
            b.up = g.roof;
            g.roof += b.h;
        }
        return;
    }
    // What is under it: the plank, somebody's head, or another window.
    double top = 1e9, lo = 0, hi = 0, vs = 0;
    bool onPlank = false;
    auto under = [&](double y, double a, double z, double v, bool isPlank) {
        if (a >= b.x + b.w - .5 || z <= b.x + .5 || (!isPlank && y < b.y + b.h - 2.2)) return;
        if (y < top - .6) { top = y; lo = a; hi = z; vs = v; onPlank = isPlank; }
        else if (y < top + .6) { lo = std::min(lo, a); hi = std::max(hi, z); top = std::min(top, y); }
    };
    const double a = std::max(b.x, p0()), z = std::min(b.x + b.w, p1());
    if (z > a) under(std::min(plank(a), plank(z)), p0(), p1(), 0, true);
    under(g.wib.foot - 6, left() - 3, left() + 4, 0, false);
    under(g.wob.foot - 6, right() - 3, right() + 4, 0, false);
    for (Box* o : done) under(o->y, o->x, o->x + o->w, o->vx, false);

    const double next = b.y + b.vy * kStep;
    const bool was = b.resting;
    b.resting = next + b.h >= top - (was ? .9 : 0);
    if (b.resting) {
        if (!was && b.vy > 9) tell("land " + std::to_string((int) (b.x + b.w / 2.)) + " " + std::to_string(b.w));
        b.y = top - b.h; b.vy = 0;
        const double grip = onPlank ? kGrip : kGripUp, mid = b.x + b.w / 2.;
        if (mid < lo || mid > hi) b.vx += (mid < lo ? -30 : 30) * kStep;
        else if (std::fabs(s) > grip) b.vx += (s > 0 ? 1 : -1) * kSlide * (std::fabs(s) - grip) * kStep;
        else { const double d = vs - b.vx, m = 18 * kStep; b.vx += std::max(-m, std::min(m, d)); if (std::fabs(b.vx) < 1.4) b.vx = 0; }
    } else b.y = next;
    b.x += b.vx * kStep;
    // Wib and Wob are in the way of anything lower than their heads.
    auto stop = [&](bool wib) {
        const double wall = wib ? p0() : p1() - b.w;
        if (std::fabs(b.vx) > 3) tell(wib ? "bump wib" : "bump wob");
        b.x = wall; b.vx = 0;
    };
    if (b.w <= p1() - p0()) {
        if (b.x < p0() && b.x + b.w > left() - 3 && b.y + b.h > g.wib.foot - 5.4) stop(true);
        if (b.x + b.w > p1() && b.x < right() + 3 && b.y + b.h > g.wob.foot - 5.4) stop(false);
    }
    const double mid = b.x + b.w / 2.;
    if (mid < left() - 3 || mid > right() + 3) {
        b.where = falling; b.resting = false;
        b.vx = mid < left() ? std::min(b.vx, -7.) : std::max(b.vx, 9.);
        tell(std::string("off ") + (mid < left() ? "behind " : "ahead ") + idOf(b.win));
    }
}

// Two windows side by side cannot share a place.
void apart() {
    for (size_t i = 0; i < g.boxes.size(); ++i) for (size_t j = i + 1; j < g.boxes.size(); ++j) {
        Box &a = g.boxes[i], &b = g.boxes[j];
        if (a.where != carried || b.where != carried) continue;
        const double ox = std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x), oy = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y);
        if (ox <= .05 || oy <= 1.2) continue;
        Box &l = a.x + a.w / 2. < b.x + b.w / 2. ? a : b, &r = &l == &a ? b : a;
        l.x -= ox / 2; r.x += ox / 2;
        const double v = (l.vx * l.w * l.h + r.vx * r.w * r.h) / (l.w * l.h + r.w * r.h);
        if (l.vx > r.vx) l.vx = r.vx = v;
    }
}

bool blocked() {
    const double x0 = left() + 4, x1 = right() - 4, y0 = g.wib.foot - 5, y1 = g.wob.foot - 5;
    for (double x = x0; x <= x1; x += 1) {
        const double y = y0 + (y1 - y0) * (x - x0) / (x1 - x0);
        for (const Box& b : g.boxes) if (b.where == carried && x >= b.x && x < b.x + b.w && y >= b.y - .5 && y < b.y + b.h - .5) return true;
    }
    return false;
}

// She goes with whatever she is on.
void stepCat() {
    double top = plank(g.catX), v = 0;
    for (const Box& b : g.boxes) if (b.where == carried && g.catX >= b.x && g.catX < b.x + b.w && b.y < top) { top = b.y; v = b.vx; }
    g.catV += kFall * kStep;
    if (g.catY + g.catV * kStep >= top - .8) { g.catY = top; g.catV = 0; g.catX += v * kStep; }
    else g.catY += g.catV * kStep;
    g.catX = std::max(p0() + 4, std::min(p1() - 5, g.catX));
}

void feet() {
    const double want = (country::height(g.at + left()) + country::height(g.at + right())) / 2;
    g.cam += (want - g.cam) * .2;
    g.wib.foot = floorAt(left());
    g.wob.foot = floorAt(right());
}

void advance() {
    ++g.beat;
    if (!g.there) g.at += g.pace * kStep;
    if (g.at >= most()) { g.at = most(); if (!g.there) { g.there = true; tell("there"); } }
    feet();
    if (g.level) {                                  // whoever stands lower holds their end higher, as fast as the ground asks
        const double high = std::min(g.wib.foot, g.wob.foot);
        for (Being* b : {&g.wib, &g.wob}) b->lift = b->want = std::min<double>(kReach, b->foot - high);
    }
    for (Being* b : {&g.wib, &g.wob}) { const double m = 16 * kStep, d = b->want - b->lift; b->lift += std::max(-m, std::min(m, d)); }
    count();
    std::vector<Box*> order, done;
    for (Box& b : g.boxes) order.push_back(&b);
    std::stable_sort(order.begin(), order.end(), [](Box* a, Box* b) { return a->y + a->h > b->y + b->h; });
    for (Box* b : order) { stepBox(*b, done); if (b->where == carried) done.push_back(b); }
    apart();
    stepCat();
    const int p = country::placeAt(g.at + W() / 2.);
    if (p != g.place) { g.place = p; tell("place " + std::to_string(p)); }
    const bool sees = !blocked();
    if (sees != g.sees) { g.sees = sees; tell(sees ? "see 1" : "see 0"); }
}

// ---------------------------------------------------------------- what is drawn

const char* const kHead[] = {"╭─╮ ╭─╮", "│◕└─┘◕│", "│  ◡  │", "└─────┘"};
const char* const kLegs[][3] = {{"   │   ", "  ╱│╲  ", " ╱ │ ╲ "}, {"   │   ", "   │╲  ", "  ╱│ ╲ "}};

struct Picture {
    int W, H;
    std::vector<TScreenCell> cells;
    std::vector<unsigned char> back;

    void put(int x, int y, const std::string& ch, int fg, int bg = -1) {
        if (x < 0 || y < 0 || x >= W || y >= H) return;
        const size_t i = (size_t) y * W + x;
        if (bg >= 0) back[i] = (unsigned char) bg;
        TText::drawStr(TSpan<TScreenCell>(&cells[i], 1), 0, ch.c_str(), 0, TColorAttr(0));
        cells[i].attribute = TColorAttr(TColor(ww::egaRGB(fg)), TColor(ww::egaRGB(back[i])));
    }
    template <class F> static int glyphs(const char* s, F&& f) {
        int x = 0;
        for (; *s; ++x) {
            const int n = (*s & 0x80) == 0 ? 1 : (*s & 0xE0) == 0xC0 ? 2 : (*s & 0xF0) == 0xE0 ? 3 : 4;
            f(x, std::string(s, n));
            s += n;
        }
        return x;
    }
    int skyAt(int x) const { return country::place(country::placeAt(g.at + x)).sky; }

    Picture(int w, int h) : W(w), H(h), cells((size_t) w * h), back((size_t) w * h) {
        for (int x = 0; x < W; ++x) {
            const double wx = g.at + x;
            const country::Place& p = country::place(country::placeAt(wx));
            const int f = (int) std::lround(floorAt(x)) + 1;
            for (int y = 0; y < H; ++y) {
                const auto c = y < f ? country::air(p, (int) std::floor(wx), y, H, g.beat) : country::earth(p, (int) std::floor(wx), y - f, g.beat);
                put(x, y, c.ch, c.fg, y < f ? p.sky : c.bg);
            }
        }
        country::things([&](const country::Thing& t) {
            const double sx = t.x - g.at;
            if (sx < -40 || sx > W + 4) return;
            const int x0 = (int) std::floor(sx);
            const int foot = (int) std::lround(floorAt(sx + t.width / 2.)) - (int) t.up;
            for (size_t r = 0; r < t.rows.size(); ++r)
                glyphs(t.rows[r].c_str(), [&](int x, const std::string& ch) { if (ch != " ") put(x0 + x, foot - (int) (t.rows.size() - 1 - r), ch == "`" ? " " : ch, t.ink, t.paper); });
        });
        body(g.wib, left(), 13, 1);
        body(g.wob, right(), 14, -1);
        for (int x = (int) std::lround(p0()) - 1; x <= (int) std::lround(p1()) + 1; ++x) put(x, (int) std::lround(plank(x)), "═", 15, 0);
    }

    void body(const Being& b, double at, int ink, int side) {
        const int x = (int) std::lround(at), y = (int) std::lround(b.foot), h = (int) std::lround(hold(b));
        const bool stepping = !g.there && past() == 0 && g.pace > 0 && ((int) (g.at / 3) + (side > 0)) % 2;
        for (int r = 0; r < 4; ++r) glyphs(r == 1 && (g.beat + side * 30) % 110 < 4 ? "│-└─┘-│" : kHead[r], [&](int i, const std::string& ch) { put(x - 3 + i, y - 6 + r, ch == "◡" ? b.mouth : ch, g.bright ? 0 : ink, g.bright && (r > 0 || i != 3) ? ink : g.bright ? -1 : 0); });
        for (int r = 0; r < 3; ++r) glyphs(kLegs[stepping][r], [&](int i, const std::string& ch) { if (ch != " ") put(x - 3 + i, y - 2 + r, ch, ink, 0); });
        for (int r = std::min(h, y - 2); r <= y - 2; ++r) put(x + side * 4, r, "│", ink, 0);
    }
};

Picture* g_picture = nullptr;

int length(const std::string& s) { int n = 0; for (unsigned char c : s) n += (c & 0xC0) != 0x80; return n; }

void say(const char* name, const std::string& what, double x, double top, int fg, int bg) {
    if (what.empty()) { sprites::command("sprite_clear", {{"name", name}}); return; }
    const int n = length(what) + 2, at = std::max(1, std::min(W() - n - 1, (int) std::lround(x) - n / 2));
    sprites::command("sprite", {{"name", name}, {"text", " " + what + " "}, {"x", std::to_string(at + api_pan_x())}, {"y", std::to_string(std::max(0, (int) std::lround(top)) + api_pan_y())},
                                {"air", "2"}, {"solid", "1"}, {"front", "1"}, {"fg", std::to_string(fg)}, {"bg", std::to_string(bg)}});
}

void show() {
    TDeskTop* desk = TProgram::deskTop;
    for (Box& b : g.boxes) if (!(b.win->state & sfDragging)) place(b);
    delete g_picture;
    g_picture = new Picture(desk->size.x, desk->size.y);
    if (desk->background) desk->background->drawView();
    const int cx = (int) std::lround(g.catX), cy = (int) std::lround(g.catY);
    const std::string x = std::to_string(cx - 4 + api_pan_x());
    sprites::command("sprite", {{"name", "carry_cat"}, {"text", std::string(" /") + (g.asleep ? "ᐠ-ﻌ-ᐟ" : "ᐠ｡ﻌ｡ᐟ") + "\\\n\n \\_____/"}, {"x", x}, {"y", std::to_string(cy - 3 + api_pan_y())},
                                {"air", "2"}, {"fg", g.bright ? "0" : "15"}, {"bg", g.bright ? "15" : "0"}});
    sprites::command("sprite", {{"name", "carry_coat"}, {"text", "(       )"}, {"x", x}, {"y", std::to_string(cy - 2 + api_pan_y())}, {"solid", "1"}, {"air", "2"}, {"fg", g.bright ? "0" : "15"}, {"bg", g.bright ? "15" : "0"}});
    say("carry_wib", g.wib.says, left(), g.wib.foot - 8, 13, 0);
    say("carry_wob", g.wob.says, right(), g.wob.foot - 8, 14, 0);
    say("carry_says", g.catSays, g.catX, g.catY - 5, 15, 0);
}

void turn(bool to) {
    if (to == g.on || !TProgram::deskTop) return;
    g.on = to;
    if (to) {
        g.boxes.clear();
        g.there = g.sees = g.down = g.level = false;
        g.place = -1; g.roof = country::houseTop(); g.due = 0; g.beat = 0;
        g.wib = g.wob = Being();
        g.catSays.clear();
        g.cam = (country::height(g.at + left()) + country::height(g.at + right())) / 2;
        feet();
        count();
        std::vector<Box*> order;
        for (Box& b : g.boxes) order.push_back(&b);
        std::stable_sort(order.begin(), order.end(), [](Box* a, Box* b) { return a->w > b->w; });
        for (Box* b : order) pack(*b);
        g.catX = (p0() + p1()) / 2; g.catY = 0; g.catV = 0;
        for (const Box& b : g.boxes) g.catY = std::min(g.catY, b.y);
        g.last = Clock::now();
        show();
        return;
    }
    // Everybody goes home, and so does everything that fell off.
    count();
    for (Box& b : g.boxes) { b.win->moveTo(b.home.a.x, b.home.a.y); if (b.shadow) b.win->setState(sfShadow, True); }
    g.boxes.clear();
    for (const char* n : {"carry_cat", "carry_coat", "carry_wib", "carry_wob", "carry_says"}) sprites::command("sprite_clear", {{"name", n}});
    delete g_picture;
    g_picture = nullptr;
    if (TProgram::deskTop->background) TProgram::deskTop->background->drawView();
}

std::string stateJson() {
    static const char* const names[] = {"carried", "falling", "behind", "ahead"};
    std::ostringstream o;
    if (!TProgram::deskTop) return "{}";
    o << "{\"on\":" << (g.on ? "true" : "false") << ",\"at\":" << g.at << ",\"end\":" << most() << ",\"place\":" << g.place << ",\"there\":" << (g.there ? "true" : "false")
      << ",\"sees\":" << (g.sees ? "true" : "false") << ",\"slope\":" << (g.on ? slope() : 0) << ",\"wib\":" << g.wib.lift << ",\"wob\":" << g.wob.lift
      << ",\"feet\":[" << g.wib.foot << "," << g.wob.foot << "],\"cat\":[" << g.catX << "," << g.catY << "],\"windows\":[";
    bool first = true;
    if (g.on) for (const Box& b : g.boxes) {
        o << (first ? "" : ",") << "{\"id\":\"" << idOf(b.win) << "\",\"x\":" << b.sx << ",\"y\":" << b.sy << ",\"w\":" << b.w << ",\"h\":" << b.h
          << ",\"vx\":" << b.vx << ",\"is\":\"" << names[b.where] << "\"}";
        first = false;
    }
    o << "]}";
    return o.str();
}

}  // namespace

bool on() { return g.on; }

void toggle() {
    if (!g.on) { g.at = 0; g.pace = 8; g.self = true; }
    turn(!g.on);
}

void tick() {
    if (!g.on || !TProgram::deskTop) return;
    const auto now = Clock::now();
    g.due += std::min(.25, std::chrono::duration<double>(now - g.last).count());
    g.last = now;
    if (!g.self) { g.due = 0; return; }
    if (g.due < kStep) return;
    for (; g.due >= kStep; g.due -= kStep) advance();
    show();
}

bool paint(int y, TScreenCell* row, int width) {
    if (!g.on || !g_picture || g_picture->W != width || y >= g_picture->H) return false;
    std::copy_n(&g_picture->cells[(size_t) y * width], width, row);
    return true;
}


std::string command(const std::string& name, const std::map<std::string, std::string>& kv) {
    auto has = [&](const char* k) { auto i = kv.find(k); return i != kv.end() && !i->second.empty(); };
    auto num = [&](const char* k, double d) { return has(k) ? std::atof(kv.at(k).c_str()) : d; };
    auto lift = [&](const char* k, double d) { return std::max(0., std::min<double>(kReach, num(k, d))); };
    if (name == "carry") {
        if (!TProgram::deskTop) return "err no desktop";
        const bool to = num("on", 1) != 0;
        if (has("at")) { g.at = std::max(0., std::min(most(), num("at", 0))); g.there = false; }
        else if (to && !g.on) g.at = 0;
        g.pace = std::max(0., num("pace", g.pace));
        g.self = num("auto", g.self) != 0;
        turn(to);
        if (to) {
            g.wib.want = lift("wib", g.wib.want);
            g.wob.want = lift("wob", g.wob.want);
            g.level = num("level", g.level && !has("wib") && !has("wob")) != 0;      // to say how high is to hold it oneself again
            g.down = num("down", g.down) != 0;
            g.asleep = num("asleep", g.asleep) != 0;
            g.bright = num("bright", g.bright) != 0;
        }
    } else if (name == "carry_step") {
        if (!g.on) return "err nobody is carrying";
        for (int n = std::max(1, std::min(5000, (int) num("n", 1))); n--;) advance();
        show();
    } else if (name == "carry_push") {
        TWindow* w = has("id") && resident::hooks().findWindow ? resident::hooks().findWindow(kv.at("id")) : nullptr;
        for (Box& b : g.boxes) if (b.win == w && w) { b.vx += num("vx", 0); b.vy += num("vy", 0); if (num("vy", 0) < 0) b.resting = false; if (num("drop", 0)) { b.where = falling; b.resting = false; tell("off front " + idOf(w)); } return stateJson(); }
        return "err no such window on the plank";
    } else if (name == "carry_say") {
        const std::string who = has("who") ? kv.at("who") : "", what = kv.count("says") ? kv.at("says") : "";
        if (has("mouth")) {                                     // alone it leaves the words as they are
            if (who != "wib" && who != "wob") return "err mouth= is for wib or wob";
            if (length(kv.at("mouth")) != 1) return "err mouth is one character";
            (who == "wib" ? g.wib : g.wob).mouth = kv.at("mouth");
            if (!kv.count("says")) { if (g.on) show(); return stateJson(); }
        }
        if (who == "wib") g.wib.says = what; else if (who == "wob") g.wob.says = what; else if (who == "cat") g.catSays = what;
        else return "err who is wib, wob or cat";
        if (g.on) show();
    }
    return stateJson();
}

}  // namespace carry
