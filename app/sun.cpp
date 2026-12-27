// A sun over the desktop (sun.h, docs/sun.md).
//
// A window stands a little above the floor, so its shadow is the window swept along the light: a
// point is in the shade when some step back along the light lands on a window. By night the whole
// floor is shade.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TBackground
#define Uses_TWindow
#define Uses_TText
#include "desk_clock.h"
#include "sun.h"
#include "desk_sprites.h"
#include "ega_theme.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <sstream>
#include <vector>

int api_pan_x();
int api_pan_y();

namespace sun {

void (*heard)(const std::string& what) = nullptr;

namespace {

using Clock = ww::Clock;
const double kUp = 6, kDown = 20;       // sunrise and sunset
const int kFull = 100;                  // the water in a whole snowman
const int kFlower = 2;                  // water in a flower
enum Colour { black = 0, blue = 1, green = 2, cyan = 3, brown = 6, grey = 7, lightGreen = 10, lightCyan = 11, lightRed = 12, pink = 13, yellow = 14, white = 15 };

struct Being {
    double x {0}, y {0};
    bool here {false}, asleep {false}, walking {false};
    std::string says;
};
struct Flower { int x, y, kind; };

struct State {
    bool on {false}, walk {false}, home {false}, label {true}, words {true};
    double hour {7}, rate {0};          // rate: hours of the sun in a second
    double water {kFull}, lost {0};
    int homeX {70}, homeY {6};
    Being snow, wib, wob, cat;
    std::vector<Flower> flowers;
    std::string sig;
    std::vector<TWindow*> bare;         // windows whose usual shadow is put away
    Clock::time_point last, stepped;
} g;

void tell(const std::string& s) { if (heard) heard(s); }
unsigned hash(int x, int y) {
    unsigned h = (unsigned) x * 374761393u + (unsigned) y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
bool night() { return g.hour < kUp || g.hour >= kDown; }

// How far the light carries a shadow, in cells. Long and to the left early, almost nothing at one
// o'clock, long and to the right late; always a little towards the bottom of the desk.
void reach(double& dx, double& dy) {
    double u = (g.hour - kUp) / (kDown - kUp) * 2 - 1;          // -1 at sunrise, 1 at sunset
    double low = u * u;
    dx = (u < 0 ? -1 : 1) * (std::fabs(u) * 10 + low * low * 44);
    dy = 2 + low * 7;
}

std::vector<TRect> windows() {
    std::vector<TRect> out;
    TDeskTop* desk = TProgram::deskTop;
    if (!desk || !desk->first()) return out;
    TView* v = desk->first();
    do {
        if (auto* w = dynamic_cast<TWindow*>(v)) if (w->state & sfVisible) {
            TRect r = w->getBounds();
            r.move(api_pan_x(), api_pan_y());
            out.push_back(r);
        }
        v = v->next;
    } while (v != desk->first());
    return out;
}

// The light as it stands this moment.
struct Light {
    std::vector<TRect> wins = windows();
    double dx {0}, dy {0};
    bool dark = night();
    Light() { reach(dx, dy); }

    bool shade(int x, int y) const {
        if (dark) return true;
        for (const TRect& r : wins) {
            double lo = 0, hi = 1;                              // steps s with (x,y) - s*(dx,dy) on the window
            auto clip = [&](double p, double d, double a, double b) {
                if (std::fabs(d) < 1e-9) { if (p < a || p > b) hi = -1; return; }
                double s = (p - b) / d, e = (p - a) / d;
                if (s > e) std::swap(s, e);
                lo = std::max(lo, s); hi = std::min(hi, e);
            };
            clip(x, dx, r.a.x, r.b.x - 1);
            clip(y, dy, r.a.y, r.b.y - 1);
            if (lo <= hi) return true;
        }
        return false;
    }
    // The part of somebody w cells wide that the shade covers, judged at the feet.
    double cover(int x, int y, int w) const {
        int n = 0;
        for (int i = 0; i < w; ++i) n += shade(x - w / 2 + i, y);
        return (double) n / w;
    }
};

// ---------------------------------------------------------------- what is drawn on the floor

// A backquote lets the floor through; Y and = are twigs, on the floor.
using Art = std::vector<const char*>;
const Art& snowman(int size) {
    static const Art arts[] = {
        {"(ooO)"},
        {"`.---.`", "(o o O)", "`'->-'`"},
        {"``.---.``", "`(o o O)`", "Y=\\ > /=Y", "`(  .  )`", "`'-----'`"},
        {"```.---.```", "``(o o O)``", "``.\\ > /.``", "Y=(  .  )=Y", "`(   .   )`", "``'-----'``"},
        {"````.---.````", "```(o o O)```", "````\\ > /````", "``.-' . '-.``", "Y=(   .   )=Y", "`(    .    )`", "`(         )`", "``'-.___.-'``"},
    };
    return arts[size];
}
int sizeOf(double water) { return water > 80 ? 4 : water > 58 ? 3 : water > 34 ? 2 : water > 12 ? 1 : 0; }
int widthOf(int size) { static const int w[] = {5, 7, 9, 11, 13}; return w[size]; }

const Art kHead {"╭─╮ ╭─╮", "│◕└─┘◕│", "│  ◡  │", "└─────┘"};
const Art kLegs[] = {{"```│```", "``╱│╲``", "`╱`│`╲`"}, {"```│```", "```│╲``", "``╱│`╲`"}};     // standing, stepping
const Art kCat {"`/ᐠ｡ﻌ｡ᐟ\\", "(       )", "`\\_____/"};

// What lives in the shade and is never seen in the sun: the same thing in the same spot all day.
const char* const kCool[] = {
    "@..@", "_@y", "zzz", "><>", "shh", "n  n", "cooler here", "(..)", "o  O  o", "is it five yet",
    ",,;,", "drip", "psst", "~  ~", "mind the frog", "@..@  @..@", "we live here", "not yet", "..oO", "\\|/",
};

struct Floor {
    int W, H;
    std::vector<TScreenCell> cells;
    std::vector<char> cool;
    Light light;

    void put(int x, int y, const std::string& glyph, int fg, int bg) {
        x -= api_pan_x(); y -= api_pan_y();
        if (x < 0 || y < 0 || x >= W || y >= H) return;
        TScreenCell& c = cells[y * W + x];
        TText::drawStr(TSpan<TScreenCell>(&c, 1), 0, glyph.c_str(), 0, TColorAttr(0));
        if (bg < 0) bg = cool[y * W + x] ? blue : sunny();
        c.attribute = TColorAttr(TColor(ww::egaRGB(fg)), TColor(ww::egaRGB(bg)));
    }
    bool coolAt(int x, int y) const {
        x -= api_pan_x(); y -= api_pan_y();
        return x < 0 || y < 0 || x >= W || y >= H || cool[y * W + x];
    }
    // One string, glyph by glyph; every glyph used here is one cell wide.
    template <class F> void line(int x, int y, const char* s, F&& ink) {
        for (; *s; ++x) {
            int n = (*s & 0x80) == 0 ? 1 : (*s & 0xE0) == 0xC0 ? 2 : (*s & 0xF0) == 0xE0 ? 3 : 4;
            std::string ch(s, n);
            s += n;
            if (ch != "`") ink(x, y, ch);
        }
    }
    static int sunny() { return g.hour < kUp + 1 || g.hour >= kDown - 1 ? lightRed : yellow; }
    static int length(const std::string& s) { int n = 0; for (unsigned char c : s) n += (c & 0xC0) != 0x80; return n; }

    Floor(int w, int h, int frame) : W(w), H(h), cells((size_t) w * h), cool((size_t) w * h) {
        const int px = api_pan_x(), py = api_pan_y();
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) cool[y * W + x] = light.shade(x + px, y + py);
        for (int y = py; y < py + H; ++y) for (int x = px; x < px + W; ++x) {
            const unsigned k = hash(x, y) % 1000;
            if (coolAt(x, y)) put(x, y, k < 30 ? "'" : k < 60 ? "," : k < 75 ? "\"" : " ", k % 2 ? cyan : green, blue);
            else {
                // Bare ground, and the air above it moving when the sun is high.
                const bool haze = std::fabs(g.hour - 13) < 3.2 && hash(x / 5 + frame / 5, y) % 100 < 9 - 2.5 * std::fabs(g.hour - 13);
                put(x, y, haze ? "~" : k < 8 ? "." : " ", brown, sunny());
            }
        }
        const int tw = 19, th = 5;
        for (int ty = (py - th) / th - 1; ty <= (py + H) / th; ++ty) for (int tx = (px - tw) / tw - 1; tx <= (px + W) / tw; ++tx) {
            const unsigned k = hash(tx * 7 + 3, ty * 13 + 5);
            if (!g.words || k % 5 < 2) continue;
            const char* s = kCool[(k >> 8) % (sizeof kCool / sizeof *kCool)];
            const int x = tx * tw + (k >> 4) % 6, y = ty * th + (k >> 16) % th;
            // Half a word reads as a fault: they speak only where a window or the light leaves room for all of it.
            const int n = length(s);
            bool fits = x >= px && x + n <= px + W;
            for (int i = 0; fits && i < n; ++i) fits = coolAt(x + i, y);
            for (const TRect& r : light.wins) fits = fits && (y < r.a.y || y >= r.b.y || x + n <= r.a.x || x >= r.b.x);
            if (fits) line(x, y, s, [&](int cx, int cy, const std::string& ch) { put(cx, cy, ch, lightCyan, blue); });
        }
        for (const Flower& f : g.flowers) {
            static const char* const heads[] = {"\\*/", "(@)", "`o`", "{%}"};
            static const int inks[] = {pink, lightRed, white, pink}, dull[] = {5, 4, 5, 4};      // in the shade, in the sun
            const bool c = coolAt(f.x, f.y - 1);
            put(f.x, f.y, "|", c ? lightGreen : green, -1);
            line(f.x - 1, f.y - 1, heads[f.kind], [&](int cx, int cy, const std::string& ch) { put(cx, cy, ch, c ? inks[f.kind] : dull[f.kind], -1); });
        }
        if (g.label) {
            const std::string t = clock();
            line(px + 1, py + H - 1, t.c_str(), [&](int cx, int cy, const std::string& ch) { put(cx, cy, ch, coolAt(cx, cy) ? white : black, -1); });
        }
        struct One { const Being* b; int who; };
        std::vector<One> all {{&g.cat, 0}, {&g.wib, 1}, {&g.wob, 2}, {&g.snow, 3}};
        std::stable_sort(all.begin(), all.end(), [](const One& a, const One& b) { return a.b->y < b.b->y; });
        for (const One& o : all) if (o.b->here) being(*o.b, o.who, frame); else hush(o.who);
    }

    static const char* voice(int who) {
        static const char* const names[] = {"sun_cat", "sun_wib", "sun_wob", "sun_snowman"};
        return names[who];
    }
    static void hush(int who) { sprites::command("sprite_clear", {{"name", voice(who)}}); }

    void being(const Being& b, int who, int frame) {
        const int x = (int) std::lround(b.x), y = (int) std::lround(b.y);
        int top = y;
        if (who == 0) {
            top = y - 2;
            for (int r = 0; r < 3; ++r) line(x - 4, top + r, !r && b.asleep ? "`/ᐠ-ﻌ-ᐟ\\" : kCat[r], [&](int cx, int cy, const std::string& ch) { put(cx, cy, ch, white, black); });
        } else if (who < 3) {
            const int ink = who == 1 ? pink : yellow;
            const bool stepping = b.walking && (frame / 2) % 2;
            top = y - 6;
            for (int r = 0; r < 4; ++r) line(x - 3, top + r, r == 1 && (frame + who * 20) % 47 < 2 ? "│-└─┘-│" : kHead[r], [&](int cx, int cy, const std::string& ch) { put(cx, cy, ch, ink, black); });
            for (int r = 0; r < 3; ++r) line(x - 3, top + 4 + r, kLegs[stepping][r], [&](int cx, int cy, const std::string& ch) { put(cx, cy, ch, coolAt(cx, cy) ? ink : black, -1); });
        } else {
            const int size = sizeOf(g.water);
            const Art& a = snowman(size);
            top = y - (int) a.size() + 1;
            for (size_t r = 0; r < a.size(); ++r) line(x - widthOf(size) / 2, top + (int) r, a[r], [&](int cx, int cy, const std::string& ch) {
                if (ch == "Y" || ch == "=") put(cx, cy, ch == "=" ? "-" : ch, coolAt(cx, cy) ? grey : brown, -1);
                else put(cx, cy, ch, ch == ">" ? lightRed : black, white);
            });
            if (!light.dark && light.cover(x, y, widthOf(size)) < .6)
                for (int i = 0; i < widthOf(size) - 2; ++i) if (hash(i + x, frame / 4) % 3 == 0) put(x - widthOf(size) / 2 + 1 + i, y + 1, "'", blue, -1);
        }
        // What they say is read over the windows, so it goes to the sprites.
        if (b.says.empty()) { hush(who); return; }
        const std::string s = " " + b.says + " ";
        const int n = length(s), at = std::max(api_pan_x() + 1, std::min(api_pan_x() + W - n - 1, x - n / 2));
        const int inks[] = {white, pink, yellow, black};
        sprites::command("sprite", {{"name", voice(who)}, {"text", s}, {"x", std::to_string(at)}, {"y", std::to_string(std::max(api_pan_y(), top - 2))},
                                    {"air", "2"}, {"solid", "1"}, {"fg", std::to_string(inks[who])}, {"bg", std::to_string(who == 3 ? white : black)}});
    }

    static std::string clock() {
        static const char* const h[] = {"twelve", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven"};
        static const char* const q[] = {"", "quarter past ", "half past ", "quarter to "};
        int k = (int) std::floor(g.hour * 4 + .5), part = ((k % 4) + 4) % 4, hr = k / 4 + (part == 3);
        return std::string(q[part]) + h[hr % 12];
    }
};

Floor* g_floor = nullptr;

// ---------------------------------------------------------------- who goes where

// The next cell on the shortest way from somebody to the best place they can get to.
// ok(x,y) is where they may stand; score is what they want least of.
template <class Ok, class Score> bool step(Being& b, const Light&, Ok&& ok, Score&& score, int cells) {
    TDeskTop* desk = TProgram::deskTop;
    const int W = desk->size.x, H = desk->size.y, px = api_pan_x(), py = api_pan_y();
    const int sx = (int) std::lround(b.x) - px, sy = (int) std::lround(b.y) - py;
    if (sx < 0 || sy < 0 || sx >= W || sy >= H) return false;
    std::vector<int> from((size_t) W * H, -1);
    std::deque<int> todo {sy * W + sx};
    from[sy * W + sx] = sy * W + sx;
    int best = sy * W + sx;
    double least = score(sx + px, sy + py, 0);
    std::vector<int> far((size_t) W * H, 0);
    while (!todo.empty()) {
        const int c = todo.front();
        todo.pop_front();
        const double s = score(c % W + px, c / W + py, far[c]);
        if (s < least - 1e-6) { least = s; best = c; }
        static const int mx[] = {1, -1, 0, 0}, my[] = {0, 0, 1, -1};
        for (int i = 0; i < 4; ++i) {
            const int x = c % W + mx[i], y = c / W + my[i];
            if (x < 0 || y < 0 || x >= W || y >= H || from[y * W + x] >= 0 || !ok(x + px, y + py)) continue;
            from[y * W + x] = c;
            far[y * W + x] = far[c] + (my[i] ? 2 : 1);
            todo.push_back(y * W + x);
        }
    }
    if (best == sy * W + sx) return false;
    std::vector<int> way;
    for (int c = best; c != sy * W + sx; c = from[c]) way.push_back(c);
    const int to = way[way.size() - std::min<size_t>(way.size(), cells)];
    b.x = to % W + px;
    b.y = to / W + py;
    return true;
}

double away(int x, int y, int tx, int ty) { return std::hypot(x - tx, 2.0 * (y - ty)); }

void walkAll(const Light& light) {
    TDeskTop* desk = TProgram::deskTop;
    static bool other = false;          // he takes a step for every two of theirs
    other = !other;
    if (g.snow.here && other) {
        const int w = widthOf(sizeOf(g.water)), h = (int) snowman(sizeOf(g.water)).size();
        auto inside = [&](int x, int y) { return x - api_pan_x() >= w / 2 && x - api_pan_x() < desk->size.x - w / 2 && y - api_pan_y() >= h - 1; };
        auto cool = [&](int x, int y) { return inside(x, y) && light.cover(x, y, w) > .7; };
        const int x = (int) std::lround(g.snow.x), y = (int) std::lround(g.snow.y);
        if (away(x, y, g.homeX, g.homeY) < 5) {
            g.snow.here = false;
            g.home = true;
            tell("home " + std::to_string((int) std::lround(g.water)));
        } else if (cool(x, y)) {
            // As near home as the shade goes.
            step(g.snow, light, cool, [&](int cx, int cy, int) { return away(cx, cy, g.homeX, g.homeY); }, 1);
        } else {
            step(g.snow, light, inside, [&](int cx, int cy, int far) { return cool(cx, cy) ? far : 1e6; }, 2);
        }
    }
    if (g.cat.here) {
        // The only one who wants it: she gets up when the shade reaches her.
        auto any = [&](int x, int y) { return x - api_pan_x() > 3 && x - api_pan_x() < desk->size.x - 4 && y > api_pan_y() + 1; };
        auto covered = [&](int x, int y) { for (const TRect& r : light.wins) if (r.contains(TPoint {x, y})) return true; return false; };
        g.cat.asleep = light.dark || light.cover((int) std::lround(g.cat.x), (int) std::lround(g.cat.y), 7) == 0;
        if (!g.cat.asleep) {
            const int was = (int) g.cat.x;
            step(g.cat, light, any, [&](int cx, int cy, int far) { return light.cover(cx, cy, 11) == 0 && !covered(cx, cy) ? far : 1e6; }, 3);
            if ((int) g.cat.x != was && hash(was, (int) g.cat.y) % 4 == 0) tell("cat " + std::to_string((int) g.cat.x));
        }
    }
    auto beside = [&](Being& b, int side) {
        if (!b.here || !g.snow.here) return;
        const int tx = (int) g.snow.x + side, ty = (int) g.snow.y + 1;
        b.walking = away((int) b.x, (int) b.y, tx, ty) >= 4;
        if (b.walking) step(b, light, [&](int x, int y) { return x - api_pan_x() > 3 && x - api_pan_x() < desk->size.x - 4 && y - api_pan_y() > 3; },
             [&](int cx, int cy, int) { return away(cx, cy, tx, ty); }, 2);
    };
    beside(g.wib, -12);
    beside(g.wob, 12);
}

void drip(double amount) {
    const int before = sizeOf(g.water);
    g.water = std::max(0., g.water - amount);
    g.lost += amount;
    while (g.lost >= kFlower) {
        g.lost -= kFlower;
        const int n = (int) g.flowers.size(), w = widthOf(before);
        const unsigned k = hash(n * 31 + 7, (int) g.snow.y);
        if (n < 400) g.flowers.push_back({(int) std::lround(g.snow.x) - w / 2 + (int) (k % w), (int) std::lround(g.snow.y) + (int) (k >> 8) % 2, (int) (k >> 12) % 4});
        tell("drip " + std::to_string((int) g.snow.x));
    }
    if (g.water <= 0 && g.snow.here) { g.snow.here = false; tell("gone"); }
}

void repaint() {
    TDeskTop* desk = TProgram::deskTop;
    if (desk && desk->background) desk->background->drawView();
}

void turn(bool to) {
    if (to == g.on) return;
    g.on = to;
    g.last = g.stepped = Clock::now();
    if (!to) {
        // The windows get their usual shadows back, those that are still open.
        TDeskTop* desk = TProgram::deskTop;
        if (desk && desk->first()) {
            TView* v = desk->first();
            do {
                if (std::find(g.bare.begin(), g.bare.end(), v) != g.bare.end()) v->setState(sfShadow, True);
                v = v->next;
            } while (v != desk->first());
        }
        g.bare.clear();
        for (int who = 0; who < 4; ++who) Floor::hush(who);
        delete g_floor;
        g_floor = nullptr;
    }
    repaint();
}

std::string quoted(const std::string& s) {
    std::string o = "\"";
    for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if ((unsigned char) c >= 32) o += c; }
    return o + "\"";
}

std::string stateJson() {
    Light light;
    std::ostringstream o;
    o << "{\"on\":" << (g.on ? "true" : "false") << ",\"hour\":" << g.hour << ",\"rate\":" << g.rate << ",\"night\":" << (night() ? "true" : "false")
      << ",\"shadow\":[" << light.dx << "," << light.dy << "],\"water\":" << g.water << ",\"home\":" << (g.home ? "true" : "false")
      << ",\"to\":[" << g.homeX << "," << g.homeY << "],\"flowers\":" << g.flowers.size() << ",\"walk\":" << (g.walk ? "true" : "false");
    const std::pair<const char*, const Being*> all[] = {{"snowman", &g.snow}, {"wib", &g.wib}, {"wob", &g.wob}, {"cat", &g.cat}};
    for (const auto& one : all) {
        const Being* b = one.second;
        o << ",\"" << one.first << "\":";
        if (!b->here) { o << "null"; continue; }
        const int x = (int) std::lround(b->x), y = (int) std::lround(b->y);
        const int w = b == &g.snow ? widthOf(sizeOf(g.water)) : 7;
        o << "{\"x\":" << x << ",\"y\":" << y << ",\"shade\":" << light.cover(x, y, w) << ",\"says\":" << quoted(b->says) << "}";
    }
    o << "}";
    return o.str();
}

}  // namespace

bool on() { return g.on; }

void toggle() {
    if (g.on) { turn(false); return; }
    TDeskTop* desk = TProgram::deskTop;
    if (!desk) return;
    g.hour = 7; g.rate = .08; g.walk = true; g.water = kFull; g.home = false;
    g.flowers.clear();
    g.homeX = desk->size.x - 6; g.homeY = 6;
    g.snow = {8., (double) desk->size.y - 3, true};
    g.cat = {desk->size.x / 2., (double) desk->size.y - 2, true};
    turn(true);
}

void tick() {
    TDeskTop* desk = TProgram::deskTop;
    if (!g.on || !desk || !desk->background) return;
    const auto now = Clock::now();
    const double dt = std::min(.5, std::chrono::duration<double>(now - g.last).count());
    if (dt < .04) return;
    g.last = now;
    if (g.rate) {
        const bool was = night();
        g.hour = std::fmod(g.hour + g.rate * dt + 24, 24);
        if (night() != was) tell(was ? "up" : "down");
    }
    if (g.walk) {
        Light light;
        if (g.snow.here && !light.dark) {
            const double sun = 1 - light.cover((int) std::lround(g.snow.x), (int) std::lround(g.snow.y), widthOf(sizeOf(g.water)));
            if (sun > .3) drip(sun * 7 * dt);
        }
        if (std::chrono::duration<double>(now - g.stepped).count() > .19) { g.stepped = now; walkAll(light); }
    }
    // A window's usual shadow is a second sun.
    if (desk->first()) {
        TView* v = desk->first();
        do {
            if ((v->state & sfShadow) && dynamic_cast<TWindow*>(v)) { v->setState(sfShadow, False); g.bare.push_back((TWindow*) v); }
            v = v->next;
        } while (v != desk->first());
    }
    const int frame = (int) (std::chrono::duration<double>(now.time_since_epoch()).count() * 8);
    std::ostringstream s;
    s << (int) (g.hour * 40) << ' ' << frame << ' ' << api_pan_x() << ' ' << api_pan_y() << ' ' << g.flowers.size() << ' ' << (int) g.water;
    for (const TRect& r : windows()) s << ' ' << r.a.x << ',' << r.a.y << ',' << r.b.x << ',' << r.b.y;
    for (const Being* b : {&g.snow, &g.wib, &g.wob, &g.cat}) s << ' ' << b->here << b->x << ',' << b->y << b->says;
    if (s.str() == g.sig && g_floor) return;
    g.sig = s.str();
    delete g_floor;
    g_floor = new Floor(desk->size.x, desk->size.y, frame);
    repaint();
}

bool paint(int y, TScreenCell* row, int width) {
    if (!g.on) return false;
    TDeskTop* desk = TProgram::deskTop;
    if (!g_floor || g_floor->W != width || g_floor->H <= y) {
        if (!desk || desk->size.x != width || y >= desk->size.y) return false;
        delete g_floor;
        g_floor = new Floor(width, desk->size.y, 0);
    }
    std::copy_n(&g_floor->cells[(size_t) y * width], width, row);
    return true;
}


std::string command(const std::string& name, const std::map<std::string, std::string>& kv) {
    auto has = [&](const char* k) { auto i = kv.find(k); return i != kv.end() && !i->second.empty(); };
    auto num = [&](const char* k, double d) { return has(k) ? std::atof(kv.at(k).c_str()) : d; };
    if (name == "sun") {
        g.hour = std::fmod(std::fmod(num("hour", g.hour), 24) + 24, 24);
        g.rate = num("rate", g.rate);
        g.walk = num("walk", g.walk) != 0;
        g.label = num("label", g.label) != 0;
        g.words = num("words", g.words) != 0;
        g.homeX = (int) num("home_x", g.homeX);
        g.homeY = (int) num("home_y", g.homeY);
        turn(num("on", 1) != 0);
    } else if (name == "sun_put") {
        const std::string who = has("who") ? kv.at("who") : "";
        Being* b = who == "snowman" ? &g.snow : who == "wib" ? &g.wib : who == "wob" ? &g.wob : who == "cat" ? &g.cat : nullptr;
        if (!b) return "err who is snowman, wib, wob or cat";
        // Words alone do not bring somebody back who has gone.
        if (has("gone") || has("x") || has("y") || has("water")) b->here = num("gone", 0) == 0;
        b->x = num("x", b->x);
        b->y = num("y", b->y);
        if (kv.count("says")) b->says = kv.at("says");
        b->walking = num("walking", 0) != 0;
        if (b == &g.cat) b->asleep = num("asleep", b->asleep) != 0;
        if (b == &g.snow) {
            if (b->here) g.home = false;
            const double to = std::max(0., std::min<double>(kFull, num("water", g.water)));
            if (to < g.water && num("drip", 0)) drip(g.water - to); else g.water = to;
        }
    } else if (name == "sun_clear") {
        g.flowers.clear();
        g.snow = g.wib = g.wob = g.cat = Being();
        g.water = kFull; g.lost = 0; g.home = false;
    }
    return stateJson();
}

}  // namespace sun
