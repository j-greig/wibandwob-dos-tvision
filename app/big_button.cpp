#include "big_button.h"

#include <algorithm>
#include <cstring>

namespace big {
namespace {

using Row = std::u32string;
using Rows = std::vector<Row>;

struct Face { const char* style; int high; char32_t blank; int how; const char* letters[95]; };
const Face kFaces[] = {
#include "big_letters.inc"
};
struct Style { const char* name; int face, ink, downFace, downInk; };
const Style kStyles[] = {{"small", 2, 0, 0, 10}, {"push", 2, 0, 2, 15}, {"key", 7, 0, 7, 0}, {"window", 1, 14, 15, 1},
                         {"line", -1, 14, -1, 13}, {"slab", 3, 15, 13, 0}, {"block", 12, 0, 14, 0}, {"sign", 15, 0, 14, 0}};

Row wide(const std::string& s) {
    Row out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = (unsigned char)s[i];
        const size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        char32_t v = n == 1 ? c : c & (0xFF >> (n + 1));
        for (size_t k = 1; k < n && i + k < s.size(); ++k) v = v << 6 | ((unsigned char)s[i + k] & 0x3F);
        out += v;
        i += n;
    }
    return out;
}
std::string narrow(char32_t c) {
    if (c < 0x80) return {(char)c};
    if (c < 0x800) return {(char)(0xC0 | c >> 6), (char)(0x80 | (c & 0x3F))};
    if (c < 0x10000) return {(char)(0xE0 | c >> 12), (char)(0x80 | (c >> 6 & 0x3F)), (char)(0x80 | (c & 0x3F))};
    return {(char)(0xF0 | c >> 18), (char)(0x80 | (c >> 12 & 0x3F)), (char)(0x80 | (c >> 6 & 0x3F)), (char)(0x80 | (c & 0x3F))};
}

const char* nameOf(const Face& f) { return f.style; }
const char* nameOf(const Style& s) { return s.name; }
template <class T> const T& called(const T (&all)[8], const char* name) {
    for (const T& t : all) if (!std::strcmp(nameOf(t), name)) return t;
    return all[1];
}

// What two characters in one cell become, or 0 when they may not meet: FIGlet's rules, `how` is the font's layout number.
char32_t meet(char32_t a, char32_t b, const Face& f, size_t wa, size_t wb) {
    const auto in = [](const char* set, char32_t c) { return c < 128 && c && std::strchr(set, (int)c); };
    const auto pair = [&](const char* p) { return a == (char32_t)p[0] && b == (char32_t)p[1]; };
    if (a == ' ') return b;
    if (b == ' ') return a;
    if (!(f.how & 128) || wa < 2 || wb < 2) return 0;
    if (!(f.how & 63)) return b == f.blank ? a : b;
    if (f.how & 32 && a == f.blank && b == f.blank) return a;
    if (a == f.blank || b == f.blank) return 0;
    if (f.how & 1 && a == b) return a;
    if (f.how & 2) {
        if (a == '_' && in("|/\\[]{}()<>", b)) return b;
        if (b == '_' && in("|/\\[]{}()<>", a)) return a;
    }
    if (f.how & 4) {
        static const char* const rank[] = {"|", "/\\", "[]", "{}", "()", "<>"};
        int i = -1, j = -1;
        for (int k = 0; k < 6; ++k) { if (in(rank[k], a)) i = k; if (in(rank[k], b)) j = k; }
        if (i >= 0 && j >= 0 && i != j) return i < j ? b : a;
    }
    if (f.how & 8) for (const char* p : {"[]", "][", "{}", "}{", "()", ")("}) if (pair(p)) return '|';
    if (f.how & 16) { if (pair("/\\")) return '|'; if (pair("\\/")) return 'Y'; if (pair("><")) return 'X'; }
    return 0;
}

Rows lines(const char* text) {
    Rows out(1);
    for (char32_t c : wide(text)) if (c == '\n') out.emplace_back(); else out.back() += c;
    return out;
}
Rows glyph(const Face& f, char32_t c) {
    const bool known = c >= ' ' && c < 127;
    if (known && f.letters[c - ' ']) return lines(f.letters[c - ' ']);
    const Face& plain = called(kFaces, "sign");                // a letter the face lacks: the plain one, at its foot
    Rows g = lines(plain.letters[(known ? c : '?') - ' ']);
    for (Row& r : g) std::replace(r.begin(), r.end(), plain.blank, U' ');
    while ((int)g.size() < f.high) g.insert(g.begin(), Row(g[0].size(), U' '));
    g.resize((size_t)f.high);
    return g;
}

Rows lettering(const std::string& style, const std::string& words) {
    const Face& f = called(kFaces, style.c_str());
    Rows out((size_t)f.high);
    size_t before = 0;
    for (char32_t c : wide(words)) {
        const Rows g = glyph(f, c);
        const size_t w = g[0].size();
        int by = f.how & 192 ? (int)w : 0;
        if (by) for (size_t y = 0; y < g.size(); ++y) {
            const Row& left = out[y];
            int end = std::max(0, (int)left.size() - 1);
            while (end > 0 && left[(size_t)end] == ' ') --end;
            const size_t first = std::min(w, g[y].find_first_not_of(U' '));
            const char32_t a = left.empty() ? 0 : left[(size_t)end];
            int n = (int)first + (int)left.size() - 1 - end;
            if (!a || a == ' ' || (first < w && meet(a, g[y][first], f, before, w))) ++n;
            by = std::min(by, n);
        }
        for (size_t y = 0; y < g.size(); ++y) {
            Row& left = out[y];
            for (int k = 0; k < by; ++k) {
                const int i = (int)left.size() - by + k;
                if (i < 0) continue;
                const char32_t m = meet(left[(size_t)i], g[y][(size_t)k], f, before, w);
                left[(size_t)i] = m ? m : g[y][(size_t)k];
            }
            left += g[y].substr((size_t)by);
        }
        before = w;
    }
    size_t cut = Row::npos, most = 0;
    for (Row& r : out) {
        std::replace(r.begin(), r.end(), f.blank, U' ');
        r.erase(r.find_last_not_of(U' ') + 1);
        if (!r.empty()) cut = std::min(cut, r.find_first_not_of(U' '));
        most = std::max(most, r.size());
    }
    while (!out.empty() && out.back().empty()) out.pop_back();
    while (!out.empty() && out.front().empty()) out.erase(out.begin());
    if (out.empty()) return {U" "};
    for (Row& r : out) { r.resize(most, U' '); r.erase(0, cut); }
    return out;
}

// As tall as `high` rows: solid in two or three, drawn in lines from there up.
Rows arrow(int high) {
    if (high < 3) return {U"▙▖", U"▛▘"};
    if (high < 4) return {U"▙▖ ", U"██▌", U"▛▘ "};
    const int k = high / 2;
    Rows out;
    for (int r = 0; r < k; ++r) out.push_back(U"│" + Row((size_t)r, U' ') + U"╲" + Row((size_t)(k - 1 - r), U' '));
    for (int r = k - 1; r >= 0; --r) out.push_back(U"│" + Row((size_t)r, U' ') + U"╱" + Row((size_t)(k - 1 - r), U' '));
    return out;
}

struct Grid : Picture {
    Grid(int w_, int h_) { w = w_; h = h_; cells.resize((size_t)w * h); }
    void set(int x, int y, char32_t c, int ink) { if (x < 0 || y < 0 || x >= w || y >= h) return; Cell& q = cells[(size_t)y * w + x]; q.ch = narrow(c); q.ink = ink; }
    void fill(int x, int y, int cols, int rows, int paper, char32_t c = ' ', int ink = 0) {
        for (int j = 0; j < rows; ++j) for (int i = 0; i < cols; ++i) if (x + i >= 0 && y + j >= 0 && x + i < w && y + j < h) { set(x + i, y + j, c, ink); cells[(size_t)(y + j) * w + x + i].paper = paper; }
    }
    void put(int x, int y, const Rows& rows, int ink) { for (const Row& r : rows) { for (size_t i = 0; i < r.size(); ++i) if (r[i] != ' ') set(x + (int)i, y, r[i], ink); ++y; } }
    void say(int x, int y, const Row& words, int ink) { for (char32_t c : words) set(x++, y, c, ink); }
    void box(int x, int y, int cols, int rows, int ink, int paper, const Row& k) {
        fill(x, y, cols, rows, paper);
        for (int i = 1; i < cols - 1; ++i) { set(x + i, y, k[0], ink); set(x + i, y + rows - 1, k[0], ink); }
        for (int j = 1; j < rows - 1; ++j) { set(x, y + j, k[1], ink); set(x + cols - 1, y + j, k[1], ink); }
        set(x, y, k[2], ink); set(x + cols - 1, y, k[3], ink); set(x, y + rows - 1, k[4], ink); set(x + cols - 1, y + rows - 1, k[5], ink);
    }
};
const Row kThin = U"─│┌┐└┘", kDouble = U"═║╔╗╚╝", kRound = U"─│╭╮╰╯";

} // namespace

const std::vector<std::string>& styles() {
    static const std::vector<std::string> all = [] { std::vector<std::string> v; for (const Style& s : kStyles) v.push_back(s.name); return v; }();
    return all;
}

std::vector<std::string> letters(const std::string& style, const std::string& words) {
    std::vector<std::string> out;
    for (const Row& r : lettering(style, words)) { out.emplace_back(); for (char32_t c : r) out.back() += narrow(c); }
    return out;
}

Picture draw(const std::string& words, const Look& look, bool pressed) {
    const Style& c = called(kStyles, look.style.c_str());
    const std::string style = c.name;
    const Rows label = lettering(style, words);
    const int h = (int)label.size(), lw = (int)label[0].size();
    const int face = pressed ? c.downFace : look.face >= 0 ? look.face : c.face, ink = pressed ? c.downInk : look.ink >= 0 ? look.ink : c.ink;
    const bool pointed = look.arrow && style != "slab";
    const Rows a = pointed ? arrow(style == "small" ? 2 : style == "push" || style == "key" ? 3 : h < 5 ? 4 : std::min(6, h & ~1)) : Rows();
    const int aw = pointed ? (int)a[0].size() + 2 : 0, inner = lw + aw;
    const auto put = [&](Grid& g, int x, int y) { if (pointed) g.put(x, y + (h - (int)a.size()) / 2, a, ink); g.put(x + aw, y, label, ink); };
    if (style == "small") {
        Grid g(inner + 6, h + 2);
        g.fill(0, 0, g.w, 1, -1, U'▄', face);
        g.fill(0, h + 1, g.w, 1, -1, U'▀', face);
        g.fill(0, 1, g.w, h, face);
        put(g, 3, 1);
        return g;
    }
    if (style == "push") {
        const int w = inner + 6, x = pressed ? 2 : 0, y = pressed ? 1 : 0;
        Grid g(w + 2, h + 3);
        if (!pressed) g.fill(2, 1, w, h + 2, 0);
        g.fill(x, y, w, h + 2, face);
        put(g, x + 3, y + 1);
        return g;
    }
    if (style == "key") {
        const int w = inner + 8, y = pressed ? 1 : 0;
        Grid g(w, h + 4);
        g.box(0, y, w, h + 2, pressed ? 8 : 15, face, kRound);
        put(g, 4, y + 1);
        if (!pressed) g.fill(0, h + 2, w, 1, 8, U'▒', 0);
        g.fill(0, h + 3, w, 1, -1, U'▀', 8);
        return g;
    }
    if (style == "window") {
        Grid g(inner + 8, h + 3);
        const int edge = pressed ? 1 : 15;
        g.box(0, 0, g.w, g.h, edge, face, pressed ? kThin : kDouble);
        put(g, 4, 1);
        g.say(g.w - 5, h + 2, pressed ? U"[■]" : U"[ ]", edge);
        return g;
    }
    if (style == "line") {
        Grid g(inner + 4, h + 1);
        if (face >= 0) g.fill(0, 0, g.w, g.h, face);
        put(g, 2, 0);
        g.say(0, h, Row((size_t)g.w - 1, pressed ? U'═' : U'─') + U"►", pressed ? ink : 15);
        return g;
    }
    if (style == "slab") {
        static const int step[] = {2, 0, 1, 0, 2, 1, 0};
        const Rows tip = arrow(4);
        const int n = (int)tip[0].size() + 4, other = pressed ? (look.face >= 0 ? look.face : c.face) : c.downFace;
        Grid g(n + lw + 6, h + 2);
        for (int y = 0; y < g.h; ++y) {
            const int e = n + step[y % 7];
            g.fill(0, y, g.w - (y && y < h + 1 ? 0 : 2), 1, face);
            g.fill(0, y, e, 1, other);
            g.fill(e, y, 2, 1, face, U'▒', other);
        }
        g.put(2, 1 + (h - 4) / 2, tip, 0);
        g.put(n + 4, 1, label, ink);
        return g;
    }
    if (style == "block") {
        const int w = inner + 6, d = pressed ? 1 : 3, x = 6 - 2 * d, y = 3 - d;
        Grid g(w + 6, h + 5);
        for (int s = d; s > 0; --s) g.fill(x + 2 * s, y + s, w, h + 2, 6);
        g.box(x, y, w, h + 2, 0, face, kThin);
        put(g, x + 3, y + 1);
        return g;
    }
    const int w = std::max(inner + 6, 19), y = pressed ? 1 : 0;             // a sign, and the two who hold it up
    Grid g(w + 2, h + 6);
    g.box(1, y, w, h + 2, 0, face, kThin);
    put(g, 1 + (w - inner) / 2, y + 1);
    for (int j = y + h + 2; j < h + 5; ++j) { g.say(6, j, U"││", 0); g.say(w - 6, j, U"││", 0); }
    g.say(0, h + 5, pressed ? U"༼◕‿-‿⚆༽" : U"༼◕‿◕‿⚆༽", 13);
    g.say(w - 5, h + 5, pressed ? U"༼⚆‿-‿◕༽" : U"༼⚆‿◕‿◕༽", 14);
    return g;
}

Look fitting(const std::string& words, Look look, int width) {
    const std::string asked = look.style;
    for (const std::string& s : {asked, std::string("push"), std::string("small")}) {
        look.style = s;
        if (draw(words, look).w <= width) return look;
        look.face = look.ink = -1;
    }
    look.style.clear();
    return look;
}

} // namespace big
