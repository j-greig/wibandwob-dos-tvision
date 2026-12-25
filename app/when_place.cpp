// One place, at any time (when_place.h, docs/when.md).
#include "when_place.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace when {
namespace {

enum Age { hot, swamp, neck, light, ice, stones, castle, halt, tuesday, now, minute, flood, forest, sand, sun, after, kAges };

struct Look {
    const char* id; const char* name; const char* cat;
    int sky, skyInk, earth, earthInk, edge;     // colours
    float hills; int soil;                      // how rough the ground is; which soil characters
};
const Look kLooks[kAges] = {
    {"hot", "4,500,000,000 years ago", "it's warm.", 4, 12, 0, 12, 14, 1.6f, 0},
    {"swamp", "300,000,000 years ago", "it's wet.", 2, 10, 0, 2, 10, .5f, 1},
    {"neck", "150,000,000 years ago", "it's tall.", 3, 11, 2, 10, 10, 1.f, 2},
    {"light", "66,000,000 years ago, a tuesday", "that's new.", 1, 9, 2, 10, 10, 1.f, 2},
    {"ice", "20,000 years ago", "no.", 15, 7, 7, 15, 9, .8f, 3},
    {"stones", "4,000 years ago", "they won't say why.", 5, 13, 2, 0, 10, .9f, 2},
    {"castle", "900 years ago", "there's a draught.", 7, 8, 2, 10, 0, 1.f, 2},
    {"halt", "1897", "it's late.", 6, 14, 0, 6, 14, .6f, 4},
    {"tuesday", "last tuesday", "it was a tuesday.", 11, 15, 2, 10, 10, .8f, 2},
    {"now", "now", "yes?", 0, 8, 8, 7, 15, .8f, 4},
    {"minute", "in a minute", "in a minute.", 0, 8, 8, 7, 14, .8f, 4},
    {"flood", "in 300 years", "told you.", 9, 11, 1, 9, 6, .8f, 5},
    {"forest", "in 50,000 years", "it's quieter.", 10, 2, 6, 14, 2, 1.f, 1},
    {"sand", "in 250,000,000 years", "it gets everywhere.", 14, 6, 6, 14, 12, 1.8f, 6},
    {"sun", "in 5,000,000,000 years", "it's warm again.", 12, 14, 4, 12, 14, .6f, 0},
    {"after", "after that", "still here.", 0, 8, 0, 8, 8, 0.f, 7},
};
const char* const kSoil[8] = {"~ .  '~ ", "\" ,.  ' ", ". '  ,  ", "/  \\  . ", ". :  . '", "~  -  ~ ", " . ~  .~", "        "};

uint32_t hash(int a, int b) {
    uint32_t h = (uint32_t)a * 374761393u + (uint32_t)b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

std::vector<std::string> glyphs(const std::string& s) {
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        out.push_back(s.substr(i, n));
        i += n;
    }
    return out;
}

struct Brush {
    Picture& p;
    void dot(int x, int y, const std::string& g, int fg, int bg = -1) {
        if (Cell* c = p.at(x, y)) { c->g = g; c->fg = fg; if (bg >= 0) c->bg = bg; }
    }
    // Text; a space shows what is behind, a ` is a blank that does not.
    void say(int x, int y, const std::string& s, int fg, int bg = -1) {
        if (y < p.y || y >= p.y + p.h) return;
        for (const auto& g : glyphs(s)) { if (g == "`") dot(x, y, " ", fg, bg); else if (g != " ") dot(x, y, g, fg, bg); ++x; }
    }
    void solid(int x, int y, const std::string& s, int fg, int bg) { for (const auto& g : glyphs(s)) dot(x++, y, g == "`" ? " " : g, fg, bg); }
    // Rows standing on y: the last row is y - 1.
    void stand(int x, int y, const std::vector<std::string>& rows, int fg, int bg = -1) {
        y -= (int)rows.size();
        for (const auto& r : rows) say(x, y++, r, fg, bg);
    }
};

std::string spaced(const std::string& w, const char* gap) {
    std::string s;
    for (const auto& g : glyphs(w)) s += (s.empty() ? "" : gap) + g;
    return s;
}
int len(const std::string& s) { return (int)glyphs(s).size(); }
std::string upper(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32; return s; }
std::string centred(const std::string& s, int w) {
    int l = std::max(0, w - len(s));
    return std::string(l / 2, ' ') + s + std::string(l - l / 2, ' ');
}
// The word again and again, as a thread to draw with.
std::string thread(const std::string& w, int i) { auto g = glyphs(w + " "); return g[((i % (int)g.size()) + g.size()) % g.size()]; }

// Things that repeat along the place, away from the middle. fn(x, which)
template <class F>
void along(const Picture& p, int every, int seed, F fn) {
    for (int k = (p.x - 40) / every - 1; k <= (p.x + p.w + 40) / every + 1; ++k) {
        int x = k * every + (int)(hash(k, seed) % (every / 2 + 1));
        if (x > -24 && x < 23) continue;
        fn(x, (int)(hash(k, seed + 1) & 0xffff));
    }
}

void sky(Brush& b, int age, int f, const std::string& word) {
    Picture& p = b.p;
    const Look& l = kLooks[age];
    for (int y = p.y; y < p.y + p.h; ++y) for (int x = p.x; x < p.x + p.w; ++x) {
        uint32_t h = hash(x, y * 31 + age);
        switch (age) {
        case hot: if ((h + f / 5) % 19 == 0) b.dot(x, y, h % 3 ? "." : "*", h % 2 ? 14 : 12); break;
        case ice: if (hash(x + f / 6, y - f / 3) % 17 == 0) b.dot(x, y, h % 2 ? "." : "*", 9); break;
        case light: case stones: case now: case minute: if (y < -5 && h % 37 == 0) b.dot(x, y, h % 5 ? "." : "+", (h / 7 + f / 9) % 9 ? l.skyInk : 15); break;
        case swamp: if (h % 23 == 0) b.dot(x, y, "'", 10); break;
        case sand: if ((y * 7 + x + f / 2) % 41 < 4 && h % 3) b.dot(x, y, "~", 6); break;
        case after: if (h % 71 == 0) b.dot(x, y, ".", (h / 9 + f / 14) % 6 ? 8 : 7); break;
        }
    }
    if (age == tuesday || age == castle || age == flood || age == neck || age == forest)
        for (int i = -4; i < 6; ++i) {
            static const std::vector<std::string> c[3] = {{"   .-~~-.", " .(``````)-.", "(___________)"}, {"    _.~._", " .-(`````)_", "(__________)"}, {"  .--.", ".(````)-."}};
            int span = 34, x = i * span + (f / (8 + (i & 3) * 3)) % span;
            b.stand(x, -21 + (int)(hash(i, 3) % 8), c[(i + 8) % 3], age == castle ? 15 : 15);
        }
    if (age == light) {
        // a small light, a little bigger every time you look
        int s = (f / 14) % 9;
        b.say(17 - s, -25 + s, "*", 15); b.say(18 - s, -26 + s, "`.'", 14);
        for (int i = 1; i < 4 + s; ++i) b.say(18 - s + i * 2, -26 + s - i, "'", i < 3 ? 14 : 12);
    }
    if (age == stones) b.stand(14, -17, {" .-.", "(  (", " `-'"}, 15);
    if (age == sun) {
        const double r = 15;
        int i = 0;
        for (int y = -40; y <= 2; ++y) {
            double d = r * r - (y + 14.) * (y + 14.);
            if (d < 0) continue;
            int half = (int)(std::sqrt(d) * 1.75);
            for (int x = -half; x <= half; ++x) {
                bool spot = !word.empty() && ((x + 200) * 3 + y * 11 + 900) % 61 < 40 && (y & 1);
                b.dot(x - 4, y, spot ? thread(word, i++) : (hash(x + f / 11, y) % 13 ? " " : "."), spot ? 12 : 15, 14);
            }
        }
    }
    if (age == after && !word.empty()) {
        // the word is the only constellation left
        int n = len(word), step = std::max(3, 30 / std::max(1, n)), i = 0;
        for (const auto& g : glyphs(word)) {
            int x = -17 + i * step, y = -16 + (int)(hash(i, 5) % 7) - 3;
            b.dot(x, y, g, (f / 6 + i * 5) % 23 < 2 ? 14 : 15);
            if (i + 1 < n) for (int k = 1; k < step; ++k) {
                int y2 = -16 + (int)(hash(i + 1, 5) % 7) - 3;
                b.dot(x + k, y + (int)std::lround((y2 - y) * (double)k / step), ".", 8);
            }
            ++i;
        }
    }
}

// What stands far off.
void far(Brush& b, int age, int f, const std::string& word) {
    if (age == hot) {
        for (int x0 : {-32, 34, 98, -96}) {
            for (int r = 0; r < 11; ++r) { b.say(x0 - r, -11 + r, "/", 0, 4); b.say(x0 + 5 + r, -11 + r, "\\", 0, 4); for (int x = x0 - r + 1; x < x0 + 5 + r; ++x) b.dot(x, -11 + r, hash(x, r) % 5 ? " " : ":", 4, 0); }
            for (int k = 0; k < 9; ++k) b.say(x0 + 2 + (int)(hash(k, 9) % 7) - 3 + (k * (f % 12)) / 12 - k / 2, -13 - (f / 2 + k * 2) % 9, k % 2 ? "o" : "*", k % 3 ? 14 : 15);
            for (int r = 0; r < 8; ++r) b.say(x0 + 1 + (r + f / 8) % 3, -11 + r, "%", 14, 12);
        }
    }
    if (age == ice) for (int x = b.p.x; x < b.p.x + b.p.w; ++x) {
        int top = -7 - (int)std::lround(4 * std::sin(x * .11) + 2 * std::sin(x * .37 + 2));
        for (int y = top; y < 0; ++y) b.dot(x, y, y == top ? (std::cos(x * .11) > 0 ? "\\" : "/") : hash(x, y) % 9 ? " " : "|", 9, y == top ? -1 : 11);
    }
    if (age == castle || age == stones || age == forest) for (int x = b.p.x; x < b.p.x + b.p.w; ++x) {
        int top = -4 - (int)std::lround(2 * std::sin(x * .08 + 1) + std::sin(x * .21));
        for (int y = top; y < 1; ++y) b.dot(x, y, hash(x, y) % 4 ? " " : "\"", age == stones ? 0 : 10, age == stones ? 8 : 2);
    }
    if (age == sand && !word.empty()) {
        // the word is a range of hills by now
        int n = len(word), w = std::max(4, 36 / std::max(4, n)), x0 = -2 - n * w / 2, i = 0;
        for (const auto& g : glyphs(upper(word))) {
            int lift = (int)(hash(i, 8) % 3);
            for (int r = 0; r < 10 + lift; ++r) for (int k = -r / 2 - 1; k <= r / 2 + 1; ++k) b.dot(x0 + i * w + w / 2 + k, -10 - lift + r, (r + k) & 1 ? " " : g, 14, i & 1 ? 4 : 12);
            ++i;
        }
    }
}

// The word as each age has it, and the thing it is on. Without a word the thing is there and blank.
void middle(Brush& b, int age, int f, const std::string& word) {
    const std::string W = upper(word);
    const int n = len(word);
    switch (age) {
    case hot: b.say(-14, 0, "~~ ~~~~ ~~", 14); break;
    case swamp: {
        for (int i = 0; i < 4; ++i) {
            int x = -19 + i * 5, h = 9 + (int)(hash(i, 2) % 6);
            for (int r = 1; r <= h; ++r) { b.dot(x, -r, r % 3 ? "|" : "=", 0); if (r > 2 && r % 3 == 0) { b.say(x - 2, -r - 1, "\\\\ //", 0); } }
            b.say(x - 1, -h - 1, "\\|/", 0);
        }
        int dx = (f / 2) % 70 - 40, dy = -14 + (int)std::lround(2 * std::sin(f * .13));
        b.say(dx, dy - 1, f % 4 < 2 ? "\\\\ //" : "== ==", 15); b.say(dx - 3, dy, "----==(o", 14);
        // the frogs say it
        b.stand(-10, 0, {" o__o", "(____)", "^^  ^^"}, 14, 0);
        if (!word.empty() && (f / 16) % 3) b.solid(-9 - n / 2, -5, " " + word + "? ", 0, 10);
        break;
    }
    case neck: case light: {
        // a very long animal, with the word down its neck
        static const char* const body[] = {"        .-~~~~~~-.", "      /          \\__", "     |              ~~~--.", "      \\  __   __  /", "       ||  | |  ||", "       ||  | |  ||"};
        int y = -6, sway = (f / 10) % 6 < 3 ? 0 : 1;
        for (int r = 0; r < 6; ++r) for (int k = 0; k < 18; ++k) if (r > 0 && r < 4 && k > 6 - (r == 2) && k < 18 - (r == 3)) b.dot(-19 + k, y + r, hash(k, r) % 5 ? " " : "o", 2, 10);
        for (int r = 0; r < 6; ++r) b.say(-19, y + r, body[r], 0, r > 0 && r < 4 ? 10 : -1);
        for (int r = 0; r < 13; ++r) {
            int x = -13 - (r > 9 ? sway : 0);
            b.solid(x, y - r, "|" + (word.empty() ? std::string(r % 3 ? " " : "o") : thread(W, r)) + "|", 0, 10);
        }
        b.solid(-18 - sway, y - 14, ".-----.", 0, 10); b.solid(-18 - sway, y - 13, "(_, o  )", 0, 10);
        if (age == light) b.solid(-20, y - 16, " oh look ", 0, 15);
        break;
    }
    case ice: {
        int w = std::max(11, n * 2 + 3);
        b.solid(-18, -8, "." + std::string(w, '_') + ".", 1, 11);
        for (int r = -7; r < 0; ++r) b.solid(-18, r, "|" + std::string(w, ' ') + "|", 1, 11);
        b.solid(-17, -4, centred(spaced(word, " "), w), 1, 11);
        b.say(-16, -6, "/", 15); b.say(-15, -7, "/", 15); b.say(-18 + w - 1, -2, "/", 15);
        b.stand(-15, -8, {"   __  _", " /`  `/ \\_", "(`````````o>", " |_|-|_|)"}, 6);      // something woolly on top
        break;
    }
    case stones: {
        int k = std::max(4, std::min(8, n)), step = std::max(3, 20 / k);
        auto g = glyphs(W);
        for (int i = 0; i < k; ++i) {
            int x = -19 + i * step, h = 4 + (int)(hash(i, 6) % 3);
            b.solid(x, -h, ".-", 0, 7);
            for (int r = 1; r < h; ++r) b.solid(x, -r, "  ", 0, 7);
            if (i < (int)g.size()) b.solid(x, -h + 1, g[i] + " ", 0, 7);
        }
        b.say(-14, -9, word.empty() ? "" : "(it's a name)", 13);
        break;
    }
    case castle: {
        b.stand(-19, 0, {"|~|_|~|     |~|_|~|", "|`````|~|_|~|`````|", "|``+``|`````|``+``|", "|`````|`````|`````|", "|`````|`.-.`|`````|", "|_____|_|`|_|_____|"}, 0, 8);
        b.say(-16, -7, "|", 0); b.say(-16, -8, "|", 0); b.say(-16, -9, "|", 0); b.say(-16, -10, "|", 0);
        if (word.empty()) { b.solid(-15, -10, f % 8 < 4 ? "~~~~>" : "~-~->", 15, 4); b.solid(-15, -9, "    ~", 15, 4); }
        else { b.solid(-15, -10, " " + W + (f % 8 < 4 ? " >" : " ~>"), 14, 4); b.solid(-15, -9, std::string(n + 2, ' ') + (f % 8 < 4 ? "~" : ""), 14, 4); }
        break;
    }
    case halt: {
        std::string t = word.empty() ? "      HALT" : W + " HALT";
        int w = std::max(14, len(t) + 2);
        b.solid(-19, -8, std::string(w, ' '), 15, 1); b.solid(-19, -7, centred(t, w), 15, 1); b.solid(-19, -6, std::string(w, ' '), 15, 1);
        for (int r = 1; r < 6; ++r) { b.dot(-18, -r, "|", 14); b.dot(-20 + w, -r, "|", 14); }
        b.stand(-19 + 3, 0, {"________", "|_|__|_|", "||    ||"}, 0);
        for (int x = b.p.x; x < b.p.x + b.p.w; ++x) if (ground(age, x) == 0) b.dot(x, 0, (x & 3) ? "=" : "#", 14);
        int tx = 90 - (f * 2) % 220;         // it does not stop
        b.stand(tx, 0, {"  __   ___", " |__|_|```|____ ______ ______", " |````````|`[]`|`[]`[]`|`[]`[]`|", "/|________|____|_______|_______|", " (O)(O)(O)(o)(o)(o)  (o)(o)  (o)"}, 15, 0);
        for (int k = 0; k < 6; ++k) b.say(tx + 3 + k * 4 + (f % 4), -6 - k / 2, k % 2 ? "O" : "o", 15);
        break;
    }
    case tuesday: {
        b.stand(-21, 0, {"  __________", " /``````````\\", "/____________\\", "|`__````__``|", "||__|``|__|`|", "|````__`````|", "|___|``|____|"}, 0, 14);
        for (int r = 1; r < 7; ++r) { b.dot(-5, -r, "|", 6); b.dot(5, -r, "|", 6); }
        for (int x = -4; x < 5; ++x) b.dot(x, -7, "-", 6);
        auto g = glyphs(W);
        static const int cloth[] = {4, 1, 5, 9, 12};
        for (int i = 0; i < 9; ++i) {
            bool blown = (f / 5 + i) % 7 == 0;
            int c = cloth[i % 5];
            b.dot(-4 + i, -6, i < (int)g.size() ? g[i] : " ", 15, c);
            b.dot(-4 + i + blown, -5, i % 3 ? " " : "v", 15, c);
            if (i % 3 == 1) b.dot(-4 + i + blown, -4, " ", 15, c);
        }
        break;
    }
    case now: case minute: {
        std::string t = word.empty() ? "          " : W + " STREET";
        b.solid(-19, -7, " " + t + " ", 0, 15);
        for (int r = 1; r < 7; ++r) b.dot(-17, -r, "|", 7);
        // a lamp, and a kettle that is nearly ready
        b.stand(-4, 0, {" _", "(_)", " |", " |", " |", " |", " |", " |", "_|_"}, 14);
        b.stand(-1, 0, {" _._", "(```)~", " \\_/"}, 0, 7);
        if (age == minute) for (int k = 0; k < 6; ++k) b.say(2 + (int)std::lround(std::sin(f * .3 + k)), -4 - k, word.empty() ? "~" : thread(word, k), 15);
        break;
    }
    case flood: {
        // the name went to a boat
        int bob = (f / 8) % 4 < 2 ? 0 : 1, y = -1 + bob;
        std::string t = word.empty() ? "        " : word;
        int w = std::max(12, len(t) + 4);
        b.solid(-18, y - 1, "\\" + std::string(w, '_') + "/", 15, 4);
        b.solid(-17, y, "\\" + centred(t, w - 2) + "/", 15, 4);
        for (int r = 2; r < 9; ++r) b.dot(-11, y - r, "|", 0);
        for (int r = 0; r < 6; ++r) b.solid(-10, y - 8 + r, std::string(r + 1, ' ') + "\\", 9, 15);
        b.say(-1, 1, "the roof is down here", 11);
        break;
    }
    case forest: {
        for (int i = 0; i < 3; ++i) {
            int x = -18 + i * 7, h = 9 + (int)(hash(i, 12) % 5);
            for (int r = 1; r < h; ++r) b.solid(x, -r, "||", 6, 0);
            for (int r = 0; r < 6; ++r) { int hw = 2 + (r < 3 ? r : 5 - r); for (int k = -hw; k <= hw + 1; ++k) b.dot(x + k, -h - 5 + r, (hash(x + k, r) + f / 20) % 3 ? "&" : "%", hash(k, r) % 4 ? 10 : 14, 2); }
        }
        // the birds have it for a song
        static const char* const bird = "(o>";
        for (int i = 0; i < 3; ++i) {
            int x = -15 + i * 7, y = -5 - i * 2;
            b.solid(x, y, bird, 15, 2);
            if (!word.empty() && (f / 9 + i * 2) % 6 < 3) b.solid(x + 3, y - 1, word + (i == 1 ? "?" : "!"), 0, 14);
        }
        break;
    }
    case sand: {
        // somebody new, who has found it difficult to pronounce
        b.stand(-13, 0, {" .oOo.", "(`o`o`)", " \\_`_/", "  Y Y"}, 14, 0);
        if (!word.empty() && (f / 20) % 3) b.solid(-10 - n, -6, " " + spaced(word, ".") + "? ", 0, 15);
        break;
    }
    case sun: break;
    case after: break;
    }
}

// The rest of the place, out past the middle.
void outskirts(Brush& b, int age, int f, const std::string& word) {
    Picture& p = b.p;
    auto g = [&](int x) { return ground(age, x); };
    switch (age) {
    case swamp: along(p, 11, 1, [&](int x, int h) { for (int r = 1; r < 7 + h % 7; ++r) { b.dot(x, g(x) - r, r % 3 ? "|" : "=", 0); if (r % 3 == 0) b.say(x - 2, g(x) - r - 1, "\\\\ //", 0); } }); break;
    case neck: case light: along(p, 30, 1, [&](int x, int) { b.stand(x, g(x + 4), {"  \\\\|//", "  --*--", "    |", "    |", "    |", "   /|\\"}, 0); });
        along(p, 47, 7, [&](int x, int h) { int dy = (f / 5 + h) % 6 < 3 ? 0 : 1; b.say(x + (f + h) % 50, -17 - h % 6 + dy, dy ? "/^v^\\" : "\\_v_/", 15); }); break;
    case ice: along(p, 25, 1, [&](int x, int) { b.stand(x, g(x + 3), {"   /\\", "  /``\\", " /____\\", "   ||"}, 9, 15); }); break;
    case stones: along(p, 17, 1, [&](int x, int h) { b.stand(x, g(x + 1), h % 3 ? std::vector<std::string>{".-.", "|`|", "|`|"} : std::vector<std::string>{"._____.", "|`|`|`|", "|`|`|`|"}, 0, 7); }); break;
    case castle: along(p, 21, 1, [&](int x, int h) { if (h % 2) b.stand(x, g(x + 3), {"  /\\", " /``\\", "/____\\", "|`[]`|"}, 0, 14); else b.stand(x, g(x + 2), {" @@@", "@@@@@", " @@@", "  |"}, 2); }); break;
    case halt: along(p, 26, 1, [&](int x, int) { b.say(x, g(x) - 6, "-+-+-", 14); for (int r = 1; r < 6; ++r) b.dot(x + 2, g(x + 2) - r, "|", 14); }); break;
    case tuesday: along(p, 24, 1, [&](int x, int h) { if (h % 3) b.stand(x, g(x + 5), {"   _______", "  /```````\\", " /_________\\", " |`[]``[]`|", " |___||___|"}, 0, h % 2 ? 13 : 15); else b.stand(x, g(x + 2), {" ooo", "ooooo", " ooo", "  |"}, 2, 10); }); break;
    case now: case minute: along(p, 22, 1, [&](int x, int h) { int hh = 6 + h % 9, w = 9; for (int r = 1; r <= hh; ++r) for (int k = 0; k < w; ++k) b.dot(x + k, g(x) - r, k % 3 == 1 && r % 2 == 0 && hash(x + k, r + (f / 40)) % 3 ? "#" : " ", 14, 8); }); break;
    case flood: along(p, 28, 1, [&](int x, int) { b.stand(x, 0, {"  __[]_", " /`````\\"}, 0, 14); });
        along(p, 37, 4, [&](int x, int h) { b.say(x + (f / 4 + h) % 30, 4 + h % 5, "><(((o>", 11); }); break;
    case forest: along(p, 12, 1, [&](int x, int h) { int hh = 7 + h % 6; for (int r = 1; r < hh; ++r) b.solid(x, g(x) - r, "||", 6, 0); for (int r = 0; r < 5; ++r) for (int k = -4 + std::abs(r - 2); k <= 5 - std::abs(r - 2); ++k) b.dot(x + k, g(x) - hh - 4 + r, hash(x + k, r) % 3 ? "&" : "%", 10, 2); }); break;
    case sand: along(p, 33, 1, [&](int x, int) { b.stand(x, g(x + 2), {" .o.", "( o )", " Y Y"}, 0, 12); }); break;
    case sun: along(p, 19, 1, [&](int x, int) { b.stand(x, g(x), {"|", "|_", "| |"}, 0); }); break;
    default: break;
    }
}

// Overhead and underfoot, so that a window has something to find wherever it is put.
void aboveAndBelow(Brush& b, int age, int f, const std::string& word) {
    const std::string W = upper(word);
    const int n = len(word);
    auto art = [&](int x, int y, const std::vector<std::string>& rows, int fg, int bg = -1) { b.stand(x, y + (int)rows.size(), rows, fg, bg); };
    const int bob = (f / 9) % 4 < 2 ? 0 : 1;
    switch (age) {
    case hot:
        // the moon was very near in those days
        for (int r = 0; r < 11; ++r) { int hw = (int)(9.5 * std::sqrt(std::max(0., 1 - (r - 5) * (r - 5) / 30.))); for (int k = -hw * 2 + hw / 3; k <= hw * 2 - hw / 3; ++k) b.dot(-14 + k, -29 + r, hash(k, r) % 9 ? " " : "o", 8, 7); }
        for (int i = 0; i < 5; ++i) { int x = -36 + i * 17, y = 5 + (int)(hash(i, 2) % 10); for (int k = 0; k < 12; ++k) b.dot(x + k, y + (int)std::lround(std::sin(k * .6 + f * .08)), " ", 14, k % 3 ? 12 : 14); }
        break;
    case swamp:
        art(-35, 5, {"  .-~~~~~-.", " /`````````\\___", "(``o````````___>", " \\_________/", "   ^^   ^^"}, 0, 2);
        art(12, 7, {"~~\\__/~~\\__/~~\\__(:"}, 10);
        art(16, -26, {"\\\\  //", "-=::=-o", "//  \\\\"}, 14); art(-34, -22, {"\\\\ //", "-=:=-o"}, 15);
        break;
    case neck: case light:
        art(-36, 6, {"  _.-._.-._.-._", " (_( )( )( )( )>==-", "   /|  /|  /|  /|"}, 15, 0);
        art(14, 9, {"  .---.", " ( ` ` )", "(_______)"}, 15, 0); b.say(15, 8, "somebody asleep", 10);
        art(8, -29, {"  __        __", "    \\__  __/", "       \\/", "       v"}, age == light ? 11 : 0);
        if (age == neck) { art(24, -9, {"  .--.", " ( o  )====.", "  |  |~~~~  \\_", "  |  |", " ^^  ^^"}, 0, 14); }
        break;
    case ice:
        for (int x = -40; x < 60; ++x) for (int k = 0; k < 3; ++k) if (hash(x, k) % 3) b.dot(x, -27 + k * 2 + (int)std::lround(2 * std::sin(x * .13 + f * .05 + k)), "|", k ? 10 : 11);
        art(-33, 6, {"    .-~~~~~~~~~~-.", "  .'``````````````'.", " (``````-.-```zzz```)", "  `~~~~~~~~~~~~~~~~`"}, 0, 7);
        art(14, 10, {".-------------.", "|`do`not`wake`|", "'-------------'"}, 9, 15);
        break;
    case stones:
        art(-34, 5, {".-----------------.", "|`````___`````````|", "|````(o`o)```oOo``|", "|`/|`_|=|_`|\\`````|", "'-----------------'"}, 14, 0);
        if (!word.empty()) b.solid(-33 + std::max(0, 8 - n), 9, "o" + spaced(word, "o") + "o", 15, 0);
        art(16, 8, {" ___", "(___)", "\\```/", " \\_/"}, 6, 0);
        art(-34, -27, {"  *", "   `.", "     `*", "      .`", "  *--*"}, 13);
        break;
    case castle:
        art(-36, 5, {"._______________________.", "|``___``````````````````|", "|`|###|`````o```````____|", "|`|###|````/|\\`````|bed_|", "|`|###|____/`\\_____|__|_|"}, 7, 0);
        b.solid(-22, 3, " it's not damp, it's old ", 0, 15);
        art(15, -28, {"   __/\\___", " <_  o    ~~~~~~>", "   \\/~\\/\\/"}, 4);  art(28, -20, {"v   v", "  v"}, 0);
        art(14, 8, {".---------.", "|`$`$`$`$`|", "'---------'"}, 14, 0);
        break;
    case halt: {
        std::string t = word.empty() ? "         " : W;
        int x = 12, y = -28 + bob;
        art(x, y, {"   .-~~~~~~~-.", " .'```````````'.", "(```````````````)", " '.```````````.'", "   '-._____.-'", "      \\   /", "      |___|", "      |_o_|"}, 4, 14);
        b.solid(x + 8 - len(t) / 2, y + 2, t, 4, 14);
        art(-36, 5, {".__________________________.", "|`the`left`luggage`office``|", "|``___`````______`````__```|", "|`|_=_|```|__==__|```(__)``|", "'--------------------------'"}, 14, 0);
        art(14, 9, {"~~~o", "  ~~~~o"}, 6);
        break;
    }
    case tuesday:
        art(-38 + (f / 3) % 110, -27, {"        __", " ___\\__/ _\\____", "<_____________/_)-"}, 15); 
        for (int k = 0; k < 30; ++k) b.dot(-39 + (f / 3) % 110 - k, -25, k % 3 ? "-" : " ", 15);
        art(-34, 5, {" _________________", "|`jam`|`jam`|`jam`|", "|_____|_____|_____|", "|`jam`|`???`|`jam`|", "|_____|_____|_____|"}, 0, 7);
        art(13, 6, {" .-~~-.", "(`-``-`)", " `.oo.'~~", "  m  m"}, 0, 10); b.say(12, 11, "it was his tuesday too.", 0);
        break;
    case now: case minute: {
        art(15, -28, {"   .-~~~-.", "  /` o````\\", " |`````o```|", "  \\```o```/", "   '-...-'"}, 8, 7);
        int px = -40 + (f / 4 + (age == minute ? 38 : 0)) % 90;
        b.say(px, -20, "--==|>", 7); if (f % 12 < 3) b.dot(px + 6, -20, "*", 12);
        // the last train under the street
        for (int y = 6; y < 12; ++y) for (int x = -44; x < 60; ++x) b.dot(x, y, y == 6 || y == 11 ? "=" : " ", 7, 0);
        int tx = 60 - (f + (age == minute ? 60 : 0)) % 150;
        std::string to = word.empty() ? "          " : W;
        b.solid(tx, 7, "." + std::string(38, '-') + ".", 15, 4); b.solid(tx, 8, "|[ ][ ][ ][]  " + centred(to, 12) + " [][ ][ ]|", 15, 4); b.solid(tx, 9, "|" + std::string(38, '_') + "|", 15, 4); b.solid(tx, 10, "  (o)(o)                    (o)(o)  ", 7, 0);
        break;
    }
    case flood:
        // last tuesday is still down there
        art(-34, 4, {"  __________", " /``````````\\", "/____________\\", "|`__````__```|", "||o>|``|__|``|", "|____________|"}, 9, 1);
        if (!word.empty()) { b.solid(-16, 6, " " + W + " STREET ", 1, 9); for (int r = 7; r < 11; ++r) b.dot(-14, r, "|", 9); }
        art(10 + (f / 6) % 16, 7, {"      ___", " \\  .'```'-.", "  >(```````o)", " /  '-.__.-'"}, 11); 
        art(-30, -26 + bob, {"  _   _", " / \\_/ \\", "    v"}, 15); art(20, -22 - bob, {" _   _", "/ \\_/ \\"}, 15);
        break;
    case forest:
        art(-34, 5, {"_|__|___|__|___|_", "|___|__|``|__|__|", "_|__|_|``o`|_|__|", "|___|__|``|__|__|"}, 0, 7); b.solid(-16, 6, "a kettle, once", 14, 0);
        art(14, 6, {"\\ | / \\ |  /", " \\|/   \\| /", "  '.   .'", "    '.'"}, 10);
        art(13, -27 + bob, {" .-.   .-.", "( o )v( o )", " `-.\\|/.-'", "  ( )|( )", "   ~ ' ~"}, 5, 10);
        break;
    case sand:
        for (int r = 0; r < 7; ++r) { int hw = (int)(6 * std::sqrt(std::max(0., 1 - (r - 3) * (r - 3) / 12.))); for (int k = -hw * 2 + 1; k < hw * 2; ++k) b.dot(20 + k, -28 + r, hash(k, r + 40) % 11 ? " " : "o", 14, 15); }
        art(-35, 5, {"         |\\", "         | \\", " ________|__\\____", " \\``````````````/", "  \\____________/"}, 15, 4);
        if (!word.empty()) b.solid(-27, 8, word, 15, 4);
        art(14, 8, {"#=#=#=#=#=#=#", "it was a train"}, 14);
        break;
    case sun:
        art(-34, 6, {" .  .   .  .", "~~~~~~~~~~~~~~", "  the last of", "  the sea"}, 14); art(12, 8, {"please switch", "off the lights"}, 14);
        break;
    default: break;
    }
}

}  // namespace

int ages() { return kAges; }
const char* ageName(int a) { return kLooks[a].name; }
const char* ageId(int a) { return kLooks[a].id; }
int nowAge() { return now; }
const char* catSays(int a) { return kLooks[a].cat; }
int ageOf(const std::string& id) {
    for (int i = 0; i < kAges; ++i) if (id == kLooks[i].id) return i;
    if (id.empty() || id.find_first_not_of("0123456789") != std::string::npos) return -1;
    int n = std::atoi(id.c_str());
    return n < kAges ? n : -1;
}

int ground(int age, int x) {
    int out = std::max(0, std::max(-21 - x, x - 22));          // level by the stone
    double k = std::min(1., out / 14.) * kLooks[age].hills;
    return (int)std::lround(k * (-2.2 * std::sin(x * .07 + .4) - 1.6 * std::sin(x * .031) ));
}

const Left* knownAt(const std::vector<Left>& left, int age) {
    const Left* best = nullptr;
    for (const auto& l : left) if (l.age < age && (!best || l.age >= best->age)) best = &l;
    return best;
}

void paint(Picture& p, int age, int f, const std::vector<Left>& left) {
    const Look& l = kLooks[age];
    Brush b {p};
    const Left* known = knownAt(left, age);
    const std::string word = known ? known->word : "";
    for (auto& c : p.cells) c = Cell {" ", l.skyInk, l.sky};
    sky(b, age, f, word);
    far(b, age, f, word);
    for (int x = p.x; x < p.x + p.w; ++x) {
        int g = ground(age, x);
        if (age == after) { if (x >= kStone - 6 && x < kStone + 15) b.dot(x, 0, "-", 8); continue; }
        for (int y = std::max(p.y, g); y < p.y + p.h; ++y) {
            const char* s = kSoil[l.soil];
            char ch[2] = {s[hash(x, y) % 8], 0};
            b.dot(x, y, y == g ? (age == flood ? ((x + f / 4) % 5 ? "~" : "-") : hash(x, 1) % 3 ? "_" : "\"") : ch, y == g ? l.edge : l.earthInk, l.earth);
        }
    }
    outskirts(b, age, f, word);
    aboveAndBelow(b, age, f, word);
    middle(b, age, f, word);
    // Under the ground is everything left before, the oldest deepest, coming apart as it goes down.
    if (age != after && age != hot) for (const auto& w : left) {
        if (w.age >= age) continue;
        int down = age - w.age, y = ground(age, w.x) + 2 + down, i = 0;
        for (const auto& c : glyphs(w.word)) {
            int gap = 1 + std::min(2, down / 4);
            b.dot(w.x + 8 - len(w.word) * gap / 2 + i * gap, y + (down > 3 ? (int)(hash(i, down) % 2) : 0), c, 15, 0);
            ++i;
        }
    }
    // What was left in this very age is still standing where it was put.
    for (const auto& w : left) if (w.age == age) {
        int n = len(w.word), x = w.x - n / 2 - 1, y = ground(age, w.x);
        b.dot(w.x, y - 1, "|", 15); b.solid(x, y - 2, " " + w.word + " ", 0, 15);
    }
    b.stand(kStone, 0, {"  ______", " /``````\\", "/________\\"}, 0, age == after || age == now || age == minute ? 8 : 7);
}

// Where n cells round the middle x begin, so that all of them are in the picture.
static int within(const Picture& p, int x, int n) { return std::max(p.x, std::min(p.x + p.w - n, x - n / 2)); }

void paintBeings(Picture& p, int age, int f, const std::vector<Waiting>& waiting, bool cat, const std::string& line) {
    Brush b {p};
    if (cat) {
        b.solid(kStone + 1, -6, " /ᐠ｡ﻌ｡ᐟ\\", 15, 0);
        b.solid(kStone + 1, -5, "(       )", 15, 0);
        b.solid(kStone + 2, -4, "\\_____/", 15, 0);
        b.say(kStone + 10, -5, (f / 12) % 5 ? "──" : "─'", 15);
        if (!line.empty() && p.at(kStone + 5, -6)) b.solid(within(p, kStone + 5, len(line) + 2), -8, " " + line + " ", 15, 0);
    }
    for (const auto& w : waiting) {
        if (w.age != age) continue;
        int y = ground(age, w.x + 3), ink = w.who == wob ? 14 : 13;
        bool step = w.walking && (f / 3) % 2;
        std::vector<std::string> legs = step ? std::vector<std::string>{"   │", "   │╲", "  ╱│ ╲"} : std::vector<std::string>{"   │", "  ╱│╲", " ╱ │ ╲"};
        const char* eyes = (f + w.x * 3) % 47 < 2 ? "│-└─┘-│" : "│◕└─┘◕│";
        std::vector<std::string> head = {"╭─╮ ╭─╮", eyes, "│  ◡  │", "└─────┘"};
        for (int r = 0; r < 4; ++r) {
            int x = w.x;
            for (const auto& g : glyphs(head[r])) { if (r || x != w.x + 3) b.dot(x, y - 7 + r, g, ink, 0); ++x; }
        }
        for (int r = 0; r < 3; ++r) { int x = w.x; for (const auto& g : glyphs(legs[r])) { if (g != " ") b.dot(x, y - 3 + r, g, p.at(x, y - 3 + r) && p.at(x, y - 3 + r)->bg < 2 ? ink : 0); ++x; } }
        if (!w.says.empty() && p.at(w.x + 3, y - 5)) {        // the words are read where the face is seen
            b.solid(within(p, w.x + 3, len(w.says) + 2), y - 9, " " + w.says + " ", 0, ink);
        }
    }
}

}  // namespace when
