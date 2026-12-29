// The Generative Lab's rules: a grid of cells, and what each rule does to it at every tick.
#include "core/json_utils.h"
#include "py_random.h"
#include "studio_drawing.h"

#include <cerrno>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>

namespace {

using ww::PyRandom;
using Text = std::vector<std::u32string>;

struct Cell {
    int state {0}, age {0};     // state 0: nobody lives there. Its age stays when it dies, for the pulse
    char32_t value {U' '};
    bool alive() const { return state > 0; }
};

struct Grid {
    Grid(int w, int h) : w(w), h(h), cells(w * h), locked(w * h, 0) {}
    int w, h;
    std::vector<Cell> cells;
    std::vector<char> locked;   // stamped: the rules leave it alone
    bool inside(int x, int y) const { return x >= 0 && x < w && y >= 0 && y < h; }
    Cell& at(int x, int y) { return cells[y * w + x]; }
    const Cell& at(int x, int y) const { return cells[y * w + x]; }
    bool lockedAt(int x, int y) const { return locked[y * w + x] && at(x, y).alive(); }
    void born(int x, int y, char32_t value) {
        Cell& c = at(x, y);
        if (!c.state) c.age = 0;
        c.state = 1;
        c.value = value;
    }
    void die(int x, int y) { at(x, y).state = 0; at(x, y).value = U' '; }
    int around(int x, int y) const {                    // of the eight, over the edges
        int n = 0;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) if (dx || dy) n += at((x + dx + w) % w, (y + dy + h) % h).alive();
        return n;
    }
    int beside(int x, int y) const {                    // of the four, not over the edges
        int n = 0;
        for (const auto& d : {std::pair<int, int>(0, -1), {0, 1}, {-1, 0}, {1, 0}}) n += inside(x + d.first, y + d.second) && at(x + d.first, y + d.second).alive();
        return n;
    }
    int count() const { int n = 0; for (const Cell& c : cells) n += c.alive(); return n; }
};

char32_t digit(int n) { return U'0' + n % 2; }
bool blank(char32_t c) { return c == U' ' || (c >= 9 && c <= 13) || c == 0xA0 || c == 0x3000; }

// ── Presets ─────────────────────────────────────────────────────────────────

// One word of a rule or a seeder: a number, whole or not, a list of numbers, or a word.
struct Param {
    enum Kind { Whole, Real, List, Word } kind;
    double number;
    std::vector<int> list;
    std::string word;
    Param(int n) : kind(Whole), number(n) {}
    Param(double n) : kind(Real), number(n) {}
    Param(std::vector<int> l) : kind(List), number(0), list(std::move(l)) {}
    Param(const char* w) : kind(Word), number(0), word(w) {}
    Param(const std::string& w) : kind(Word), number(0), word(w) {}
};
struct Named {                                          // a rule or a seeder with its words, in their order
    std::string name;
    std::vector<std::pair<std::string, Param>> params;
    const Param* find(const char* key) const {
        for (const auto& p : params) if (p.first == key) return &p.second;
        return nullptr;
    }
    double number(const char* key, double otherwise) const { const Param* p = find(key); return p ? p->number : otherwise; }
    int whole(const char* key, int otherwise) const { return (int)number(key, otherwise); }
    std::string word(const char* key, const char* otherwise) const { const Param* p = find(key); return p ? p->word : otherwise; }
    std::vector<int> list(const char* key) const { const Param* p = find(key); return p ? p->list : std::vector<int>(); }
};
struct Preset {
    std::string key, name, look;                        // look: how a grid is drawn
    Named seeder;
    std::vector<Named> rules;
    int tickMs;
};
using L = std::vector<int>;

const std::vector<Preset>& presets() {
    static const std::vector<Preset> all = {
        {"game-of-life", "Game of Life", "binary", {"seed_random", {{"density", 0.3}}},
         {{"grow_life", {{"born", L {3}}, {"survive", L {2, 3}}}}}, 100},
        {"corners-bleed", "Corners Bleed", "block", {"seed_clusters", {{"n", 3}, {"radius_min", 2}, {"radius_max", 5}}},
         {{"grow_diffuse", {{"rate", 0.1}}}, {"symmetry", {{"axis", "rotate4"}}}}, 90},
        {"eno-bloom", "Eno Bloom", "binary", {"seed_points", {{"method", "golden_ratio"}, {"count", 5}}},
         {{"grow_flood", {{"p", 0.35}, {"bias", "none"}}}, {"die_age", {{"max_age", 12}}}}, 120},
        {"coral-reef", "Coral Reef", "contour", {"seed_edge", {{"edge", "bottom"}, {"density", 0.15}}},
         {{"branch", {{"p", 0.3}, {"angle_range", 60}}}, {"die_isolate", {{"min_neighbours", 1}}}}, 80},
        {"mycelium", "Mycelium", "binary", {"seed_clusters", {{"n", 3}, {"radius_min", 1}, {"radius_max", 3}}},
         {{"grow_flood", {{"p", 0.25}, {"bias", "none"}}}, {"branch", {{"p", 0.15}, {"angle_range", 120}}},
          {"die_overcrowd", {{"max_neighbours", 5}}}}, 60},
        {"crystal", "Crystal", "binary", {"seed_points", {{"method", "centre"}, {"count", 1}}},
         {{"grow_life", {{"born", L {1, 3, 5}}, {"survive", L {0, 2, 4, 6}}}}, {"symmetry", {{"axis", "rotate4"}}}}, 80},
        {"tidal", "Tidal", "block", {"seed_edge", {{"edge", "left"}, {"density", 0.8}}},
         {{"drift", {{"dx", 1}, {"dy", 0}}}, {"grow_diffuse", {{"rate", 0.1}}}, {"die_age", {{"max_age", 30}}}}, 100},
        {"erosion", "Erosion", "contour", {"seed_random", {{"density", 0.6}}},
         {{"die_isolate", {{"min_neighbours", 2}}}, {"erode", {{"p", 0.05}}}, {"smooth", {{"rounds", 1}}}}, 150},
        {"aurora", "Aurora", "glyph", {"seed_edge", {{"edge", "top"}, {"density", 0.4}}},
         {{"gravity", {{"direction", "down"}, {"strength", 0.6}}}, {"grow_diffuse", {{"rate", 0.15}}}, {"die_age", {{"max_age", 20}}},
          {"erode", {{"p", 0.03}}}}, 90},
        {"spiral-life", "Spiral Life", "contour", {"seed_spiral", {{"arms", 3}, {"spacing", 4.0}, {"points", 50}}},
         {{"grow_life", {{"born", L {2, 3}}, {"survive", L {2, 3, 4}}}}, {"symmetry", {{"axis", "rotate4"}}}}, 100}};
    return all;
}

// New rules for every seed.
Preset randomPreset(PyRandom& dice) {
    using Words = std::vector<std::string>;
    const auto real = [&](double a, double b) { return Param(dice.uniform(a, b)); };
    const auto whole = [&](int a, int b) { return Param(dice.randint(a, b)); };
    const auto word = [&](const Words& of) { return Param(dice.choice(of)); };
    const auto some = [&](int from, int to, int most) {
        L all;
        for (int i = from; i <= to; ++i) all.push_back(i);
        const int k = dice.randint(1, most);
        L out = dice.sample(all, k);
        std::sort(out.begin(), out.end());
        return Param(out);
    };
    Preset p;
    p.look = dice.choice(Words {"binary", "binary", "contour", "block", "glyph"});
    Named& s = p.seeder;                                // braces are worked out from left to right, so the dice fall in order
    s.name = dice.choice(Words {"seed_random", "seed_points", "seed_edge", "seed_spiral", "seed_clusters"});
    if (s.name == "seed_random") s.params = {{"density", real(0.1, 0.5)}};
    else if (s.name == "seed_points") s.params = {{"method", word({"centre", "golden_ratio"})}, {"count", whole(1, 8)}};
    else if (s.name == "seed_edge") s.params = {{"edge", word({"top", "bottom", "left", "right"})}, {"density", real(0.2, 0.8)}};
    else if (s.name == "seed_spiral") s.params = {{"arms", whole(1, 5)}, {"spacing", real(2, 6)}, {"points", whole(20, 80)}};
    else s.params = {{"n", whole(2, 6)}, {"radius_min", 1}, {"radius_max", whole(3, 7)}};

    const int many = dice.randint(2, 5);
    for (const std::string& name : dice.sample(Words {"grow_life", "grow_brian", "grow_flood", "grow_diffuse", "die_isolate", "die_overcrowd",
                                                     "die_age", "drift", "pulse", "flip_threshold", "symmetry", "gravity", "branch", "erode",
                                                     "smooth"}, many)) {
        Named r {name, {}};
        if (name == "grow_life") r.params = {{"born", some(1, 6, 3)}, {"survive", some(0, 7, 4)}};
        else if (name == "grow_flood") r.params = {{"p", real(0.15, 0.5)}, {"bias", word({"none", "up", "down", "left", "right"})}};
        else if (name == "grow_diffuse") r.params = {{"rate", real(0.05, 0.3)}};
        else if (name == "die_isolate") r.params = {{"min_neighbours", whole(1, 3)}};
        else if (name == "die_overcrowd") r.params = {{"max_neighbours", whole(4, 7)}};
        else if (name == "die_age") r.params = {{"max_age", whole(5, 30)}};
        else if (name == "drift") r.params = {{"dx", whole(-1, 1)}, {"dy", whole(-1, 1)}};
        else if (name == "pulse") {
            const Param period = whole(4, 16);
            L states(dice.randint(2, 4), 1);
            states.push_back(0);
            r.params = {{"period", period}, {"states", states}};
        }
        else if (name == "flip_threshold") r.params = {{"n", whole(2, 5)}};
        else if (name == "symmetry") r.params = {{"axis", word({"x", "y", "xy", "rotate4"})}};
        else if (name == "gravity") r.params = {{"direction", word({"up", "down", "left", "right"})}, {"strength", real(0.3, 1.0)}};
        else if (name == "branch") r.params = {{"p", real(0.1, 0.4)}, {"angle_range", whole(30, 120)}};
        else if (name == "erode") r.params = {{"p", real(0.02, 0.1)}};
        else if (name == "smooth") r.params = {{"rounds", whole(1, 2)}};
        p.rules.push_back(r);
    }
    p.rules.push_back({"mutate_rules", {{"rate", 0.05}}});      // the rules themselves drift a little
    p.name = "Random #" + std::to_string(dice.randint(1000, 9999));
    p.tickMs = dice.randint(50, 200);
    return p;
}

// ── Seeders ─────────────────────────────────────────────────────────────────

void sow(Grid& g, const Named& how, PyRandom& dice) {
    if (how.name == "seed_random") {
        const double density = how.number("density", 0.3);
        for (int y = 0; y < g.h; ++y) for (int x = 0; x < g.w; ++x) if (dice.random() < density) g.born(x, y, digit(x + y));
    } else if (how.name == "seed_points") {
        const int count = how.whole("count", 1);
        const double phi = (1 + std::sqrt(5.0)) / 2;
        if (how.word("method", "centre") == "centre") g.born(g.w / 2, g.h / 2, U'1');
        else for (int i = 0; i < count; ++i)
            g.born((int)std::fmod(i * phi * g.w / count, g.w), (int)std::fmod(i * phi * g.h / count, g.h), digit(i));
    } else if (how.name == "seed_edge") {
        const std::string edge = how.word("edge", "bottom");
        const double density = how.number("density", 0.5);
        const bool flat = edge == "bottom" || edge == "top";
        for (int i = 0; i < (flat ? g.w : g.h); ++i)
            if (dice.random() < density)
                g.born(flat ? i : edge == "left" ? 0 : g.w - 1, !flat ? i : edge == "top" ? 0 : g.h - 1, digit(i));
    } else if (how.name == "seed_spiral") {
        const int arms = how.whole("arms", 2), points = how.whole("points", 40);
        const double spacing = how.number("spacing", 3.0);
        for (int arm = 0; arm < arms; ++arm)
            for (int i = 0; i < points; ++i) {
                const double angle = 6.283185307179586 / arms * arm + i * 0.3, r = spacing * i * 0.15;
                const int x = (int)(g.w / 2 + r * std::cos(angle)), y = (int)(g.h / 2 + r * std::sin(angle));
                if (g.inside(x, y)) g.born(x, y, digit(i));
            }
    } else {
        const int least = how.whole("radius_min", 2), most = how.whole("radius_max", 5);
        for (int n = how.whole("n", 3); n > 0; --n) {
            const int cx = dice.randint(most, g.w - most - 1), cy = dice.randint(most, g.h - most - 1), r = dice.randint(least, most);
            for (int y = cy - r; y <= cy + r; ++y)
                for (int x = cx - r; x <= cx + r; ++x)
                    if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r && g.inside(x, y)) g.born(x, y, digit(x + y));
        }
    }
}

// ── Rules ───────────────────────────────────────────────────────────────────

const int kSides[8][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}, {-1, -1}, {-1, 1}, {1, -1}, {1, 1}};       // the first four are straight

// A cell that is born takes the character of one of its neighbours.
char32_t inherit(const Grid& g, int x, int y, PyRandom& dice) {
    char32_t seen[8];
    int n = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const Cell& c = g.at((x + dx + g.w) % g.w, (y + dy + g.h) % g.h);
            if ((dx || dy) && c.alive() && !blank(c.value)) seen[n++] = c.value;
        }
    return n ? seen[dice.below(n)] : digit(x + y);
}

template <class F> void each(const Grid& g, F f) { for (int y = 0; y < g.h; ++y) for (int x = 0; x < g.w; ++x) f(x, y); }

void mirror(const Grid& g, Grid& to, const std::string& axis) {
    if (axis == "x" || axis == "xy")
        for (int y = 0; y < g.h; ++y)
            for (int x = 0; x < g.w / 2; ++x) {
                const int over = g.w - 1 - x;
                if (g.at(x, y).alive() && !to.at(over, y).alive()) to.at(over, y) = g.at(x, y);
                else if (g.at(over, y).alive() && !to.at(x, y).alive()) to.at(x, y) = g.at(over, y);
            }
    if (axis == "y" || axis == "xy")
        for (int y = 0; y < g.h / 2; ++y)
            for (int x = 0; x < g.w; ++x) {
                Cell &a = to.at(x, y), &b = to.at(x, g.h - 1 - y);
                if (a.alive() && !b.alive()) b = a;
                else if (b.alive() && !a.alive()) a = b;
            }
    if (axis == "rotate4")
        for (int y = 0; y < g.h / 2; ++y)
            for (int x = 0; x < g.w / 2; ++x) {
                if (!to.at(x, y).alive()) continue;
                const int turned[3][2] = {{g.w - 1 - y, x}, {g.w - 1 - x, g.h - 1 - y}, {y, g.h - 1 - x}};
                for (const auto& p : turned) if (g.inside(p[0], p[1]) && !to.at(p[0], p[1]).alive()) to.at(p[0], p[1]) = to.at(x, y);
            }
}

// What the rule makes of g. A rule reads the old grid and writes the new one.
Grid apply(const Named& rule, const Grid& g, PyRandom& dice) {
    const std::string& name = rule.name;
    Grid to = g;
    if (name == "grow_life") {
        const L born = rule.list("born"), survive = rule.list("survive");
        const auto has = [](const L& l, int n) { return std::find(l.begin(), l.end(), n) != l.end(); };
        each(g, [&](int x, int y) {
            const int n = g.around(x, y);
            if (g.at(x, y).alive()) { if (!has(survive, n)) to.die(x, y); }
            else if (has(born, n)) to.born(x, y, inherit(g, x, y, dice));
        });
    } else if (name == "grow_brian") {                  // alive, then dying, then gone
        each(g, [&](int x, int y) {
            const int state = g.at(x, y).state;
            if (state == 0) { if (g.around(x, y) == 2) to.born(x, y, inherit(g, x, y, dice)); }
            else if (state == 1) { to.at(x, y).state = 2; to.at(x, y).value = U'0'; }
            else to.die(x, y);
        });
    } else if (name == "grow_flood") {
        const double p = rule.number("p", 0.3);
        const std::string bias = rule.word("bias", "none");
        const int bx = bias == "left" ? -1 : bias == "right", by = bias == "up" ? -1 : bias == "down";
        each(g, [&](int x, int y) {
            if (!g.at(x, y).alive()) return;
            for (int i = 0; i < 4; ++i) {
                const int dx = kSides[i][0], dy = kSides[i][1], nx = x + dx, ny = y + dy;
                const int with = dx * bx + dy * by;
                const double chance = with > 0 ? std::min(1.0, p * 1.8) : with < 0 ? p * 0.3 : p;
                if (g.inside(nx, ny) && !g.at(nx, ny).alive() && dice.random() < chance) to.born(nx, ny, inherit(g, nx, ny, dice));
            }
        });
    } else if (name == "grow_diffuse") {
        const double rate = rule.number("rate", 0.1);
        each(g, [&](int x, int y) {
            if (!g.at(x, y).alive() || dice.random() >= rate) return;
            const int* d = kSides[dice.below(8)];
            const int nx = x + d[0], ny = y + d[1];
            if (g.inside(nx, ny) && !to.at(nx, ny).alive()) to.born(nx, ny, inherit(g, nx, ny, dice));
        });
    } else if (name == "die_isolate" || name == "die_overcrowd") {
        const int least = name == "die_isolate" ? rule.whole("min_neighbours", 1) : 0;
        const int most = name == "die_overcrowd" ? rule.whole("max_neighbours", 6) : 8;
        each(g, [&](int x, int y) {
            const int n = g.at(x, y).alive() ? g.around(x, y) : least;
            if (g.at(x, y).alive() && (n < least || n > most)) to.die(x, y);
        });
    } else if (name == "die_age") {
        const int most = rule.whole("max_age", 10);
        each(g, [&](int x, int y) { if (g.at(x, y).alive() && g.at(x, y).age >= most) to.die(x, y); });
    } else if (name == "drift") {
        const int dx = rule.whole("dx", 0), dy = rule.whole("dy", 0);
        if (!dx && !dy) return to;
        std::fill(to.cells.begin(), to.cells.end(), Cell());
        each(g, [&](int x, int y) { if (g.at(x, y).alive()) to.at(((x + dx) % g.w + g.w) % g.w, ((y + dy) % g.h + g.h) % g.h) = g.at(x, y); });
    } else if (name == "pulse") {
        const int period = std::max(1, rule.whole("period", 8));
        const L states = rule.list("states");
        for (Cell& c : to.cells) {
            if (!c.alive() && c.age <= 0) continue;
            c.state = states[std::min((size_t)(c.age % period * (int)states.size() / period), states.size() - 1)];
            c.value = c.state ? U'0' + c.state : U' ';
        }
    } else if (name == "flip_threshold") {
        const int n = rule.whole("n", 3);
        each(g, [&](int x, int y) {
            if (g.around(x, y) != n) return;
            if (to.at(x, y).alive()) return to.die(x, y);
            to.at(x, y).state = 1;                      // it keeps the age it had
            to.at(x, y).value = inherit(g, x, y, dice);
        });
    } else if (name == "symmetry") {
        mirror(g, to, rule.word("axis", "x"));
    } else if (name == "gravity") {
        if (dice.random() > rule.number("strength", 1.0)) return to;
        const std::string way = rule.word("direction", "down");
        const int dx = way == "left" ? -1 : way == "right", dy = way == "up" ? -1 : way == "down";
        std::fill(to.cells.begin(), to.cells.end(), Cell());
        for (int j = 0; j < g.h; ++j)
            for (int i = 0; i < g.w; ++i) {             // from the side they fall to
                const int x = dx > 0 ? g.w - 1 - i : i, y = dy > 0 ? g.h - 1 - j : j;
                if (!g.at(x, y).alive()) continue;
                const bool falls = g.inside(x + dx, y + dy) && !to.at(x + dx, y + dy).alive();
                (falls ? to.at(x + dx, y + dy) : to.at(x, y)) = g.at(x, y);
            }
    } else if (name == "branch") {
        const double p = rule.number("p", 0.3);
        each(g, [&](int x, int y) {
            if (!g.at(x, y).alive() || g.beside(x, y) > 2 || dice.random() > p) return;        // only from a tip
            for (int n = dice.randint(1, 2); n > 0; --n) {
                dice.random();                          // an angle that was never used; the seeds count on it
                const int dx = dice.below(3) - 1;
                int dy = dice.below(3) - 1;
                if (!dx && !dy) dy = -1;
                if (g.inside(x + dx, y + dy) && !to.at(x + dx, y + dy).alive()) to.born(x + dx, y + dy, inherit(g, x + dx, y + dy, dice));
            }
        });
    } else if (name == "erode") {
        const double p = rule.number("p", 0.05);
        each(g, [&](int x, int y) { if (g.at(x, y).alive() && g.around(x, y) < 8 && dice.random() < p) to.die(x, y); });
    } else if (name == "smooth") {
        for (int round = rule.whole("rounds", 1); round > 0; --round) {
            const Grid before = to;
            each(g, [&](int x, int y) {
                const int n = before.around(x, y);
                if (n >= 5) to.born(x, y, inherit(before, x, y, dice));
                else if (n <= 2) to.die(x, y);
            });
        }
    }
    return to;
}

// ── Looks ───────────────────────────────────────────────────────────────────

Text binary(const Grid& g) {                            // a table of numbers; stamped art lies on it as it is
    Text out(g.h * 2 + 1, std::u32string(g.w * 2 + 1, U' '));
    each(g, [&](int gx, int gy) {
        if (!g.at(gx, gy).alive() || g.lockedAt(gx, gy)) return;
        const int x = gx * 2, y = gy * 2;
        out[y + 1][x + 1] = g.at(gx, gy).value;
        for (int side : {0, 2}) {
            out[y + 1][x + side] = U'│';
            out[y + side][x + 1] = U'─';
            for (int end : {0, 2}) out[y + end][x + side] = U'┼';
        }
    });
    each(g, [&](int x, int y) { if (g.lockedAt(x, y)) out[y * 2 + 1][x * 2 + 1] = g.at(x, y).value; });
    return out;
}

Text look(const Grid& g, const std::string& how) {
    if (how == "binary") return binary(g);
    static const char32_t kLines[] = U" ╮╭─╰╮│╯╯│╭╰─╭╮ ", kShades[] = U" ░▒▓█", kYoung[] = U"·∙•◦○◎", kOld[] = U"●◉◈◆■□";
    const int less = how == "contour";                  // its lines run between the cells
    Text out(g.h - less, std::u32string(g.w - less, U' '));
    for (int y = 0; y < g.h - less; ++y)
        for (int x = 0; x < g.w - less; ++x) {
            const Cell& c = g.at(x, y);
            char32_t& to = out[y][x];
            if (g.lockedAt(x, y)) to = c.value;
            else if (how == "contour") to = kLines[c.alive() * 8 + g.at(x + 1, y).alive() * 4 + g.at(x + 1, y + 1).alive() * 2 + g.at(x, y + 1).alive()];
            else if (!c.alive()) continue;
            else if (how == "block") to = kShades[std::min(4, g.around(x, y) / 2 + 1)];
            else if (how == "glyph") to = c.age < 6 ? kYoung[c.age] : kOld[std::min(c.age - 6, 5)];
            else to = c.value == U' ' ? U'.' : c.value;
        }
    return out;
}

// ── Stamps ──────────────────────────────────────────────────────────────────

std::u32string decode(const std::string& s) {           // a byte that is no UTF-8 is a question mark
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = s[i];
        const int more = c < 0x80 ? 0 : c >> 5 == 6 ? 1 : c >> 4 == 14 ? 2 : c >> 3 == 30 ? 3 : -1;
        char32_t code = more <= 0 ? c : c & (0x3F >> more);
        bool whole = more >= 0 && i + more < s.size();
        for (int k = 1; whole && k <= more; ++k) {
            whole = ((unsigned char)s[i + k] & 0xC0) == 0x80;
            code = code << 6 | (s[i + k] & 0x3F);
        }
        out += whole ? code : U'?';
        i += whole ? more + 1 : 1;
    }
    return out;
}

// Lines that start with # are about the drawing. One too large for the grid is thinned: every second or third row and column.
bool stamp(Grid& g, const std::string& path, int left, int top, bool locked) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    const std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    Text rows(1);
    for (char32_t c : decode(all)) if (c == U'\n') rows.emplace_back(); else if (c != U'\r') rows.back() += c;
    const auto comment = [](const std::u32string& row) {
        for (char32_t c : row) if (!blank(c)) return c == U'#';
        return false;
    };
    rows.erase(std::remove_if(rows.begin(), rows.end(), comment), rows.end());
    size_t wide = 0;
    for (const auto& row : rows) wide = std::max(wide, row.size());
    const int roomX = g.w - std::max(left, 0), roomY = g.h - std::max(top, 0);
    if (roomX <= 0 || roomY <= 0) return true;
    const size_t byX = std::max<size_t>(1, (wide + roomX - 1) / roomX), byY = std::max<size_t>(1, (rows.size() + roomY - 1) / roomY);
    for (size_t j = 0; j < rows.size(); j += byY)
        for (size_t i = 0; i < rows[j].size(); i += byX) {
            const int x = left + (int)(i / byX), y = top + (int)(j / byY);
            if (rows[j][i] == U' ' || !g.inside(x, y)) continue;
            g.at(x, y) = Cell {1, 0, rows[j][i]};
            if (locked) g.locked[y * g.w + x] = 1;
        }
    return true;
}

// ── The drawing ─────────────────────────────────────────────────────────────

class GrowthDrawing : public ww::Drawing {
public:
    explicit GrowthDrawing(const ww::GrowthPlan& given) : plan(given), dice(given.seed), grid(1, 1) {
        if (plan.preset == "random") {
            PyRandom rules(plan.seed);
            preset = randomPreset(rules);
        } else {
            preset = presets()[0];
            for (const Preset& p : presets()) if (p.key == plan.preset) preset = p;
        }
        if (plan.canvas) preset.look = "raw";
        rules = preset.rules;
        waitMs = preset.tickMs;
        const int by = preset.look == "binary" ? 2 : 1;
        grid = Grid(std::max(2, plan.width / by), std::max(2, plan.height / by));
        const bool onArt = plan.canvas && !plan.stamps.empty();
        if (onArt) plan.stamps.resize(1);
        else sow(grid, preset.seeder, dice);
        for (const GenStamp& s : plan.stamps)
            if (!(onArt ? stamp(grid, s.path, 0, 0, false) : stamp(grid, s.path, s.x, s.y, s.locked)))
                error = s.path + ": " + std::strerror(errno);
    }

    bool next() override {
        if (!error.empty() || done || tick >= plan.maxTicks) {
            if (error.empty()) keep();
            return false;
        }
        step();
        lines.clear();
        for (const auto& row : look(grid, preset.look)) {
            std::string s;
            for (char32_t c : row) utf8_append(s, c);
            lines.push_back(s);
        }
        const int alive = grid.count();
        char how[96];
        snprintf(how, sizeof how, "%s  tick:%d  cells:%d  coverage:%.0f%%", done ? "DONE" : "RUNNING", tick, alive, covered(alive) * 100);
        status = preset.name + "|seed:" + std::to_string(plan.seed) + "|" + how;
        return true;
    }

private:
    double covered(int alive) const { return (double)alive / (grid.w * grid.h); }

    void step() {
        ++tick;
        const Grid before = grid;
        for (const Named& rule : rules) if (rule.name != "mutate_rules") grid = apply(rule, grid, dice);
        for (size_t i = 0; i < before.cells.size(); ++i) if (before.locked[i]) grid.cells[i] = before.cells[i];
        if (tick % 50 == 0) for (const Named& rule : rules) if (rule.name == "mutate_rules") { mutate(rule.number("rate", 0.02)); break; }
        for (Cell& c : grid.cells) if (c.alive()) ++c.age;
        done = (tick > 10 && !grid.count()) || tick > 2000;
    }

    void mutate(double rate) {                          // a number of one of the rules, a little up or down
        if (dice.random() > rate) return;
        Named& rule = rules[dice.below((int)rules.size())];
        if (rule.name == "mutate_rules") return;
        std::vector<Param*> numbers;
        for (auto& p : rule.params) if (p.second.kind == Param::Whole || p.second.kind == Param::Real) numbers.push_back(&p.second);
        if (numbers.empty()) return;
        Param& p = *dice.choice(numbers);
        p.number = p.kind == Param::Real ? std::max(0.01, p.number + dice.gauss(0, p.number * 0.2)) : std::max(0.0, p.number + dice.randint(-1, 1));
    }

    static std::string yaml(const Named& n) {
        std::string s = n.name + ": {";
        for (size_t i = 0; i < n.params.size(); ++i) {
            const Param& p = n.params[i].second;
            s += (i ? ", " : "") + n.params[i].first + ": ";
            char number[32];
            snprintf(number, sizeof number, "%.17g", p.number);
            if (p.kind == Param::Word) s += p.word;
            else if (p.kind != Param::List) s += number;
            else for (size_t k = 0; k < p.list.size(); ++k) s += (k ? ", " : "[") + std::to_string(p.list[k]) + (k + 1 == p.list.size() ? "]" : "");
        }
        return s + "}\n";
    }

    void keep() {                                       // the seed and the rules, once, for whoever wants the picture again
        if (plan.snapshot.empty()) return;
        std::ofstream out(plan.snapshot);
        plan.snapshot.clear();
        out << "seed: " << plan.seed << "\nwidth: " << plan.width << "\nheight: " << plan.height << "\ntick: " << tick
            << "\ncanvas_mode: " << (plan.canvas ? "true" : "false") << "\npreset: '" << preset.name << "'\nsubstrate: " << preset.look
            << "\ntick_ms: " << preset.tickMs << "\nseeder:\n  " << yaml(preset.seeder) << "rules:\n";
        for (const Named& r : preset.rules) out << "- " << yaml(r);
        out << "rules_at_the_end:\n";
        for (const Named& r : rules) out << "- " << yaml(r);
        if (!plan.stamps.empty()) out << "stamps:\n";
        for (const GenStamp& s : plan.stamps)
            out << "- {path: " << json_quote(s.path) << ", x: " << s.x << ", y: " << s.y << ", locked: " << (s.locked ? "true" : "false") << "}\n";
        out << "output: |2\n";
        for (const auto& line : lines) out << "  " << line << "\n";
    }

    ww::GrowthPlan plan;
    Preset preset;
    PyRandom dice;
    Grid grid;
    std::vector<Named> rules;                           // the preset's, as they have drifted
    int tick {0};
    bool done {false};
};

} // namespace

std::unique_ptr<ww::Drawing> ww::growth(const GrowthPlan& plan) { return std::unique_ptr<Drawing>(new GrowthDrawing(plan)); }
