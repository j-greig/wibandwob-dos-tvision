// Puts a sheet of "One cat" together: one_cat.h, docs/house.md. The order and the sums are the page's; tests/gap/one_cat.py compares.
#include "one_cat.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>

namespace onecat {
namespace {

std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> out(1);
    for (char c : line) if (c == '\t') out.emplace_back(); else out.back() += c;
    return out;
}
std::vector<unsigned short> chars(const std::string& s) {
    std::vector<unsigned short> out;
    for (size_t i = 0; i < s.size(); ) {
        const unsigned char c = (unsigned char)s[i];
        const int n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 4;
        unsigned v = n == 1 ? c : c & (0xFF >> (n + 1));
        for (int k = 1; k < n && i + k < s.size(); ++k) v = v << 6 | ((unsigned char)s[i + k] & 63);
        out.push_back(v < 0x10000 ? (unsigned short)v : (unsigned short)'?');
        i += n;
    }
    return out;
}
// The last fields of a line: marks, inks and, if there is one more, papers.
bool cells(const std::vector<std::string>& v, size_t at, std::vector<Cell>& out) {
    const auto t = chars(v[at]);
    const std::string &ink = v[at + 1], paper = v.size() > at + 2 ? v[at + 2] : std::string(t.size(), 'k');
    if (t.size() != ink.size() || t.size() != paper.size()) return false;
    for (size_t i = 0; i < t.size(); ++i) out.push_back({t[i], ink[i], paper[i]});
    return true;
}
bool has(const std::string& s, char c) { return s.find(c) != std::string::npos; }
bool capital(const Cell& c) { return c.ch >= 'A' && c.ch <= 'Z'; }

}  // namespace

std::string utf8(unsigned short c) {
    std::string s;
    if (c < 0x80) s += (char)c;
    else if (c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 63)); }
    else { s += (char)(0xE0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
    return s;
}

std::string load(const std::string& path, Set& out) {
    std::ifstream f(path);
    if (!f) return "no file " + path;
    Set s;
    std::string line;
    std::vector<Run>* runs = nullptr;
    int n = 0;
    const auto wrong = [&](const char* what) { return path + " line " + std::to_string(n) + ": " + what; };
    while (std::getline(f, line)) {
        ++n;
        if (n == 1) {
            if (std::sscanf(line.c_str(), "one cat %d %d", &s.W, &s.H) != 2 || s.W < 8 || s.H < 8 || s.W > 400 || s.H > 400) return wrong("not a file of drawings");
            continue;
        }
        const auto v = fields(line);
        const std::string& k = v[0];
        const auto num = [&](size_t i) { return std::atoi(v[i].c_str()); };
        if (k == "thing" && v.size() == 6) {
            Thing t{v[1], {}};
            for (int row = 0; row < 3; ++row) {
                const auto c = chars(v[3 + row]);
                for (int x = 0; x < (int)c.size(); ++x) if (c[x] != ' ') t.rows.push_back({x, row, {{c[x], v[2].empty() ? 'w' : v[2][0], 'k'}}});
            }
            s.things.push_back(t);
            continue;
        }
        if (k == "move" && v.size() == 9) {
            if (num(8) < 1 || v[7].empty()) return wrong("a move goes nowhere");
            s.moves.push_back({num(1), v[2], v[4], chars(v[3]), chars(v[7]), num(5), num(6), num(8)});
            continue;
        }
        if (k == "house" && v.size() == 4) { s.houses.emplace_back(); s.houses.back().name = v[2]; s.houses.back().loses = v[3]; runs = nullptr; continue; }
        if (s.houses.empty()) return wrong("a drawing of no house");
        Drawn& d = s.houses.back();
        if (k == "at" && v.size() == 3) { d.atX = num(1); d.atY = num(2); }
        else if (k == "mind" && v.size() == 3) { d.mindX = num(1); d.mindY = num(2); }
        else if (k == "gift" && v.size() == 3) { d.gift = v[1]; d.arrived = v[2]; }
        else if (k == "row" && (v.size() == 3 || v.size() == 4)) { if (!cells(v, 1, d.base) || d.base.size() % s.W) return wrong("a row that is not as wide as the rest"); }
        else if (k == "state" && v.size() == 2) runs = &d.states[v[1]];
        else if (k == "given" && v.size() == 2) runs = &d.given[v[1]];
        else if (k == "." && (v.size() == 5 || v.size() == 6) && runs) {
            Run r{num(1), num(2), {}};
            if (!cells(v, 3, r.cells) || r.x < 0 || r.y < 0 || r.y >= s.H || r.x + (int)r.cells.size() > s.W) return wrong("a piece that does not fit");
            runs->push_back(r);
        }
        else return wrong("what is this?");
    }
    if (s.houses.size() != 12) return path + ": there are twelve houses, not " + std::to_string(s.houses.size());
    for (const Drawn& d : s.houses) if ((int)d.base.size() != s.W * s.H) return path + ": " + d.name + " is not " + std::to_string(s.H) + " rows high";
    out = s;
    return "";
}

std::vector<Cell> sheet(const Set& s, int n, const Look& look, int tick) {
    const Drawn& d = s.houses[n];
    std::vector<Cell> o = d.base;
    const auto each = [&](const std::map<std::string, std::vector<Run>>& from, const std::string& key, const std::function<void(size_t, const Cell&)>& f) {
        const auto it = from.find(key);
        if (it != from.end()) for (const Run& r : it->second) for (size_t i = 0; i < r.cells.size(); ++i) f((size_t)r.y * s.W + r.x + i, r.cells[i]);
    };
    const auto lay = [&](size_t i, const Cell& c) { o[i] = c; };
    const char mode = look.state.empty() ? 'c' : look.state[0];
    const auto key = [&](const std::map<std::string, std::vector<Run>>& from) {       // a first house that is drawn like the rest has no numbers
        return from.count(look.state) ? look.state : std::string(1, mode);
    };
    each(d.states, key(d.states), lay);
    const std::vector<Cell> bare = o;
    if (mode == 'c' && look.visits >= 700) each(d.states, "late", lay);

    // A hair for every visit, thrown the same way for everybody.
    uint32_t q = 20261225u + (uint32_t)n * 977u;
    const auto r = [&] { q = (q * 1103515245u + 12345u) & 0x7fffffffu; return q / 2147483648.0; };
    for (int i = 0; i < look.visits; ++i) {
        const double far = std::min(1.0, .12 + i / 900.0), a = r() * 6.283;
        double e = r(); e = (e + r()) / 2 * far;
        const int x = (int)std::trunc(d.atX + (62 - d.atX) * far + std::cos(a) * e * 64), y = (int)std::trunc(d.atY + (64 - d.atY) * far + std::sin(a) * e * (n ? 46 : 34));
        const char hair = "(),'`~"[(int)(r() * 6)], ink = "WwwKwK"[(int)(r() * 6)];
        if (x < 0 || y < 0 || x >= s.W || y >= s.H) continue;
        Cell* c = &o[(size_t)y * s.W + x];
        const bool room = c->ch == ' ' || c->ch == 0x2591 || (!n && (c->ch == '.' || c->ch == '_' || c->ch == '-'));
        if (room && !(n && ((x && capital(c[-1])) || (x + 1 < s.W && capital(c[1]))))) *c = {(unsigned short)hair, ink, c->paper};
    }

    if (tick) {
        const std::vector<Cell> was = o;
        const auto in = [](const std::vector<unsigned short>& v, unsigned short c) { for (auto k : v) if (k == c) return true; return false; };
        for (const Move& m : s.moves) if (m.house == n && has(m.keys, mode))
            for (int y = std::max(0, m.top); y <= std::min(s.H - 1, m.bottom); ++y) for (int x = 0; x < s.W; ++x) {
                const Cell& c = was[(size_t)y * s.W + x];
                if (!in(m.from, c.ch) || !has(m.ink, c.ink) || (m.from.size() <= 9 && x && capital((&c)[-1]))) continue;
                const uint32_t h = (uint32_t)x * 7919u ^ (uint32_t)y * 104729u;
                const uint64_t u = ((uint64_t)tick + h % (uint32_t)m.every) / (uint32_t)m.every;
                if ((h + u) % 3 == 0) o[(size_t)y * s.W + x] = {m.to[((h >> 4) + u) % m.to.size()], c.ink, c.paper};
            }
        if (mode == 'c') for (int y = 0; y < s.H; ++y) for (int x = 1; x < s.W; ++x) {      // her z
            const Cell* c = &was[(size_t)y * s.W + x];
            if (c->ch == 'z' && c->ink == 'W' && c[-1].ch == ' ' && c[-1].ink == 'W') o[(size_t)y * s.W + x].ch = tick % 6 < 3 ? 'z' : 'Z';
        }
    }
    // What came through the wall. White is hers, and stays; where only the ink is new, what is there may be moving, and goes on.
    if (look.given) each(d.given, key(d.given), [&](size_t i, const Cell& c) {
        if (o[i].ink == 'W' && o[i].ch != ' ') return;
        if (c.ch == bare[i].ch && c.ch != ' ' && o[i].ch != ' ') { o[i].ink = c.ink; o[i].paper = c.paper; } else o[i] = c;
    });
    if (look.minding >= 0 && look.minding < (int)s.things.size())
        for (const Run& t : s.things[look.minding].rows) {
            const int x = d.mindX + t.x, y = d.mindY + t.y;
            if (x < 0 || y < 0 || x >= s.W || y >= s.H) continue;
            Cell& under = o[(size_t)y * s.W + x];                      // it is put down on what is there
            under = {t.cells[0].ch, t.cells[0].ink, under.paper};
        }
    return o;
}

}  // namespace onecat
