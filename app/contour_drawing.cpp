// Contour maps of made-up land in box-drawing lines, and the same land as grids of numbers.
#include "core/json_utils.h"
#include "py_random.h"
#include "studio_drawing.h"

#include <array>
#include <cmath>

namespace {

using ww::PyRandom;
using Rows = std::vector<std::u32string>;
using Heights = std::vector<std::vector<double>>;

const double kPi = 3.141592653589793, kTurn = 2 * kPi;
const char* const kNames[] = {"ARCHIPELAGO", "SADDLE PASS", "RIDGE VALLEY", "CALDERA", "LONE PEAK", "MEADOW", "TWIN PEAKS"};

enum Shape { Circle, Polygon, Ellipse, Square, Lopsided };
struct Place { double x, y, r, peak; };          // {a, b, c, d} is worked out from left to right, so the dice fall in order
struct Hill {
    double x, y, r, peak;
    Shape shape;
    double turn, aspect;                         // aspect: how far it is stretched along its own y
    int sides;
    double power;                                // of a square one: 2 is a circle, 6 nearly square
};

Hill hill(const Place& at, PyRandom& dice) {
    Hill h {at.x, at.y, at.r, at.peak, Circle, 0, 1, 4, 2};
    h.shape = (Shape)dice.weighted({3, 4, 3, 3, 2});
    h.turn = dice.uniform(0, kTurn);
    switch (h.shape) {
        case Polygon: h.sides = dice.randint(3, 8); h.aspect = dice.uniform(0.8, 1.2); break;
        case Ellipse: h.aspect = dice.uniform(1.5, 3.0); break;
        case Square: h.power = dice.uniform(3.0, 6.0); h.aspect = dice.uniform(0.7, 1.4); break;
        case Lopsided: h.aspect = dice.uniform(0.9, 1.5); break;
        case Circle: break;
    }
    return h;
}

// How far (squared) a point is from the top, by the hill's own shape. c and s are the cosine and sine of its turn.
double farFrom(double dx, double dy, const Hill& h, double c, double s) {
    double x = dx * c + dy * s;
    const double y = (-dx * s + dy * c) / h.aspect;
    if (h.shape == Polygon) {
        const double d = std::sqrt(x * x + y * y);
        if (d < 1e-9) return 0;
        const double sector = kTurn / h.sides;
        double a = std::fmod(std::atan2(y, x), sector);
        if (a < 0) a += sector;
        a -= sector * 0.5;
        const double to = d / (std::cos(kPi / h.sides) / std::max(std::cos(a), 1e-9));
        return to * to;
    }
    if (h.shape == Square) {
        const double ax = std::min(h.r > 0 ? std::fabs(x / h.r) : 0, 10.0), ay = std::min(h.r > 0 ? std::fabs(y / h.r) : 0, 10.0);
        return std::pow(std::pow(ax, h.power) + std::pow(ay, h.power), 2.0 / h.power) * h.r * h.r;
    }
    if (h.shape == Lopsided && x > 0) x *= 1.6;             // steeper on one side
    return x * x + y * y;
}

Heights heights(int w, int h, const std::vector<Hill>& hills) {
    Heights g(h, std::vector<double>(w, 0.0));
    for (const Hill& l : hills) {
        const double reach = 3.0 * l.r * l.aspect, wide = 2.0 * l.r * l.r, c = std::cos(l.turn), s = std::sin(l.turn);
        const int y0 = std::max(0, (int)(l.y - reach)), y1 = std::min(h, (int)(l.y + reach) + 1);
        const int x0 = std::max(0, (int)(l.x - reach)), x1 = std::min(w, (int)(l.x + reach) + 1);
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) g[y][x] += l.peak * std::exp(-farFrom(x - l.x, y - l.y, l, c, s) / wide);
    }
    double lo = g[0][0], hi = lo;
    for (const auto& row : g) for (double v : row) { lo = std::min(lo, v); hi = std::max(hi, v); }
    if (hi - lo < 1e-9) return g;
    const double by = 1.0 / (hi - lo);
    for (auto& row : g) for (double& v : row) v = (v - lo) * by;
    return g;
}

Rows blank(int w, int h) { return Rows(std::max(1, h - 1), std::u32string(std::max(1, w - 1), U' ')); }

// One line round the land at each level; where two meet, the higher is on top.
Rows contours(const Heights& g, int levels) {
    static const char32_t kLines[] = U" ╮╭─╰╮│╯╯│╭╰─╭╮ ";
    const int h = (int)g.size(), w = (int)g[0].size();
    Rows out = blank(w, h);
    for (int level = 1; level <= levels; ++level) {
        const double at = (double)level / (levels + 1);
        for (int y = 0; y < h - 1; ++y)
            for (int x = 0; x < w - 1; ++x) {
                const int i = (g[y][x] >= at) * 8 + (g[y][x + 1] >= at) * 4 + (g[y + 1][x + 1] >= at) * 2 + (g[y + 1][x] >= at);
                if (kLines[i] != U' ') out[y][x] = kLines[i];
            }
    }
    return out;
}

// ── The lands ───────────────────────────────────────────────────────────────

std::vector<Hill> land(int terrain, double w, double h, PyRandom& dice) {
    std::vector<Hill> hills;
    const double m = std::min(w, h), cx = w * 0.5, cy = h * 0.5;
    const auto in = [&](double a, double b) { return dice.uniform(a, b); };
    const auto add = [&](const Place& at) { hills.push_back(hill(at, dice)); };
    const auto spread = [&](int least, int most, double edge, double rLeast, double rMost, double pLeast, double pMost) {
        for (int n = dice.randint(least, most); n > 0; --n)
            add(Place {in(w * edge, w * (1 - edge)), in(h * edge, h * (1 - edge)), in(m * rLeast, m * rMost), in(pLeast, pMost)});
    };
    const auto round = [&](int least, int most, double near, double far, double rMost, double pLeast, double pMost, double x, double y) {
        for (int n = dice.randint(least, most); n > 0; --n) {
            const double a = in(0, kTurn), d = in(near, far);
            add(Place {x + std::cos(a) * d, y + std::sin(a) * d, in(m * 0.03, m * rMost), in(pLeast, pMost)});
        }
    };
    switch (terrain) {
        case 0: spread(6, 12, 0.05, 0.04, 0.12, 0.3, 1.0); break;
        case 1: {
            const double gap = in(w * 0.20, w * 0.35), r = m * 0.18;
            add({cx - gap * 0.5, cy - h * 0.05, r, 1.0});
            add({cx + gap * 0.5, cy + h * 0.05, r * 0.9, 0.85});
            round(2, 5, r * 0.8, r * 2.0, 0.07, 0.15, 0.4, cx, cy);
            break;
        }
        case 2: {
            const auto ridge = [&](int n, double y, double off, double rLeast, double rMost, double pLeast, double pMost) {
                for (int i = 0; i < n; ++i)
                    add(Place {w * (i + 0.5) / n, y + dice.gauss(0, h * off), in(m * rLeast, m * rMost), in(pLeast, pMost)});
            };
            ridge(8, h * in(0.3, 0.5), 0.03, 0.08, 0.14, 0.6, 1.0);
            ridge(5, h * in(0.65, 0.8), 0.02, 0.05, 0.10, 0.3, 0.6);
            break;
        }
        case 3: {
            const double rim = m * in(0.20, 0.30);
            const int n = dice.randint(6, 10);
            for (int i = 0; i < n; ++i) {
                const double a = kTurn * i / n + dice.gauss(0, 0.2);
                add(Place {cx + std::cos(a) * rim, cy + std::sin(a) * rim, in(m * 0.06, m * 0.12), in(0.6, 1.0)});
            }
            add(Place {cx + dice.gauss(0, 2), cy + dice.gauss(0, 2), m * 0.04, 0.5});
            break;
        }
        case 4: {
            const double x = w * in(0.35, 0.65), y = h * in(0.35, 0.65), r = m * 0.20;
            add({x, y, r, 1.0});
            round(4, 8, r * 0.6, r * 2.5, 0.08, 0.15, 0.45, x, y);
            break;
        }
        case 6: {
            const double gap = in(w * 0.15, w * 0.30), one = in(m * 0.12, m * 0.20), two = in(m * 0.10, m * 0.18);
            add({cx - gap * 0.5, cy, one, 1.0});
            add(Place {cx + gap * 0.5, cy, two, in(0.7, 0.95)});
            round(3, 6, gap * 0.3, gap * 1.5, 0.07, 0.2, 0.5, cx, cy);
            break;
        }
        default:
            spread(5, 9, 0.05, 0.10, 0.25, 0.3, 0.8);
            spread(1, 3, 0.1, 0.04, 0.08, 0.6, 1.0);
    }
    return hills;
}

// ── The grids ───────────────────────────────────────────────────────────────

enum Pattern { Checker, Bits, Count, Hex };

char32_t gridCell(int row, int col, int pattern, PyRandom& dice) {
    static const char32_t kHex[] = U"0123456789ABCDEF";
    if (pattern == Bits) return kHex[dice.randint(0, 1)];
    if (pattern == Hex) return kHex[dice.randint(0, 15)];
    return kHex[pattern == Count ? (row * 16 + col) % 16 : (row + col) % 2];
}

// A table of cells where a hill is: as wide as the hill, and fuller the higher it is.
void grid(Rows& out, int cx, int cy, double r, double density, int cell, int pattern, PyRandom& dice) {
    const int h = (int)out.size(), w = (int)out[0].size(), step = cell + 1;
    const int cols = std::max(2, (int)(2 * r / step)), rows = std::max(2, (int)(2 * r / (step * 0.5)));
    const int left = (int)(cx - (cols * step + 1) / 2.0), top = cy - rows;
    for (int row = 0; row <= rows; ++row) {
        const int y = top + row * 2;
        if (y < 0 || y >= h) continue;
        const char32_t* corner = row == 0 ? U"┌┬┐" : row == rows ? U"└┴┘" : U"├┼┤";
        for (int col = 0; col <= cols; ++col) {
            const int x = left + col * step;
            if (x < 0 || x >= w) continue;
            out[y][x] = corner[col == 0 ? 0 : col == cols ? 2 : 1];
            for (int i = 1; col < cols && i < step; ++i) if (x + i < w) out[y][x + i] = U'─';
        }
        if (row == rows || y + 1 >= h) continue;
        for (int col = 0; col <= cols; ++col) {
            const int x = left + col * step;
            if (x >= 0 && x < w) out[y + 1][x] = U'│';
        }
        for (int col = 0; col < cols; ++col) {
            if (dice.random() > density) continue;
            for (int i = 1; i < step; ++i) {
                const int x = left + col * step + i;
                if (x >= 0 && x < w) out[y + 1][x] = gridCell(row, col * cell + i - 1, pattern, dice);
            }
        }
    }
}

Rows grids(int w, int h, const std::vector<Hill>& hills, int seed) {
    PyRandom dice(seed + 7777LL);
    Rows out = blank(w, h);
    for (const Hill& l : hills) {
        const int pattern = dice.below(4), cell = dice.below(4) == 3 ? 2 : 1;
        grid(out, (int)l.x, (int)l.y, l.r, 0.3 + l.peak * 0.6, cell, pattern, dice);
    }
    return out;
}

// Contours on the high land and grids on the low; order is the share of the land that is low.
Rows hybrid(int w, int h, const std::vector<Hill>& hills, int levels, int seed, double order) {
    const Heights g = heights(w, h, hills);
    const Rows lines = contours(g, levels);
    Rows cells = blank(w, h);
    PyRandom dice(seed + 7777LL);
    for (const Hill& l : hills) {
        const int pattern = dice.below(4);
        grid(cells, (int)l.x, (int)l.y, l.r * 0.7, 0.3 + l.peak * 0.6, 1, pattern, dice);
    }
    std::vector<double> all;
    for (const auto& row : g) all.insert(all.end(), row.begin(), row.end());
    std::sort(all.begin(), all.end());
    const double cut = all[std::min((size_t)(all.size() * order), all.size() - 1)];
    Rows out = blank(w, h);
    for (size_t y = 0; y < out.size(); ++y)
        for (size_t x = 0; x < out[y].size(); ++x) {
            const char32_t a = g[y][x] <= cut ? cells[y][x] : lines[y][x], b = g[y][x] <= cut ? lines[y][x] : cells[y][x];
            out[y][x] = a != U' ' ? a : b;
        }
    return out;
}

// One grid over the whole land, whose cells turn on from the hills outwards with ragged edges and then keep their number.
class Spread {
public:
    Spread(int w, int h, int seed) : w(std::max(1, w - 1)), h(std::max(1, h - 1)), cols(this->w / 2), rows(this->h / 2), dice(seed + 3333LL),
                                     on(rows, std::vector<char>(cols, 0)), value(rows, std::u32string(cols, U' ')) {
        PyRandom values(seed + 7777LL);
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < cols; ++x) value[y][x] = U'0' + (values.random() > 0.3 ? (x + y) % 2 : values.randint(0, 1));
    }

    Rows frame(const std::vector<Hill>& hills) {
        for (; seeded < hills.size(); ++seeded) {
            const int x = std::max(0, std::min(cols - 1, (int)hills[seeded].x / 2)), y = std::max(0, std::min(rows - 1, (int)hills[seeded].y / 2));
            if (!on[y][x]) { on[y][x] = 1; edge.push_back({x, y}); }
        }
        static const int kNext[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
        const auto free = [&](int x, int y) { return x >= 0 && x < cols && y >= 0 && y < rows && !on[y][x]; };
        std::vector<std::array<int, 2>> more;
        int left = dice.randint(3, 8);
        for (int tries = 0; !edge.empty() && left > 0 && tries < 200; ++tries) {
            const int i = dice.below((int)edge.size()), x = edge[i][0], y = edge[i][1];
            const int* to = kNext[dice.below(4)];
            if (free(x + to[0], y + to[1])) {
                on[y + to[1]][x + to[0]] = 1;
                more.push_back({x + to[0], y + to[1]});
                --left;
            }
            bool shut = true;
            for (const auto& n : kNext) shut = shut && !free(x + n[0], y + n[1]);
            if (shut) edge.erase(edge.begin() + i);
        }
        edge.insert(edge.end(), more.begin(), more.end());

        Rows out(h, std::u32string(w, U' '));
        const auto put = [&](int x, int y, char32_t c) { if (x < w && y < h) out[y][x] = c; };
        for (int gy = 0; gy < rows; ++gy)
            for (int gx = 0; gx < cols; ++gx) {
                if (!on[gy][gx]) continue;
                const int x = gx * 2, y = gy * 2;
                put(x + 1, y + 1, value[gy][gx]);
                for (int side : {0, 2}) {
                    put(x + side, y + 1, U'│');
                    put(x + 1, y + side, U'─');
                    for (int end : {0, 2}) put(x + side, y + end, U'┼');
                }
            }
        return out;
    }

private:
    const int w, h, cols, rows;
    PyRandom dice;
    std::vector<std::vector<char>> on;
    std::vector<std::u32string> value;
    std::vector<std::array<int, 2>> edge;       // the cells it spreads from
    size_t seeded {0};
};

// ── The drawing ─────────────────────────────────────────────────────────────

std::vector<std::string> text(const Rows& rows) {
    std::vector<std::string> out;
    for (const auto& row : rows) {
        std::string s;
        for (char32_t c : row) utf8_append(s, c);
        out.push_back(s);
    }
    return out;
}

const int kMostHills = 60, kMostTicks = 500, kSwell = 8;       // a hill swells to its size over so many ticks
const double kFull = 0.35;                                      // it stops when so much of the map is lines

class ContourDrawing : public ww::Drawing {
public:
    explicit ContourDrawing(const ww::ContourPlan& given) : plan(given), dice(given.seed) {
        plan.width = std::max(2, plan.width);
        plan.height = std::max(2, plan.height);
        if (!plan.grow) return;
        const double w = plan.width, h = plan.height, m = std::min(w, h);
        waiting = land(plan.terrain, w, h, dice);
        while ((int)waiting.size() < kMostHills)
            waiting.push_back(hill(Place {dice.uniform(w * 0.02, w * 0.98), dice.uniform(h * 0.02, h * 0.98),
                                          dice.uniform(m * 0.03, m * 0.15), dice.uniform(0.2, 0.8)}, dice));
        if (plan.mode == 2) spread.reset(new Spread(plan.width, plan.height, plan.seed));
        waitMs = 80;
    }

    bool next() override {
        if (done) return false;
        if (!plan.grow) { still(); return done = true; }
        while (!step()) {}
        lines = text(rows);
        char how[96];
        snprintf(how, sizeof how, "%s  hills:%d/%d  coverage:%.0f%%  tick:%d/%d", done ? "DONE" : "GROWING", (int)hills.size(),
                 kMostHills, covered() * 100, tick, kMostTicks);
        status = label(plan.mode == 1 ? "ORDER:" : "", " ") + how;
        return true;
    }

private:
    std::string label(const char* order, const char* gap) const {
        const std::string share = std::to_string((int)(plan.order * 100)) + "%", name = kNames[plan.terrain];
        const bool mixed = plan.mode == 3;
        const std::string what = !mixed ? order + name : *gap && plan.grow ? "HYBRID:" + share + gap + name : "HYBRID:" + name + " " + share;
        return what + "|seed:" + std::to_string(plan.seed) + "|levels:" + std::to_string(plan.levels) + "|";
    }

    Rows map(int w, int seed) const {
        PyRandom dice(seed);
        const std::vector<Hill> hills = land(plan.terrain, w, plan.height, dice);
        return plan.mode == 1 || plan.mode == 2 ? grids(w, plan.height, hills, seed)
             : plan.mode == 3 ? hybrid(w, plan.height, hills, plan.levels, seed, plan.order)
                              : contours(heights(w, plan.height, hills), plan.levels);
    }

    void still() {
        const int third = (plan.width - 4) / 3;
        Rows out;
        if (plan.triptych && !plan.mode && third > 1) {         // the land and two of its neighbours
            const Rows a = map(third, plan.seed), b = map(third, plan.seed + 1), c = map(third, plan.seed + 2);
            for (size_t y = 0; y < a.size(); ++y) out.push_back(a[y] + U"  │" + b[y] + U"  │" + c[y] + U" ");
        } else out = map(plan.width, plan.seed);
        lines = text(out);
        status = label(plan.mode == 1 ? "ORDER:" : plan.mode == 2 ? "ORDER+:" : "", "") + "STATIC";
    }

    double covered() const {
        int all = 0, full = 0;
        for (const auto& row : rows) for (char32_t c : row) { ++all; full += c != U' '; }
        return all ? (double)full / all : 0;
    }

    bool step() {                                               // true: there is something new to see
        if (++tick >= kMostTicks) return done = true;
        bool news = false;
        if (hills.size() < waiting.size() && tick >= nextHill) {
            hills.push_back(waiting[hills.size()]);
            left.push_back(kSwell);
            nextHill = tick + dice.randint(2, 5);
        }
        bool swelling = false;
        for (size_t i = 0; i < hills.size(); ++i) {
            if (!left[i]) continue;
            --left[i];
            hills[i].r = waiting[i].r * (1.0 - (double)left[i] / kSwell);
            news = true;
            swelling = swelling || left[i];
        }
        if (!news) return false;
        const int w = plan.width, h = plan.height;
        rows = plan.mode == 1 ? grids(w, h, hills, plan.seed)
             : plan.mode == 2 ? spread->frame(hills)
             : plan.mode == 3 ? hybrid(w, h, hills, plan.levels, plan.seed, plan.order)
                              : contours(heights(w, h, hills), plan.levels);
        done = !swelling && (covered() >= kFull || hills.size() == waiting.size());
        return true;
    }

    ww::ContourPlan plan;
    PyRandom dice;
    std::vector<Hill> waiting, hills;           // all of them at their size, and those that are there at theirs
    std::vector<int> left;                      // ticks each has still to swell
    std::unique_ptr<Spread> spread;
    Rows rows;
    int tick {0}, nextHill {0};
    bool done {false};
};

} // namespace

std::unique_ptr<ww::Drawing> ww::contourMap(const ContourPlan& plan) { return std::unique_ptr<Drawing>(new ContourDrawing(plan)); }
