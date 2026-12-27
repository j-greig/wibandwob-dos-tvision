// The wild (wild.h, docs/wild.md): a desktop left alone goes back to nature.
//
// Two clocks. Real seconds move what you can watch: a word in the air, rain, a bird. Wild minutes age what
// grows: they run at the speed set, and the time the program was closed is added when it opens. A plant's
// shape is fixed when it is sown (from its word, its line and a seed) and how much of it shows follows from its
// age, so a year away is worked out in one step.
//
// What comes first follows abandoned land: weeds and grass in minutes, flowers and ferns in hours, then climbers,
// then trees.
#define Uses_TApplication
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TWindow
#define Uses_TScreen
#define Uses_TScreenCell
#include <tvision/tv.h>

#include "desk_clock.h"
#include "wild.h"
#include "desk_mosh.h"
#include "desk_sprites.h"
#include "resident_life.h"
#include "screen_text.h"
#include "core/json_utils.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>
#include <vector>

extern int api_pan_x();

namespace wild {

std::function<void(const std::string&, const std::string&)> openText;
std::function<void(const std::string&)> heard;

namespace {

// ---------------------------------------------------------------- numbers

const double kTickSeconds = 0.05;
const double kDay = 1440;              // wild minutes
const double kPresent = 20;            // seconds the person counts as here after a key or click
const int kMaxTrees = 14, kMaxPines = 7, kMaxInAir = 14;

uint64_t g_rng = 1;
uint32_t rnd() {
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17;
    return (uint32_t)(g_rng >> 16);
}
double unit() { return rnd() % 100000 / 100000.0; }
int pick(int n) { return n > 0 ? (int)(rnd() % (uint32_t)n) : 0; }
bool chance(double perSecond, double dt) { return unit() < perSecond * dt; }

uint32_t hashOf(const std::string& s, uint32_t h = 2166136261u) {
    for (unsigned char c : s) h = (h ^ c) * 16777619u;
    return h;
}
double hash01(uint32_t a, uint32_t b) {
    uint32_t h = (a ^ (b * 0x9E3779B1u)) * 0x85EBCA6Bu;
    h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
    return h % 10000 / 10000.0;
}

// ---------------------------------------------------------------- what there is

enum Kind { Grass, Mushroom, Flower, Fern, Vine, Tree, Pine, kKinds };
const char* const kKindNames[] = {"grass", "mushroom", "flower", "fern", "vine", "tree", "pine"};
const double kGrowMinutes[] = {4, 9, 45, 70, 0, 20 * kDay, 14 * kDay};
const double kLifeDays[] = {20, 6, 80, 200, 0, 0, 0};       // 0: it stays

enum Part { Stem, Leaf, Bloom, Wood, Cap };
struct Bit { int dx, dy; std::string ch; Part part; };        // dy 0 is the row above the ledge, going up

struct Plant {
    int id = 0;
    Kind kind = Grass;
    std::string host;              // window key, "" for the floor
    int at = 0;                    // column in the host's window, or the world column on the floor
    double born = 0;               // wild minutes
    uint32_t seed = 0;
    std::string word, line, from;  // its word, the text that follows it, the window it left
    std::string parents;           // "moon + kettle" for a crossed word
    int holeX = -1, holeY = -1;    // where the word was, in cells of the window `from`
    bool flowered = false;
    std::vector<Bit> bits;         // in the order they grow; a vine's come from the window's size instead
};

struct Flight {                    // a word in the air on its way to where it will grow
    Plant plant;
    double x0, y0, t = 0, secs = 4;
};

struct Mote { double x, y, vx, vy; std::string ch; int fg; char what; double life; };   // r rain, d drip, s snow, l leaf

struct Creature {
    enum What { Bird, Bee, Snail, Deer } what = Bird;
    enum Doing { Coming, Resting, Leaving } doing = Coming;
    double x = 0, y = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0, t = 0, secs = 1, rest = 0;
    std::string host;
    int at = 0, dir = 1, first = 0, second = 0;    // bee: the two flowers' ids
    int fg = 14;
};

struct Pressed { std::string word, parents, from, date; int fg; };   // one line of the herbarium

struct Host {
    TWindow* win;
    std::string key;
    TRect r;
    int depth;                     // 0 is the front window
};

struct State {
    bool on = false;
    double alone = 0;              // wild minutes with nobody here
    double now = 0;                // wild minutes since the wild began
    double base = 0;               // ahead, as the last date= set it: where wild_clear begins again
    double ahead = 0;              // wild minutes the calendar has run ahead of the real one
    double speed = 1, still = 60;
    std::string sky = "auto";
    int nextId = 1, crossed = 0, home = 0;
} g;

std::vector<Plant> g_plants;
std::vector<Flight> g_air;
std::vector<Mote> g_motes;
std::vector<Creature> g_creatures;
std::vector<Pressed> g_herbarium;
std::map<std::string, std::vector<float>> g_snow;    // per host, per column
std::vector<float> g_floorSnow;
double g_flood = 0;                // rows of water on the floor

std::vector<Host> g_hosts;
std::vector<int> g_top;            // the front host at each desk cell, -1 for bare desk
int g_w = 0, g_h = 0;
std::map<std::string, TPoint> g_wasAt;

double g_real = 0, g_lastTick = -1, g_lastPerson = -1000, g_lastSave = 0, g_catchUp = 0, g_wokeAt = 0;
std::time_t g_closedAt = 0;

double realSeconds() {
    using C = ww::Clock;
    static const C::time_point t0 = C::now();
    return std::chrono::duration<double>(C::now() - t0).count();
}
bool present() { return g_real - g_lastPerson < kPresent; }

// ---------------------------------------------------------------- calendar and weather

std::tm calendar() {
    std::time_t t = ww::wallTime() + (std::time_t)(g.ahead * 60);
    std::tm tm{};
    localtime_r(&t, &tm);
    return tm;
}
std::string dateText() {
    std::tm tm = calendar();
    char b[32];
    std::strftime(b, sizeof b, "%Y-%m-%d", &tm);
    return b;
}
// 0 at the start of the year, 1 at its end (northern half of the world).
double yearPart() { return calendar().tm_yday / 365.0; }
bool winter() { double y = yearPart(); return y > 0.90 || y < 0.17; }
bool autumn() { double y = yearPart(); return y > 0.72 && y <= 0.90; }
bool spring() { double y = yearPart(); return y >= 0.17 && y < 0.42; }

std::string sky() {
    if (g.sky != "auto") return g.sky;
    // A spell of weather lasts six hours, and at least four real seconds when time runs fast.
    double spell = std::max(360.0, g.speed / 60 * 4);
    double v = hash01((uint32_t)((ww::wallTime() / 60 + g.ahead) / spell), 77);
    if (winter()) return v < .36 ? "snow" : v < .48 ? "rain" : v < .62 ? "wind" : "clear";
    if (autumn()) return v < .34 ? "rain" : v < .68 ? "wind" : "clear";
    if (spring()) return v < .34 ? "rain" : v < .46 ? "wind" : "clear";
    return v < .16 ? "rain" : "clear";
}

// ---------------------------------------------------------------- the ground

std::string titleOf(TWindow* w) {
    const char* t = w->getTitle(256);
    return t ? t : "";
}

void readDesk() {
    TDeskTop* desk = TProgram::deskTop;
    g_hosts.clear();
    g_w = desk->size.x; g_h = desk->size.y;
    g_top.assign((size_t)g_w * g_h, -1);
    if (!desk->first()) return;
    std::map<std::string, int> seen;
    TView* v = desk->first();
    do {
        auto* w = dynamic_cast<TWindow*>(v);
        if (w && (w->state & sfVisible) && !deskmosh::isShard(w)) g_hosts.push_back({w, titleOf(w), w->getBounds(), (int)g_hosts.size()});
        v = v->next;
    } while (v != desk->first());
    // Two windows of one name are told apart from the back forward: the older keeps the plain name.
    for (size_t i = g_hosts.size(); i-- > 0;) {
        int n = ++seen[g_hosts[i].key];
        if (g_hosts[i].key.empty()) g_hosts[i].key = "window";
        if (n > 1) g_hosts[i].key += " #" + std::to_string(n);
        TRect r = g_hosts[i].r;
        r.intersect(TRect(0, 0, g_w, g_h));
        for (int y = r.a.y; y < r.b.y; ++y)
            for (int x = r.a.x; x < r.b.x; ++x) g_top[(size_t)y * g_w + x] = (int)i;
    }
}
const Host* hostOf(const std::string& key) {
    for (auto& h : g_hosts) if (h.key == key) return &h;
    return nullptr;
}
int topAt(int x, int y) { return x < 0 || y < 0 || x >= g_w || y >= g_h ? -1 : g_top[(size_t)y * g_w + x]; }

// Where a column of a host is on the desk, and the row its plants stand on. False when the host is gone or
// that part of its top edge is off the desk or behind another window.
bool foot(const std::string& host, int at, int& x, int& y, int& depth) {
    if (host.empty()) { x = at - api_pan_x(); y = g_h - 1; depth = -1; return x >= 0 && x < g_w; }
    const Host* h = hostOf(host);
    if (!h || at < 0 || at >= h->r.b.x - h->r.a.x) return false;
    x = h->r.a.x + at; y = h->r.a.y - 1; depth = h->depth;
    return y >= 0 && topAt(x, y + 1) == h->depth;
}

// ---------------------------------------------------------------- shapes

std::string lettersOf(const std::string& s) {
    std::string out;
    for (char c : s) if (std::isalnum((unsigned char)c)) out += c;
    return out.empty() ? "." : out;
}

void add(std::vector<Bit>& v, int dx, int dy, const std::string& ch, Part p) {
    for (auto& b : v) if (b.dx == dx && b.dy == dy) { b.ch = ch; b.part = p; return; }
    v.push_back({dx, dy, ch, p});
}

struct Head { const char* rows[3]; };   // a flower's head, top row first, three cells wide
const Head kHeads[] = {
    {{"   ", "(@)", "   "}}, {{" * ", "*o*", " * "}}, {{"   ", "{*}", " ' "}}, {{"\\|/", "-O-", "/|\\"}},
    {{".:.", ":o:", "':'"}}, {{"   ", "\\Y/", "   "}}, {{"_ _", "(%)", " ~ "}}, {{"   ", "<o>", "   "}},
};

void shape(Plant& p) {
    std::vector<Bit>& b = p.bits;
    b.clear();
    std::string word = lettersOf(p.word), text = p.line.empty() ? p.word : p.line;
    auto h = [&](uint32_t k) { return hash01(p.seed, k); };
    auto letter = [&](size_t i) { return std::string(1, word[i % word.size()]); };
    switch (p.kind) {
    case Grass: {
        int blades = 2 + (int)(h(1) * 3);
        for (int r = 0; r < 3; ++r)
            for (int i = 0; i < blades; ++i) {
                int tall = 1 + (int)(h(10 + i) * 3);
                if (r < tall) add(b, i - blades / 2, r, letter(r + i), Leaf);
            }
        break;
    }
    case Mushroom: {
        std::string cap = "(" + word.substr(0, 7) + ")";
        int half = (int)cap.size() / 2;
        add(b, 0, 0, "|", Stem);
        if (cap.size() > 5) add(b, 1, 0, "|", Stem);
        for (size_t i = 0; i < cap.size(); ++i) add(b, (int)i - half, 1, cap.substr(i, 1), Cap);
        for (size_t i = 1; i + 1 < cap.size(); ++i) add(b, (int)i - half, 2, i == 1 || i + 2 == cap.size() ? "." : "-", Cap);
        break;
    }
    case Flower: {
        int n = std::min<int>((int)word.size(), 9), lean = 0;
        for (int i = 0; i < n; ++i) {
            if (i > 2 && h(30 + i) < .22) lean += h(50) < .5 ? -1 : 1;
            add(b, lean, i, letter(i), Stem);
            if (i > 0 && i < n - 1 && h(60 + i) < .5) add(b, lean + (i % 2 ? 1 : -1), i, i % 2 ? "/" : "\\", Leaf);
        }
        const Head& hd = kHeads[(int)(h(3) * 8) % 8];
        for (int r = 1; r >= -1; --r)
            for (int c = 0; c < 3; ++c)
                if (hd.rows[1 - r][c] != ' ') add(b, lean + c - 1, n + 1 + r - (hd.rows[2][1] == ' ' ? 1 : 0), std::string(1, hd.rows[1 - r][c]), Bloom);
        break;
    }
    case Fern: {
        int n = std::min<int>(8, 3 + (int)word.size() / 2);
        for (int i = 0; i < n; ++i)
            for (int side = -1; side <= 1; side += 2) {
                double u = (i + 1) / (double)n;
                add(b, side * (int)std::lround(u * (n * .8)), (int)std::lround(n * .55 * std::sin(u * 2.5)), letter(i), Leaf);
            }
        break;
    }
    case Tree: {
        int trunk = 5 + (int)(h(1) * 4), rx = 5 + (int)(h(2) * 4), ry = 2 + (int)(h(3) * 2), bend = h(4) < .5 ? -1 : 1;
        for (int i = 0; i < trunk; ++i) add(b, i > trunk / 2 ? bend : 0, i, letter(i), Wood);   // spelled upward
        int cx = trunk > 1 ? bend : 0, cy = trunk + ry - 1;
        for (int k = 0; k < 4; ++k) {                       // the branches, seen when the leaves are down
            int side = k % 2 ? 1 : -1, y = trunk + k / 2, len = 2 + (int)(h(20 + k) * (rx - 2));
            for (int i = 1; i <= len; ++i) add(b, cx + side * i, y + i / 3, i % 3 == 0 ? (side > 0 ? "/" : "\\") : "_", Wood);
        }
        for (int i = 0; i < ry; ++i) add(b, cx, trunk + i, "|", Wood);
        // The crown is the line of text the word stood in, laid row by row, so it can be read.
        std::vector<Bit> crown;
        size_t t = 0;
        for (int y = ry; y >= -ry; --y) {
            double wide = rx * std::sqrt(std::max(0.0, 1 - (double)y * y / ((ry + .6) * (ry + .6))));
            int l = (int)std::lround(wide - h(100 + y) * 1.6), r = (int)std::lround(wide - h(120 + y) * 1.6);
            for (int x = -l; x <= r; ++x, ++t) {
                size_t i = t % (text.size() + 1);
                char c = i < text.size() ? text[i] : ' ';
                crown.push_back({cx + x, cy + y, std::string(1, c), Leaf});
            }
        }
        std::stable_sort(crown.begin(), crown.end(), [&](const Bit& p, const Bit& q) {
            auto d = [&](const Bit& k) { double dx = (k.dx - cx) / 2.0, dy = k.dy - trunk; return dx * dx + dy * dy; };
            return d(p) < d(q);
        });
        for (auto& c : crown) b.push_back(c);                // over the branches, not instead of them
        break;
    }
    case Pine: {
        int tall = 6 + (int)(h(1) * 5);
        add(b, 0, 0, "|", Wood);
        size_t t = 0;
        std::vector<Bit> rows;
        for (int y = tall; y >= 1; --y) {                    // the text runs down the tree from its tip
            int d = tall - y, half = d == 0 ? 0 : (d * 3 / 4) + (d % 3 == 0 ? -1 : 0) + 1;
            for (int x = -half; x <= half; ++x) {
                char c = d == 0 ? '^' : x == -half ? '/' : x == half ? '\\' : ' ';
                if (c == ' ') { size_t i = t++ % (text.size() + 1); c = i < text.size() ? text[i] : ' '; }
                rows.push_back({x, y, std::string(1, c), Leaf});
            }
        }
        std::stable_sort(rows.begin(), rows.end(), [](const Bit& p, const Bit& q) { return p.dy + std::abs(p.dx) < q.dy + std::abs(q.dx); });
        for (auto& c : rows) b.push_back(c);
        break;
    }
    default: break;
    }
}

double grown(const Plant& p) {
    double age = std::max(0.0, g.now - p.born);
    if (p.kind == Vine) return 1;
    return std::min(1.0, std::sqrt(age / kGrowMinutes[p.kind]));
}
int halfWidth(Kind k) { return k == Tree ? 5 : k == Pine ? 4 : k == Fern ? 3 : k == Mushroom ? 3 : k == Vine ? 1 : 1; }
bool blooming(const Plant& p) {
    if (p.kind != Flower || grown(p) < 1) return false;
    if (winter()) return hash01(p.seed, 9) < .35;            // a few flower in the snow
    return !autumn() || hash01(p.seed, 9) < .5;
}
int bloomColour(const Plant& p) {
    if (winter()) return 15;
    const int c[] = {13, 14, 12, 15, 11, 13, 14};
    return c[(int)(hash01(p.seed, 5) * 7) % 7];
}

// A climber's cells, in the window's own coordinates: along the top to the near corner, down the side, along
// the bottom, up the other side. Its letters are the text it came from.
void climb(const Plant& p, const TRect& r, std::vector<Bit>& out) {
    int w = r.b.x - r.a.x, h = r.b.y - r.a.y, dir = p.at < w / 2 ? -1 : 1;
    int most = 2 * (w + h), n = std::min(most, 2 + (int)((g.now - p.born) / 4 > 40 ? 40 + std::sqrt((g.now - p.born) / 4 - 40) : (g.now - p.born) / 4));
    std::string text = p.line.empty() ? p.word : p.line;
    int x = p.at, y = 0, leg = 0;
    for (int i = 0; i < n; ++i) {
        char c = text[i % text.size()];
        out.push_back({x, y, std::string(1, c == ' ' ? '~' : c), Stem});
        double v = hash01(p.seed, 200 + i);
        if (v < .34) {                                       // a leaf outside the frame, now and then a tendril
            if (leg == 0) out.push_back({x, -1, v < .12 ? "," : "'", Leaf});
            else if (leg == 2) for (int k = 1; k <= 1 + (int)(v * 9); ++k) out.push_back({x, h - 1 + k, std::string(1, text[(i + k) % text.size()] == ' ' ? '|' : text[(i + k) % text.size()]), Leaf});
            else out.push_back({leg == 1 ? x + dir : x - dir, y, v < .17 ? "{" : "}", Leaf});
        }
        if (leg == 0) { if (x + dir < 0 || x + dir >= w) { leg = 1; ++y; } else x += dir; }
        else if (leg == 1) { if (y + 1 >= h) { leg = 2; x -= dir; } else ++y; }
        else if (leg == 2) { if (x - dir < 0 || x - dir >= w) { leg = 3; --y; } else x -= dir; }
        else { if (y <= 1) break; --y; }
    }
}

struct Ink { int fg, bg; };
Ink inkOf(const Plant& p, const Bit& b, size_t i) {
    double v = hash01(p.seed, 300 + (uint32_t)i);
    if (b.part == Bloom) return {bloomColour(p), -1};
    if (b.part == Cap) { int c = p.seed % 2 ? 4 : 6; return b.dy == 2 ? Ink{c == 4 ? 12 : 6, -1} : Ink{15, c}; }
    if (b.part == Wood) return std::isalpha((unsigned char)b.ch[0]) ? Ink{14, 6} : Ink{winter() ? 7 : 6, -1};
    if (p.kind == Pine) return {v < .12 ? 14 : 10, 2};
    if (p.kind == Tree) {              // a crown is solid, one colour of leaf to a tree in autumn
        if (!autumn()) return {spring() ? 0 : 10, spring() ? 10 : 2};
        switch (p.seed % 3) { case 0: return {14, 4}; case 1: return {14, 6}; default: return {4, 14}; }
    }
    if (p.kind == Vine) return {autumn() ? (v < .5 ? 12 : 14) : winter() ? (v < .5 ? 2 : 10) : 10, -1};
    if (autumn()) return {(const int[]){14, 6, 12, 14, 10}[(int)(v * 5) % 5], -1};
    if (winter()) return {p.kind == Fern ? 6 : p.kind == Grass ? 2 : 7, -1};
    return {p.kind == Mushroom ? 7 : v < .8 ? 10 : 2, -1};
}
int colourOf(const Plant& p, const Bit& b, size_t i) {      // of a leaf in the air
    Ink k = inkOf(p, b, i);
    return p.kind == Tree && k.fg == 4 ? 14 : k.fg;
}
// Leaves of a broad tree are down in winter and come down through the autumn.
bool leafOn(const Plant& p, size_t i) {
    if (p.kind != Tree) return true;
    double y = yearPart(), v = hash01(p.seed, 500 + (uint32_t)i);
    if (winter()) return v < .04;
    if (autumn()) return v > (y - .74) / .16;
    if (y < .27) return v < (y - .17) / .10;
    return true;
}

// ---------------------------------------------------------------- sowing

Plant* byId(int id) { for (auto& p : g_plants) if (p.id == id) return &p; return nullptr; }

Kind kindFor(const std::string& word) {
    // log10 of the minutes alone: 1 is ten minutes, 2 under two hours, 3 most of a day, 4 a week.
    double age = std::log10(g.alone + 1), v = unit();
    int trees = 0, pines = 0;
    for (auto& p : g_plants) { trees += p.kind >= Tree; pines += p.kind == Pine; }
    if (age > 3 && trees < kMaxTrees && word.size() > 3 && v < .45) return pines < kMaxPines && (winter() || v < .12) ? Pine : Tree;
    if (age > 2.3 && v > .84) return Vine;
    if (age > 1 && word.size() > 3) return v < .62 ? Flower : Fern;
    return word.size() > 2 && v > .72 ? Mushroom : Grass;
}

bool roomAt(const std::string& host, int at, Kind k) {
    int x, y, d;
    if (!foot(host, at, x, y, d)) return false;
    if (k == Vine) {
        if (host.empty()) return false;
        for (auto& p : g_plants) if (p.kind == Vine && p.host == host) return false;
        return true;
    }
    if (y < (k == Tree ? 10 : k == Pine ? 8 : k == Flower ? 5 : 2)) return false;
    auto crowded = [&](const Plant& p) {
        if (p.host != host || p.kind == Vine) return false;
        int gap = (k >= Tree && p.kind >= Tree) ? 9 : (k >= Tree || p.kind >= Tree) ? 2 : (halfWidth(k) + halfWidth(p.kind));
        return std::abs(p.at - at) <= gap;
    };
    for (auto& p : g_plants) if (crowded(p)) return false;
    for (auto& f : g_air) if (crowded(f.plant)) return false;
    return true;
}

// Every column where something could stand: window tops in view, and the floor.
bool findRoom(Plant& p) {
    int tops = 0;
    for (auto& h : g_hosts) if (h.r.a.y > 1) tops += h.r.b.x - h.r.a.x;
    for (int tries = 0; tries < 40; ++tries) {
        int k = pick(tops + g_w);
        std::string host;
        int at = 0;
        if (k < tops) {
            for (auto& h : g_hosts) {
                if (h.r.a.y <= 1) continue;
                int w = h.r.b.x - h.r.a.x;
                if (k < w) { host = h.key; at = k; break; }
                k -= w;
            }
        } else at = k - tops + api_pan_x();
        if (p.kind == Vine && host.empty() && !g_hosts.empty()) { auto& h = g_hosts[pick((int)g_hosts.size())]; host = h.key; at = pick(h.r.b.x - h.r.a.x); }
        if (roomAt(host, at, p.kind)) { p.host = host; p.at = at; return true; }
    }
    return false;
}

// The text in view: words of two letters or more that are still in their place.
struct Found { std::string word, line, from; int x, y, hx, hy; };

const std::vector<TScreenCell>* g_under = nullptr;   // set while the windows are being read

std::string under(int x, int y) {      // a desk cell without the wild on it
    const auto& u = *g_under;
    size_t i = (size_t)(y + TProgram::deskTop->origin.y) * TScreen::screenWidth + x + TProgram::deskTop->origin.x;
    return i < u.size() ? ww::cellText(u[i]) : " ";
}
bool goneFrom(const std::string& from, int hx, int hy) {
    auto in = [&](const Plant& p) { return p.from == from && p.holeY == hy && hx >= p.holeX && hx < p.holeX + (int)p.word.size(); };
    for (auto& p : g_plants) if (in(p)) return true;
    for (auto& f : g_air) if (in(f.plant)) return true;
    return false;
}
void wordsIn(const Host& h, std::vector<Found>& out) {
    if (out.empty() || !g_under) g_under = &sprites::underneath();
    std::string flow;                  // the window's text in reading order, for the line a word belongs to
    std::vector<std::pair<size_t, Found>> found;
    for (int y = std::max(0, h.r.a.y + 1); y < std::min(g_h, h.r.b.y - 1); ++y) {
        std::string run;
        int start = 0;
        for (int x = h.r.a.x + 1; x < h.r.b.x; ++x) {
            std::string c = x < h.r.b.x - 1 && x >= 0 && x < g_w && topAt(x, y) == h.depth ? under(x, y) : " ";
            bool letter = c.size() == 1 && (std::isalnum((unsigned char)c[0]) || (c[0] == '\'' && !run.empty()));
            if (letter) { if (run.empty()) start = x; run += c; continue; }
            if (!run.empty()) {
                if (run.size() > 1 && !goneFrom(h.key, start - h.r.a.x, y - h.r.a.y))
                    found.push_back({flow.size(), {run, "", h.key, start, y, start - h.r.a.x, y - h.r.a.y}});
                flow += run + (c.size() == 1 && std::ispunct((unsigned char)c[0]) ? c : "") + " ";
                run.clear();
            }
        }
    }
    for (auto& f : found) {
        f.second.line = flow.substr(f.first, 160);
        while (!f.second.line.empty() && f.second.line.back() != ' ') f.second.line.pop_back();
        while (!f.second.line.empty() && f.second.line.back() == ' ') f.second.line.pop_back();
        out.push_back(f.second);
    }
}

void tell(const std::string& what) {
    ww::deskRecordMark("wild " + what);
    if (heard) heard(what);
}
void mark(const std::string& what, const Plant& p) {
    int x = 0, y = 0, d = 0;
    foot(p.host, p.at, x, y, d);
    tell(what + " " + p.word + " " + kKindNames[p.kind] + " " + std::to_string(x) + " " + std::to_string(y));
}

void sow(Plant p, double born) {
    p.born = born;
    if (!p.id) p.id = g.nextId++;
    shape(p);
    g_plants.push_back(p);
    mark("sow", p);
}

// One word leaves its window. at: where it lands, or anywhere there is room. now: with no flight.
bool loosen(const Found& f, Kind k, const std::string* host, int at, bool atOnce, double born) {
    Plant p;
    p.kind = k; p.word = f.word; p.line = f.line; p.from = f.from; p.holeX = f.hx; p.holeY = f.hy;
    p.seed = hashOf(f.word, hashOf(f.from) ^ rnd());
    if (host) { p.host = *host; p.at = at; }
    else if (!findRoom(p)) return false;
    if (atOnce) { sow(p, born); return true; }
    p.id = g.nextId++;
    Flight fl;
    fl.plant = p; fl.x0 = f.x; fl.y0 = f.y; fl.secs = 3 + unit() * 2.5;
    g_air.push_back(fl);
    mark("loose", p);
    return true;
}

bool loosenAny(bool atOnce, double born) {
    std::vector<Found> words;
    for (auto& h : g_hosts) wordsIn(h, words);
    if (words.empty()) return false;
    const Found& f = words[pick((int)words.size())];
    return loosen(f, kindFor(f.word), nullptr, 0, atOnce, born);
}

// How many plants a desk left alone this long holds.
int capacity() {
    int ground = g_w;
    for (auto& h : g_hosts) if (h.r.a.y > 1) ground += h.r.b.x - h.r.a.x;
    return (int)std::min(3 + 8 * std::log(1 + g.alone), ground / 3.0);
}

void press(const Plant& p) {
    for (auto& e : g_herbarium) if (e.word == p.word && e.from == p.from) return;
    g_herbarium.push_back({p.word, p.parents, p.from, dateText(), bloomColour(p)});
}

// Two words in flower make a third: the front of one, the back of the other.
bool cross(const Plant& a, const Plant& b, double born, bool atOnce) {
    std::string wa = lettersOf(a.word), wb = lettersOf(b.word);
    Plant p;
    p.word = wa.substr(0, (wa.size() + 1) / 2) + wb.substr(wb.size() / 2);
    if (p.word == wa || p.word == wb || p.word.size() > 14) return false;
    p.line = p.word;
    std::string la = a.line, lb = b.line;        // and its line is the two lines, word about
    std::istringstream sa(la), sb(lb);
    std::string x, y;
    while (p.line.size() < 120 && (sa >> x)) { p.line += " " + x; if (sb >> y && sb >> y) p.line += " " + y; }
    p.kind = Flower;
    p.from = a.from == b.from ? a.from : a.from + " + " + b.from;
    p.parents = a.word + " + " + b.word;
    p.seed = hashOf(p.word, a.seed ^ b.seed);
    if (!findRoom(p)) return false;
    ++g.crossed;
    if (atOnce) sow(p, born);
    else {
        int fx = 0, fy = 0, d = 0;
        foot(b.host, b.at, fx, fy, d);
        p.id = g.nextId++;
        Flight fl; fl.plant = p; fl.x0 = fx; fl.y0 = fy - 5; fl.secs = 3.5;
        g_air.push_back(fl);
        mark("cross", p);
    }
    return true;
}

// ---------------------------------------------------------------- ageing

void age(bool showing) {
    for (size_t i = 0; i < g_plants.size();) {
        Plant& p = g_plants[i];
        if (!p.flowered && blooming(p)) { p.flowered = true; press(p); mark("bloom", p); }
        double days = kLifeDays[p.kind] * (.6 + .8 * hash01(p.seed, 4));
        bool dead = days > 0 && g.now - p.born > days * kDay;
        if (dead) {                    // the word goes home
            if (showing) mark("home", p);
            ++g.home;
            g_plants.erase(g_plants.begin() + i);
        } else ++i;
    }
}

// Snow that fell while nobody looked, or none out of season.
void lay() {
    auto fill = [](std::vector<float>& s, int n, double deep) {
        s.assign(n, 0);
        if (winter()) for (int i = 0; i < n; ++i) s[i] = (float)(deep + .15 * std::sin(i * .35 + deep * 9) + .1 * std::sin(i * 1.1));
    };
    fill(g_floorSnow, g_w, .9);
    g_snow.clear();
    for (auto& h : g_hosts) fill(g_snow[h.key], h.r.b.x - h.r.a.x, .4 + .25 * hash01(hashOf(h.key), 3));
    g_flood = 0;
}

// Time that passed unseen: a closed program, or skip=. In steps that lengthen with the time already spent alone.
void pass(double minutes) {
    double left = minutes;
    for (int guard = 0; left > 0 && guard < 600; ++guard) {
        double step = std::min(left, std::max(1.0, std::max(g.alone * .08, minutes / 500)));
        left -= step;
        g.now += step; g.alone += step; g.ahead += step;
        age(false);
        for (int k = 0; k < 6 && (int)g_plants.size() < capacity(); ++k) if (!loosenAny(true, g.now - unit() * step)) break;
        std::vector<int> open;
        for (auto& p : g_plants) if (blooming(p)) open.push_back(p.id);
        if (open.size() > 1 && unit() < std::min(.5, step / 600)) {
            Plant a = *byId(open[pick((int)open.size())]), b = *byId(open[pick((int)open.size())]);
            if (a.id != b.id) cross(a, b, g.now, true);
        }
    }
    age(false);
    lay();
}

// ---------------------------------------------------------------- creatures

void leave(Creature& c) {
    c.doing = Creature::Leaving;
    c.x0 = c.x; c.y0 = c.y; c.t = 0;
    c.dir = c.x < g_w / 2 ? -1 : 1;
    c.x1 = c.dir < 0 ? -12 : g_w + 12;
    c.y1 = c.what == Creature::Deer ? c.y : -3;
    c.secs = c.what == Creature::Deer ? std::abs(c.x1 - c.x0) / 26 : 1.6;
}

bool visit(Creature::What what) {
    Creature c;
    c.what = what;
    c.dir = pick(2) ? 1 : -1;
    c.x0 = c.dir > 0 ? -4 : g_w + 4;
    if (what == Creature::Bird) {
        for (int tries = 0; tries < 20; ++tries) {
            const Host* h = g_hosts.empty() ? nullptr : &g_hosts[pick((int)g_hosts.size())];
            c.host = h && pick(4) ? h->key : "";
            c.at = c.host.empty() ? pick(g_w) + api_pan_x() : pick(h->r.b.x - h->r.a.x);
            int x, y, d;
            if (!foot(c.host, c.at, x, y, d) || y < 1) continue;
            c.y0 = pick(std::max(1, g_h / 2)); c.secs = 2 + unit(); c.rest = 5 + unit() * 14;
            c.fg = winter() ? 12 : (int[]){14, 11, 15, 12}[pick(4)];
            g_creatures.push_back(c);
            return true;
        }
        return false;
    }
    if (what == Creature::Bee) {
        std::vector<int> open;
        for (auto& p : g_plants) if (blooming(p)) open.push_back(p.id);
        if (open.size() < 2) return false;
        int a = pick((int)open.size()), b = pick((int)open.size() - 1);
        if (b >= a) ++b;
        c.first = open[a]; c.second = open[b];
        c.y0 = pick(std::max(1, g_h)); c.secs = 3; c.fg = 14;
    } else if (what == Creature::Snail) {
        if (g_hosts.empty()) return false;
        const Host& h = g_hosts[pick((int)g_hosts.size())];
        c.host = h.key; c.at = c.dir > 0 ? 0 : h.r.b.x - h.r.a.x - 2;
        int x, y, d;
        if (!foot(c.host, c.at, x, y, d)) return false;
        c.doing = Creature::Resting; c.x = c.at; c.fg = 6;
    } else {
        c.y0 = c.y1 = g_h - 1;
        c.x1 = 6 + pick(std::max(1, g_w - 14));
        c.secs = std::abs(c.x1 - c.x0) / 7; c.rest = 5 + unit() * 6; c.fg = 6;
    }
    c.x = c.what == Creature::Snail ? c.x : c.x0; c.y = c.y0;
    g_creatures.push_back(c);
    return true;
}

void moveCreatures(double dt) {
    for (size_t i = 0; i < g_creatures.size();) {
        Creature& c = g_creatures[i];
        bool gone = false;
        c.t += dt;
        if (c.what == Creature::Snail) {
            const Host* h = hostOf(c.host);
            c.x += c.dir * dt * .7;
            c.at = (int)c.x;
            gone = !h || c.at < 0 || c.at > h->r.b.x - h->r.a.x - 2;
            for (size_t k = 0; k < g_plants.size() && !gone; ++k)       // grass in its way is eaten
                if (g_plants[k].host == c.host && g_plants[k].kind == Grass && std::abs(g_plants[k].at - c.at) < 2) { ++g.home; g_plants.erase(g_plants.begin() + k); break; }
        } else if (c.doing == Creature::Resting) {
            int x, y, d;
            if (c.what == Creature::Bird) {
                if (!foot(c.host, c.at, x, y, d)) leave(c);
                else { c.x = x; c.y = y; if (chance(.5, dt)) { int to = c.at + (pick(2) ? 2 : -2); c.dir = to > c.at ? 1 : -1; if (foot(c.host, to, x, y, d)) c.at = to; } }
            }
            if (c.doing == Creature::Resting && c.t > c.rest) leave(c);
        } else {
            int x = 0, y = 0, d = 0;
            if (c.doing == Creature::Coming && c.what == Creature::Bird) { if (foot(c.host, c.at, x, y, d)) { c.x1 = x; c.y1 = y; } else leave(c); }
            if (c.doing == Creature::Coming && c.what == Creature::Bee) {
                Plant* p = byId(c.first);
                if (!p || !foot(p->host, p->at, x, y, d)) leave(c);
                else { c.x1 = x; c.y1 = y - (int)lettersOf(p->word).size() - 1; }
            }
            double u = std::min(1.0, c.t / std::max(.1, c.secs)), e = c.what == Creature::Deer ? u : u * u * (3 - 2 * u);
            c.x = c.x0 + (c.x1 - c.x0) * e;
            c.y = c.y0 + (c.y1 - c.y0) * e;
            if (c.what == Creature::Bee) { c.x += std::sin(c.t * 5) * 1.6; c.y += std::sin(c.t * 7) * .8; }
            if (u >= 1) {
                if (c.doing == Creature::Leaving) gone = true;
                else if (c.what == Creature::Bee && c.second) {
                    // From the first flower to the second; there the two words cross.
                    Plant* a = byId(c.first);
                    if (c.fg == 14 && a) { c.fg = bloomColour(*a) == 14 ? 15 : bloomColour(*a); std::swap(c.first, c.second); c.x0 = c.x1; c.y0 = c.y1; c.t = 0; }
                    else {
                        Plant *from = byId(c.second), *to = byId(c.first);
                        if (from && to) { Plant pa = *from, pb = *to; cross(pa, pb, g.now, false); }
                        c.second = 0;
                        leave(g_creatures[i]);
                    }
                } else { c.doing = Creature::Resting; c.t = 0; if (c.what == Creature::Bird) tell("bird " + std::to_string((int)c.x) + " " + std::to_string((int)c.y)); }
            }
        }
        if (gone) g_creatures.erase(g_creatures.begin() + i); else ++i;
    }
}

// ---------------------------------------------------------------- weather on the desk

// The host whose top edge is under this cell, or -2 for the floor, or -1 for neither.
int ledgeUnder(int x, int y) {
    if (y >= g_h - 1) return -2;
    int k = topAt(x, y + 1);
    return k >= 0 && g_hosts[k].r.a.y == y + 1 && topAt(x, y) != k ? k : -1;
}

void moveMotes(double dt, const std::string& w) {
    double gust = w == "wind" ? 9 : 0;
    for (size_t i = 0; i < g_motes.size();) {
        Mote& m = g_motes[i];
        int wasY = (int)std::floor(m.y);
        m.x += (m.vx + (m.what == 'l' || m.what == 's' ? gust + std::sin(g_real * 1.7 + m.life * 9) * 2.2 : 0)) * dt;
        m.y += m.vy * dt;
        bool gone = m.y >= g_h || m.x < -3 || m.x > g_w + 3;
        for (int y = std::max(0, wasY); !gone && y <= (int)std::floor(m.y) && y < g_h; ++y) {
            int x = (int)std::lround(m.x);
            if (x < 0 || x >= g_w) break;
            int k = ledgeUnder(x, y);
            if (k == -1) continue;
            gone = true;
            if (m.what == 's') {
                auto& s = k == -2 ? g_floorSnow : g_snow[g_hosts[k].key];
                s.resize(k == -2 ? g_w : g_hosts[k].r.b.x - g_hosts[k].r.a.x);
                size_t at = k == -2 ? x : x - g_hosts[k].r.a.x;
                for (size_t i = at > 1 ? at - 2 : 0; i <= at + 2 && i < s.size(); ++i)
                    s[i] = std::min(k == -2 ? 1.8f : 1.0f, s[i] + (i == at ? .12f : .06f));
            } else if (m.what == 'r' && k >= 0 && unit() < .10) {
                // Rain on a window runs to its edge and drips from there.
                const Host& h = g_hosts[k];
                int ex = pick(2) ? h.r.a.x - 1 : h.r.b.x;
                if (ex >= 0 && ex < g_w && topAt(ex, h.r.a.y) != k) g_motes.push_back({(double)ex, (double)h.r.a.y, 0, 11, "o", 11, 'd', (double)(h.r.b.x - h.r.a.x)});
            } else if (m.what == 'd' || (m.what == 'r' && k == -2)) {
                if (k == -2) g_flood = std::min(2.6, g_flood + (m.what == 'd' ? .012 : .0035));
                if (m.what == 'd') tell("drip " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string((int)m.life));
            }
        }
        if (gone && i < g_motes.size()) g_motes.erase(g_motes.begin() + i); else ++i;
    }
}

void weather(double dt) {
    std::string w = sky();
    if (w == "rain") {
        for (int n = 0; n < 3; ++n) if (g_motes.size() < 90) g_motes.push_back({(double)pick(g_w + 6), -1, -5, 26 + unit() * 10, "/", n ? 9 : 11, 'r', 0});
    } else if (w == "snow") {
        for (int n = 0; n < 2; ++n) if (g_motes.size() < 140 && chance(g_w / 7.0, dt)) g_motes.push_back({(double)pick(g_w), -1, 0, 3 + unit() * 3, (const char*[]){"*", ".", "+", "."}[pick(4)], 15, 's', unit()});
    }
    if (w != "rain") g_flood = std::max(0.0, g_flood - dt * .035);
    float melt = (float)(dt * (w == "snow" ? 0 : winter() ? .004 : .25));
    auto settle = [&](std::vector<float>& s) {
        for (size_t i = 0; i < s.size(); ++i) {
            s[i] = std::max(0.0f, s[i] - melt);
            size_t j = i + 1;
            if (j < s.size() && std::fabs(s[i] - s[j]) > .3f) { float d = (s[i] - s[j]) * .2f; s[i] -= d; s[j] += d; }
        }
    };
    settle(g_floorSnow);
    for (auto& s : g_snow) settle(s.second);
    // Leaves come down in autumn, more in a wind.
    if (autumn() && g_motes.size() < 90)
        for (auto& p : g_plants)
            if (p.kind == Tree && grown(p) > .5 && chance(w == "wind" ? 1.6 : .35, dt)) {
                int x, y, d;
                size_t i = pick((int)p.bits.size());
                if (p.bits[i].part != Leaf || !leafOn(p, i) || !foot(p.host, p.at, x, y, d)) continue;
                g_motes.push_back({(double)x + p.bits[i].dx, (double)y - p.bits[i].dy, 0, 2.5 + unit() * 2, p.bits[i].ch == " " ? "'" : p.bits[i].ch, colourOf(p, p.bits[i], i), 'l', unit()});
            }
    moveMotes(dt, w);
}

// A window that moves shakes off its snow and some leaves.
void shake() {
    std::map<std::string, TPoint> at;
    for (auto& h : g_hosts) {
        at[h.key] = h.r.a;
        auto was = g_wasAt.find(h.key);
        if (was == g_wasAt.end() || was->second == h.r.a) continue;
        auto s = g_snow.find(h.key);
        if (s != g_snow.end())
            for (size_t i = 0; i < s->second.size(); ++i)
                if (s->second[i] > .3f && g_motes.size() < 160) {
                    g_motes.push_back({(double)h.r.a.x + i, (double)h.r.a.y - 1, 0, 9 + unit() * 6, "*", 15, 'l', unit()});
                    s->second[i] *= .2f;
                }
        for (auto& p : g_plants)
            if (p.host == h.key && p.kind >= Fern && !p.bits.empty() && unit() < .5) {
                const Bit& b = p.bits[pick((int)p.bits.size())];
                g_motes.push_back({(double)h.r.a.x + p.at + b.dx, (double)h.r.a.y - 1 - b.dy, 0, 5, b.ch, colourOf(p, b, 0), 'l', unit()});
            }
    }
    g_wasAt.swap(at);
}

// ---------------------------------------------------------------- drawing

using Cells = std::vector<sprites::LayerCell>;

void cell(Cells& out, int x, int y, const std::string& ch, int fg, const std::string& expect = "", int bg = -1) {
    if (x >= 0 && y >= 0 && x < g_w && y < g_h) out.push_back({x, y, ch, fg, bg, expect});
}

// A plant is in front of its own window and every window behind it, and behind the ones in front of it. While
// the person is here the inside of the window they are using stays clear.
bool hidden(int x, int y, int depth) {
    int k = topAt(x, y);
    if (k < 0) return false;
    if (depth > k) return true;
    if (k == 0 && present()) { TRect in = g_hosts[0].r; in.grow(-1, -1); TPoint p; p.x = x; p.y = y; return in.contains(p); }
    return (g_hosts[k].win->state & sfModal) != 0;
}

void drawPlant(Cells& out, const Plant& p, const std::string& w) {
    int x, y, depth;
    if (p.kind == Vine) {
        const Host* h = hostOf(p.host);
        if (!h) return;
        std::vector<Bit> bits;
        climb(p, h->r, bits);
        for (size_t i = 0; i < bits.size(); ++i) {
            int cx = h->r.a.x + bits[i].dx, cy = h->r.a.y + bits[i].dy;
            if (!hidden(cx, cy, h->depth)) cell(out, cx, cy, bits[i].ch, colourOf(p, bits[i], i));
        }
        return;
    }
    if (!foot(p.host, p.at, x, y, depth)) return;
    size_t n = (size_t)std::ceil(grown(p) * p.bits.size());
    bool blow = w == "wind", open = blooming(p);
    const auto* snow = p.host.empty() ? &g_floorSnow : (g_snow.count(p.host) ? &g_snow[p.host] : nullptr);
    size_t column = p.host.empty() ? x : p.at;
    bool white = snow && column < snow->size() && (*snow)[column] > .35f;
    std::map<int, int> highest;
    if (white) for (size_t i = 0; i < n; ++i) { auto& t = highest[p.bits[i].dx]; t = std::max(t, p.bits[i].dy); }
    for (size_t i = 0; i < n && i < p.bits.size(); ++i) {
        const Bit& b = p.bits[i];
        if (b.part == Leaf && !leafOn(p, i)) continue;
        if (b.part == Bloom && !open) continue;
        int sway = blow ? (int)std::lround(std::sin(g_real * 2.4 + x * .15) * .7 * b.dy / 5.0 + b.dy / 9.0) : 0;
        int cx = x + b.dx + sway, cy = y - b.dy;
        if (hidden(cx, cy, depth)) continue;
        Ink k = inkOf(p, b, i);
        if (white && b.dy == highest[b.dx] && b.dy > 0) k = {k.bg < 0 ? 15 : 0, k.bg < 0 ? -1 : 15};   // snow on top
        cell(out, cx, cy, b.ch, k.fg, "", k.bg);
    }
}

void drawHole(Cells& out, const Plant& p) {
    if (p.holeY < 0) return;
    const Host* h = hostOf(p.from);
    if (!h) return;
    for (size_t i = 0; i < p.word.size(); ++i) {
        int x = h->r.a.x + p.holeX + (int)i, y = h->r.a.y + p.holeY;
        if (topAt(x, y) == h->depth) cell(out, x, y, " ", 7, p.word.substr(i, 1));
    }
}

void drawSnow(Cells& out, const std::vector<float>& s, int x0, int y, int depth) {
    static const char* const part[] = {"", "▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};
    for (size_t i = 0; i < s.size(); ++i) {
        int x = x0 + (int)i;
        if (depth >= 0 && topAt(x, y + 1) != depth) continue;
        float d = s[i];
        for (int row = 0; d > .06f; ++row, d -= 1) {
            int k = std::min(8, (int)(d * 8 + .5));
            if (k > 0 && !hidden(x, y - row, depth)) cell(out, x, y - row, part[k], 15);
        }
    }
}

const char* const kDeer[2][4] = {
    {"     YY ", " ,___('>", " (   /  ", " /\\ /\\  "},
    {"     YY ", " ,___('>", " (   /  ", "  || ||  "}};

std::string mirrored(const std::string& s) {
    std::string o(s.rbegin(), s.rend());
    for (char& c : o) c = c == '(' ? ')' : c == ')' ? '(' : c == '>' ? '<' : c == '<' ? '>' : c == '/' ? '\\' : c == '\\' ? '/' : c;
    return o;
}

void drawCreature(Cells& out, const Creature& c) {
    int x = (int)std::lround(c.x), y = (int)std::lround(c.y);
    auto put = [&](int px, int py, std::string s) {
        for (size_t i = 0; i < s.size(); ++i) if (s[i] != ' ') cell(out, px + (int)i, py, s.substr(i, 1), c.fg);
    };
    if (c.what == Creature::Bird) {
        if (c.doing == Creature::Resting) put(x - 1, y, c.dir > 0 ? "(o>" : "<o)");
        else put(x - 1, y, (int)(c.t * 7) % 2 ? "\\v/" : "-v-");
    } else if (c.what == Creature::Bee) put(x, y, (int)(c.t * 12) % 2 ? "8'" : "8,");
    else if (c.what == Creature::Snail) {
        int fx, fy, d;
        if (foot(c.host, c.at, fx, fy, d)) put(fx, fy, c.dir > 0 ? "@\"" : "\"@");
    } else {
        bool walking = c.doing != Creature::Resting;
        bool left = (c.doing == Creature::Leaving ? c.x1 < c.x0 : c.x1 < c.x0);
        for (int r = 0; r < 4; ++r) {
            std::string s = kDeer[walking && (int)(c.t * 5) % 2][r];
            put(x - 4, y - 3 + r, left ? mirrored(s) : s);
        }
    }
}

void draw(Cells& out) {
    if (!g.on || !g_w) return;
    readDesk();                        // a drag moves windows between ticks
    std::string w = sky();
    for (auto& p : g_plants) drawHole(out, p);
    for (auto& f : g_air) drawHole(out, f.plant);
    drawSnow(out, g_floorSnow, 0, g_h - 1, -1);
    for (auto& s : g_snow) if (const Host* h = hostOf(s.first)) if (h->r.a.y > 0) drawSnow(out, s.second, h->r.a.x, h->r.a.y - 1, h->depth);
    // Back windows first, big things before small, the floor last.
    std::vector<const Plant*> order;
    for (auto& p : g_plants) order.push_back(&p);
    std::stable_sort(order.begin(), order.end(), [](const Plant* a, const Plant* b) {
        auto rank = [](const Plant* p) { const Host* h = p->host.empty() ? nullptr : hostOf(p->host); return (h ? -h->depth : 1000) * 10 - (int)p->kind; };
        return rank(a) < rank(b);
    });
    for (auto* p : order) drawPlant(out, *p, w);
    for (int r = 0; r < (int)std::ceil(g_flood); ++r)
        for (int x = 0; x < g_w; ++x) {
            bool surface = r == (int)std::ceil(g_flood) - 1;
            if (surface && g_flood - r < .5 && hash01(x / 3, (uint32_t)(g_real * 1.2)) > (g_flood - r) * 2) continue;
            if (!hidden(x, g_h - 1 - r, -1)) cell(out, x, g_h - 1 - r, (x + r * 3 + (int)(g_real * 2)) % 5 < 2 ? "-" : "~", surface ? 11 : 9);
        }
    for (auto& m : g_motes) cell(out, (int)std::lround(m.x), (int)std::floor(m.y), m.ch, m.fg);
    for (auto& c : g_creatures) drawCreature(out, c);
    for (auto& f : g_air) {
        int x, y, d;
        if (!foot(f.plant.host, f.plant.at, x, y, d)) continue;
        double u = std::min(1.0, f.t / f.secs), e = u * u * (3 - 2 * u);
        double len = (double)f.plant.word.size();
        for (size_t i = 0; i < f.plant.word.size(); ++i) {   // the letters loosen on the way and gather at the end
            double open = std::sin(u * 3.14159);
            double lx = f.x0 + (x - f.x0) * e + (i - (len - 1) / 2 * u) * (1 - u * .8 + open * .9);
            double ly = f.y0 + (y - f.y0) * e - open * 5 + std::sin(f.t * 3 + i * 1.3) * open * 1.4;
            cell(out, (int)std::lround(lx), (int)std::lround(ly), f.plant.word.substr(i, 1), 15);
        }
    }
}

// ---------------------------------------------------------------- the file

std::string file(const char* name) { return life::home() + "/" + name; }
std::string clean(std::string s) { for (char& c : s) if (c == '\t' || c == '\n' || c == '\r') c = ' '; return s; }

void save() {
    std::ostringstream o;
    o << "; The wild on this desk (docs/wild.md). Delete this file to begin again.\n"
      << "wild\t" << g.on << "\t" << g.alone << "\t" << g.now << "\t" << g.ahead << "\t" << g.speed << "\t" << (long long)std::time(nullptr)
      << "\t" << g.nextId << "\t" << g.crossed << "\t" << g.home << "\t" << g.still << "\n";
    auto line = [&](const Plant& p) {
        o << "plant\t" << kKindNames[p.kind] << "\t" << clean(p.host) << "\t" << p.at << "\t" << p.born << "\t" << p.seed << "\t" << p.holeX << "\t"
          << p.holeY << "\t" << p.flowered << "\t" << clean(p.word) << "\t" << clean(p.from) << "\t" << clean(p.parents) << "\t" << clean(p.line) << "\n";
    };
    for (auto& p : g_plants) line(p);
    for (auto& f : g_air) { Plant p = f.plant; p.born = g.now; line(p); }
    for (auto& e : g_herbarium) o << "pressed\t" << clean(e.word) << "\t" << clean(e.parents) << "\t" << clean(e.from) << "\t" << e.date << "\t" << e.fg << "\n";
    std::string path = file("WILD.TXT"), tmp = path + ".TMP";
    { std::ofstream f(tmp, std::ios::trunc); f << o.str(); if (!f) return; }
    std::rename(tmp.c_str(), path.c_str());
}

void load() {
    std::ifstream in(file("WILD.TXT"));
    std::string l;
    while (std::getline(in, l)) {
        std::vector<std::string> f;
        std::string cur;
        for (char c : l) { if (c == '\t') { f.push_back(cur); cur.clear(); } else cur += c; }
        f.push_back(cur);
        if (f[0] == "wild" && f.size() >= 11) {
            g.on = f[1] == "1"; g.alone = std::atof(f[2].c_str()); g.now = std::atof(f[3].c_str()); g.ahead = std::atof(f[4].c_str());
            g_closedAt = (std::time_t)std::atoll(f[6].c_str());
            g.nextId = std::atoi(f[7].c_str()); g.crossed = std::atoi(f[8].c_str()); g.home = std::atoi(f[9].c_str()); g.still = std::atof(f[10].c_str());
        } else if (f[0] == "plant" && f.size() >= 13) {
            Plant p;
            for (int k = 0; k < kKinds; ++k) if (f[1] == kKindNames[k]) p.kind = (Kind)k;
            p.host = f[2]; p.at = std::atoi(f[3].c_str()); p.born = std::atof(f[4].c_str()); p.seed = (uint32_t)std::strtoul(f[5].c_str(), nullptr, 10);
            p.holeX = std::atoi(f[6].c_str()); p.holeY = std::atoi(f[7].c_str()); p.flowered = f[8] == "1";
            p.word = f[9]; p.from = f[10]; p.parents = f[11]; p.line = f[12];
            if (p.word.empty()) continue;
            p.id = g.nextId++;
            shape(p);
            g_plants.push_back(p);
        } else if (f[0] == "pressed" && f.size() >= 6) g_herbarium.push_back({f[1], f[2], f[3], f[4], std::atoi(f[5].c_str())});
    }
}

void turn(bool on) {
    if (on && !g.on) g_lastTick = realSeconds();        // its time begins here, not when somebody next looks: two runs are the same
    g.on = on;
    sprites::layer = on ? draw : std::function<void(Cells&)>();
    if (on && TProgram::deskTop) readDesk();
    sprites::layout();
}

// ---------------------------------------------------------------- answers


std::string stateJson() {
    std::ostringstream o;
    if (g.on && TProgram::deskTop) readDesk();
    o << "{\"on\":" << (g.on ? "true" : "false") << ",\"days_alone\":" << g.alone / kDay << ",\"date\":" << json_quote(dateText()) << ",\"sky\":" << json_quote(sky())
      << ",\"speed\":" << g.speed << ",\"here\":" << (present() ? "true" : "false") << ",\"in_the_air\":" << g_air.size() << ",\"flood\":" << g_flood
      << ",\"crossed\":" << g.crossed << ",\"gone_home\":" << g.home << ",\"pressed\":" << g_herbarium.size() << ",\"creatures\":[";
    static const char* const names[] = {"bird", "bee", "snail", "deer"};
    for (size_t i = 0; i < g_creatures.size(); ++i) o << (i ? "," : "") << json_quote(names[g_creatures[i].what]);
    o << "],\"plants\":[";
    for (size_t i = 0; i < g_plants.size(); ++i) {
        const Plant& p = g_plants[i];
        int x = -1, y = -1, d;
        bool shows = foot(p.host, p.at, x, y, d);
        o << (i ? "," : "") << "{\"word\":" << json_quote(p.word) << ",\"kind\":" << json_quote(kKindNames[p.kind]) << ",\"from\":" << json_quote(p.from) << ",\"on\":" << json_quote(p.host.empty() ? "floor" : p.host)
          << ",\"row\":" << p.holeY << ",\"col\":" << p.holeX << ",\"at\":" << p.at << ",\"x\":" << x << ",\"y\":" << y << ",\"shows\":" << (shows ? "true" : "false") << ",\"grown\":" << std::lround(grown(p) * 100) / 100.0
          << ",\"flower\":" << (blooming(p) ? "true" : "false") << (p.parents.empty() ? "" : ",\"parents\":" + json_quote(p.parents)) << "}";
    }
    o << "],\"flying\":[";
    for (size_t i = 0; i < g_air.size(); ++i) {
        const Plant& p = g_air[i].plant;
        o << (i ? "," : "") << "{\"word\":" << json_quote(p.word) << ",\"from\":" << json_quote(p.from) << ",\"row\":" << p.holeY << ",\"col\":" << p.holeX << "}";
    }
    o << "]}";
    return o.str();
}

std::string harvest(bool open) {
    std::string pressed;
    std::ostringstream o;
    o << "HERBARIUM\n\n";
    if (g_herbarium.empty()) o << "Nothing has flowered yet.\n";
    for (auto& e : g_herbarium) {
        o << e.word << "\n";
        if (!e.parents.empty()) o << "  from " << e.parents << "\n";
        else o << "  from " << e.from << "\n";
        o << "  in flower " << e.date << "\n\n";
        pressed += std::string(pressed.empty() ? "" : ",") + "{\"word\":" + json_quote(e.word) + ",\"parents\":" + json_quote(e.parents) + ",\"from\":" + json_quote(e.from) + ",\"date\":" + json_quote(e.date) + "}";
    }
    std::string path = file("HERBARIUM.TXT");
    { std::ofstream f(path, std::ios::trunc); f << o.str(); if (!f) return "err cannot write " + path; }
    if (open && openText) openText(path, "HERBARIUM.TXT");
    return "{\"path\":" + json_quote(path) + ",\"pressed\":" + std::to_string(g_herbarium.size()) + ",\"flowers\":[" + pressed + "]}";
}

}  // namespace

// ---------------------------------------------------------------- public

void wake() {
    g_rng = (uint64_t)ww::dice() * 2654435761u + 1;
    g_real = g_lastTick = g_wokeAt = realSeconds();
    load();
    const char* e = std::getenv("WWDOS_WILD");
    if (e && *e) g.on = std::string(e) != "0";
    if (g_closedAt) g_catchUp = std::max(0.0, std::difftime(std::time(nullptr), g_closedAt) / 60);
    if (g.on) turn(true);
}

void personSeen() {
    g_lastPerson = realSeconds();
    if (!g.on) return;
    for (auto& c : g_creatures)
        if ((c.what == Creature::Bird || c.what == Creature::Deer) && c.doing != Creature::Leaving) leave(c);
}

void tick() {
    if (!g.on || !TProgram::deskTop) return;
    double t = realSeconds();
    double dt = t - g_lastTick;
    if (dt < kTickSeconds) return;
    g_lastTick = t; g_real = t;
    dt = std::min(dt, .25);
    readDesk();
    shake();
    if (g_catchUp > 0) {               // the windows need a moment to come back, before their text can be read
        if (t - g_wokeAt < 1.5) return;
        g.ahead -= g_catchUp;          // the calendar has already moved on; live through it from where it was
        pass(g_catchUp);
        g_catchUp = 0;
        save();
    }
    double minutes = dt / 60 * g.speed;
    g.now += minutes;
    g.ahead += minutes - dt / 60;
    bool alone = t - g_lastPerson > g.still;
    if (alone) g.alone += minutes;
    age(true);

    // Words in the air.
    for (size_t i = 0; i < g_air.size();) {
        Flight& f = g_air[i];
        f.t += dt;
        if (f.t < f.secs) { ++i; continue; }
        Plant p = f.plant;
        g_air.erase(g_air.begin() + i);
        if (roomAt(p.host, p.at, p.kind) || findRoom(p)) sow(p, g.now);
    }
    // A plant whose window has closed has nothing to stand on.
    for (size_t i = 0; i < g_plants.size();)
        if (t - g_wokeAt > 5 && !g_plants[i].host.empty() && !hostOf(g_plants[i].host)) {
            ++g.home;
            g_plants.erase(g_plants.begin() + i);
        } else ++i;

    if (alone) {
        int want = capacity() - (int)(g_plants.size() + g_air.size());
        if (want > 0 && (int)g_air.size() < kMaxInAir && chance(std::min(3.0, .25 + want * .12), dt)) loosenAny(false, g.now);
        auto count = [](Creature::What k) { int n = 0; for (auto& c : g_creatures) n += c.what == k; return n; };
        if (g.alone > 6 && count(Creature::Bird) < 4 && chance(std::min(.35, .02 + g.speed / 9000), dt)) visit(Creature::Bird);
        if (!winter() && count(Creature::Bee) < 3 && chance(std::min(.3, .015 + g.speed / 9000), dt)) visit(Creature::Bee);
        if (g.alone > 60 && !winter() && count(Creature::Snail) < 1 && chance(.01, dt)) visit(Creature::Snail);
        if (g.alone > 5 * kDay && count(Creature::Deer) < 1 && chance(.02, dt)) visit(Creature::Deer);
    }
    moveCreatures(dt);
    weather(dt);
    if (t - g_lastSave > 60) { g_lastSave = t; save(); }
}

void close() { if (g.on || g_closedAt) save(); }

bool handleCommand(unsigned short cmd) {
    if (cmd != cmWild) return false;
    turn(!g.on);
    save();
    return true;
}


std::string command(const std::string& name, const KV& kv) {
    auto has = [&](const char* k) { return kv.find(k) != kv.end(); };
    auto str = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    auto num = [&](const char* k, double d) { auto it = kv.find(k); return it == kv.end() ? d : std::atof(it->second.c_str()); };
    if (name == "wild_state") return stateJson();
    if (name == "wild") {
        if (has("seed")) g_rng = (uint64_t)num("seed", 1) * 0x9E3779B97F4A7C15ull | 1;
        if (has("speed")) g.speed = std::max(0.0, std::min(1e6, num("speed", 1)));
        if (has("still")) g.still = std::max(0.0, num("still", 60));
        if (has("sky")) {
            std::string s = str("sky");
            if (s != "auto" && s != "clear" && s != "rain" && s != "snow" && s != "wind") return "err sky is auto, clear, rain, snow or wind";
            g.sky = s;
        }
        if (has("on")) { turn(num("on", 1) != 0); if (g.on) sprites::layout(); }
        if (has("skip")) {
            if (!g.on) return "err the wild is off (on=1)";
            double m = std::max(0.0, std::min(36500.0, num("skip", 0))) * kDay;
            readDesk();
            pass(m);
            sprites::layout();
        }
        if (has("date")) {
            int y, m, d;
            if (std::sscanf(str("date").c_str(), "%d-%d-%d", &y, &m, &d) != 3) return "err date is YYYY-MM-DD";
            std::tm tm{};
            tm.tm_year = y - 1900; tm.tm_mon = m - 1; tm.tm_mday = d; tm.tm_hour = 12;
            tm.tm_isdst = -1;
            g.ahead = g.base = std::difftime(std::mktime(&tm), ww::wallTime()) / 60;
            if (g.on) { readDesk(); lay(); sprites::layout(); }
        }
        save();
        return stateJson();
    }
    if (!g.on) return "err the wild is off (wild on=1)";
    readDesk();
    if (name == "wild_harvest") return harvest(str("open") != "0");
    if (name == "wild_clear") {
        g_plants.clear(); g_air.clear(); g_motes.clear(); g_creatures.clear(); g_snow.clear(); g_floorSnow.clear(); g_herbarium.clear();
        g_flood = g_catchUp = 0; g.alone = g.now = 0; g.ahead = g.base; g.crossed = g.home = 0;
        sprites::layout();
        save();
        return stateJson();
    }
    if (name == "wild_visit") {
        static const char* const names[] = {"bird", "bee", "snail", "deer"};
        for (int k = 0; k < 4; ++k)
            if (str("who") == names[k]) return visit((Creature::What)k) ? stateJson() : "err nowhere for a " + str("who") + " to go (a bee needs two flowers)";
        return "err who is bird, bee, snail or deer";
    }
    std::string from;
    auto keyOf = [&](const std::string& id) { TWindow* w = sprites::findWindow ? sprites::findWindow(id) : nullptr; for (auto& h : g_hosts) if (h.win == w) return h.key; return std::string(); };
    if (has("id") && (from = keyOf(str("id"))).empty()) return "err no window " + str("id");
    if (name == "wild_home") {
        auto fits = [&](const Plant& p) {
            return (from.empty() || p.from == from) && (!has("word") || p.word == str("word")) && (!has("row") || p.holeY == (int)num("row", 0)) && (!has("col") || p.holeX == (int)num("col", 0));
        };
        int n = 0;
        for (size_t i = 0; i < g_plants.size();) if (fits(g_plants[i])) { mark("home", g_plants[i]); g_plants.erase(g_plants.begin() + i); ++n; } else ++i;
        for (size_t i = 0; i < g_air.size();) if (fits(g_air[i].plant)) { g_air.erase(g_air.begin() + i); ++n; } else ++i;
        g.home += n;
        sprites::layout();
        return n ? stateJson() : "err no such word is out";
    }
    if (name == "wild_cross") {
        const Plant *a = nullptr, *b = nullptr;
        for (auto& p : g_plants) {
            if (!a && p.word == str("word")) a = &p;
            else if (!b && p.word == str("with")) b = &p;
        }
        if (!a || !b) return "err " + str(a ? "with" : "word") + " is not out: wild_loose lets a word go, wild_state lists those that grow";
        const Plant one = *a, other = *b;             // a new plant may move the list
        if (!cross(one, other, g.now, num("now", 0) != 0)) return "err they make no new word here, or there is no room to grow";
        sprites::layout();
        return stateJson();
    }
    if (name == "wild_loose") {
        std::string to;
        bool placed = has("to");
        if (placed && str("to") != "floor" && (to = keyOf(str("to"))).empty()) return "err no window " + str("to");
        std::vector<Found> words;
        for (auto& h : g_hosts) if (from.empty() || h.key == from) wordsIn(h, words);
        std::vector<Found> fit;
        for (auto& f : words)
            if ((!has("word") || f.word == str("word")) && (!has("row") || f.hy == (int)num("row", 0)) && (!has("col") || f.hx == (int)num("col", 0))) fit.push_back(f);
        if (fit.empty()) return "err no such word in view";
        const Found& f = fit[has("word") ? 0 : pick((int)fit.size())];
        Kind k = kindFor(f.word);
        for (int i = 0; i < kKinds; ++i) if (str("as") == kKindNames[i]) k = (Kind)i;
        if (!loosen(f, k, placed ? &to : nullptr, (int)num("at", 0) + (placed && to.empty() ? api_pan_x() : 0), num("now", 0) != 0, g.now)) return "err no room to grow";
        return stateJson();
    }
    return "err unknown wild command";
}

}  // namespace wild
