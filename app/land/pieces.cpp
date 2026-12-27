#include "pieces.h"

#include <cctype>
#include <sstream>

namespace land {

extern const char* const kPiecesText;
extern const char* const kLettersText;

Pieces::Pieces(const Stuffs& stuffs) { add(kPiecesText, stuffs); }

std::string Pieces::add(const std::string& text, const Stuffs& stuffs) {
    std::istringstream in(text);
    std::string line, name, bad;
    int thick = 0;                                                      // 0: layers
    std::vector<std::vector<std::string>> levels;
    auto finish = [&] {
        if (name.empty()) return;
        size_t w = 1, d = 1;
        for (auto& l : levels) { d = std::max(d, l.size()); for (auto& r : l) w = std::max(w, r.size()); }
        Grid g = thick ? Grid((int) w, (int) d, thick) : Grid((int) w, (int) levels.size(), (int) d);
        for (size_t y = 0; y < levels.size(); ++y) for (size_t r = 0; r < levels[y].size(); ++r) for (size_t c = 0; c < levels[y][r].size(); ++c) {
            const char ch = levels[y][r][c];
            const int what = stuffs.letter(ch);
            if (!what) { if (ch != ' ' && ch != '.' && bad.empty()) bad = "piece " + name + " has a letter that is no stuff: " + ch; continue; }
            const int x = (int) c - g.W / 2;
            if (thick) for (int z = 0; z < thick; ++z) g.set(x, (int) (levels[y].size() - 1 - r), z - g.D / 2, what);
            else g.set(x, (int) y, (int) (levels[y].size() - 1 - r) + (int) (d - levels[y].size()) / 2 - g.D / 2, what);
        }
        // a small level sits in the middle of the wide ones
        if (!thick) {
            Grid m(g.W, g.H, g.D);
            for (int y = 0; y < g.H; ++y) {
                size_t lw = 0;
                for (auto& r : levels[y]) lw = std::max(lw, r.size());
                const int dx = (int) (w - lw) / 2;
                for (int z = 0; z < g.D; ++z) for (int x = 0; x < g.W; ++x)
                    if (const int s = g.get(x - g.W / 2, y, z - g.D / 2)) m.set(x + dx - g.W / 2, y, z - g.D / 2, s);
            }
            g = m;
        }
        all[name] = g;
    };
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (!line.compare(0, 6, "piece ")) {
            finish();
            std::istringstream head(line.substr(6));
            std::string how;
            thick = 0;
            head >> name >> how >> thick;
            if (how == "front") thick = std::max(1, thick);
            else if (how == "layers") thick = 0;
            else bad = "piece " + name + " must say layers or front";
            levels.assign(1, {});
        } else if (name.empty()) return "a piece starts with: piece NAME layers, or piece NAME front 1";
        else if (line == "-") levels.push_back({});
        else levels.back().push_back(line);
    }
    finish();
    return bad;
}

const Grid* Pieces::find(const std::string& name) const { auto i = all.find(name); return i == all.end() ? nullptr : &i->second; }
std::vector<std::string> Pieces::names() const { std::vector<std::string> out; for (auto& p : all) out.push_back(p.first); return out; }

namespace {
const std::map<char, std::vector<std::string>>& font() {
    static const std::map<char, std::vector<std::string>> all = [] {
        std::map<char, std::vector<std::string>> f;
        std::istringstream in(kLettersText);
        for (std::string line; std::getline(in, line);) {
            if (line.empty()) continue;
            std::istringstream row(line.substr(1));
            for (std::string r; row >> r;) f[line[0]].push_back(r);
        }
        return f;
    }();
    return all;
}
}  // namespace

void Pieces::marks(const std::string& text, std::vector<uint8_t> (&rows)[5], std::vector<uint32_t>& whose) {
    auto blank = [&] { for (auto& r : rows) r.push_back(0); whose.push_back(0); };
    blank(); blank();
    for (char c : text) {
        const auto i = font().find((char) std::toupper(c));
        if (i == font().end()) { blank(); blank(); continue; }
        for (size_t k = 0; k < i->second[0].size(); ++k) { for (int r = 0; r < 5; ++r) rows[r].push_back(i->second[r][k] == '#'); whose.push_back((uint32_t) std::toupper(c)); }
        blank();
    }
    blank();
}

Grid Pieces::word(const std::string& text, int stuff, int thick) {
    int w = 0;
    for (char c : text) { auto i = font().find((char) std::toupper(c)); w += i == font().end() ? 3 : (int) i->second[0].size() + 1; }
    Grid g(std::max(1, w), 5, thick);
    int x = -g.W / 2;
    for (char c : text) {
        auto i = font().find((char) std::toupper(c));
        if (i == font().end()) { x += 3; continue; }
        for (int r = 0; r < 5; ++r) for (size_t k = 0; k < i->second[r].size(); ++k) if (i->second[r][k] == '#')
            for (int z = 0; z < thick; ++z) g.set(x + (int) k, 4 - r, z - thick / 2, stuff);
        x += (int) i->second[0].size() + 1;
    }
    return g;
}

Grid turned(const Grid& g, int quarters) {
    quarters = ((quarters % 4) + 4) % 4;
    if (!quarters) return g;
    Grid o(quarters % 2 ? g.D : g.W, g.H, quarters % 2 ? g.W : g.D);
    for (int z = 0; z < g.D; ++z) for (int x = 0; x < g.W; ++x) for (int y = 0; y < g.H; ++y) {
        const size_t i = ((size_t) z * g.W + x) * g.H + y;
        if (!g.stuff[i]) continue;
        const int a = quarters == 1 ? z : quarters == 2 ? g.W - 1 - x : g.D - 1 - z, b = quarters == 1 ? g.W - 1 - x : quarters == 2 ? g.D - 1 - z : x;
        o.set(a - o.W / 2, y, b - o.D / 2, g.stuff[i], g.owner[i]);
    }
    return o;
}

void stamp(Grid& onto, const Grid& p, int x, int y, int z, int who) {
    for (int k = -(p.D / 2); k < p.D - p.D / 2; ++k) for (int i = -(p.W / 2); i < p.W - p.W / 2; ++i) for (int j = 0; j < p.H; ++j)
        if (const int s = p.get(i, j, k)) onto.set(x + i, y + j, z + k, s, who);
}

}  // namespace land
