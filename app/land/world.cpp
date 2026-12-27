// The grid of blocks, and the pieces that are put on it.
#include "land.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <sstream>

namespace land {
namespace {

const char* const kPieces =
#include "pieces.inc"
;
const char* const kWorlds =
#include "worlds.inc"
;
const char* const kNames[kBlocks] = {"air", "grass", "moss", "dirt", "stone", "ore", "wood", "leaves", "pine", "brick", "plank", "glass", "sand", "snow", "path", "cloth", "words", "lamp", "cloud", "water"};
const char kLetters[] = ".gmdsowlpbkanitcT*";              // in the order of the names

using Args = std::map<std::string, std::string>;

unsigned scramble(int a, int b, int c = 0) {
    unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u + (unsigned)c * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
float chance(int a, int b, int c = 0) { return (scramble(a, b, c) & 0xFFFFFF) / float(0x1000000); }
float smooth(float x, float y, int seed) {
    const int i = (int)std::floor(x), j = (int)std::floor(y);
    float u = x - i, v = y - j;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    return (chance(i, j, seed) * (1 - u) + chance(i + 1, j, seed) * u) * (1 - v) + (chance(i, j + 1, seed) * (1 - u) + chance(i + 1, j + 1, seed) * u) * v;
}

struct Drawing { std::vector<std::vector<std::string>> layers; };

const std::map<std::string, Drawing>& drawings() {
    static const std::map<std::string, Drawing> all = [] {
        std::map<std::string, Drawing> out;
        std::istringstream in(kPieces);
        std::string line;
        Drawing* d = nullptr;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            if (line.rfind("piece ", 0) == 0) { d = &out[line.substr(6)]; d->layers.push_back({}); }
            else if (!d) continue;
            else if (line == "layer") d->layers.push_back({});
            else if (line.rfind("again ", 0) == 0) { const auto last = d->layers.back(); for (int n = std::atoi(line.c_str() + 6); n > 0; --n) d->layers.push_back(last); }
            else d->layers.back().push_back(line);
        }
        return out;
    }();
    return all;
}

struct Maker { const char* takes; std::string (*make)(World&, const Args&); };

int num(const Args& a, const char* k, int d) { auto i = a.find(k); return i == a.end() ? d : std::atoi(i->second.c_str()); }
std::string str(const Args& a, const char* k, const char* d = "") { auto i = a.find(k); return i == a.end() ? d : i->second; }

bool tree(int b) { return b == wood || b == leaves || b == pine || b == cloud || b == lamp; }

// One column of ground to a height: what grows on it on top, earth, then stone with a little ore.
void column(World& w, int x, int y, int h, int skin) {
    for (int z = 0; z <= h; ++z)
        w.set(x, y, z, z == h ? skin : z > h - 3 ? dirt : chance(x, y, z) < .06f ? ore : stone);
}
int skinAt(World& w, int x, int y) {
    const int t = w.top(x, y), b = t < 0 ? air : w.at(x, y, t);
    return b == air || b == water ? grass : b;
}

std::string makeGround(World& w, const Args& a) {
    const int W = num(a, "w", 96), D = num(a, "d", 96), h = num(a, "h", 6), skin = blockOf(str(a, "of", "grass"));
    if (W < 4 || D < 4 || W > 256 || D > 256 || h < 0 || h > 40) return "ground is w and d from 4 to 256, h from 0 to 40";
    if (skin <= 0) return "of is a block: " + str(a, "of");
    w.X = W; w.Y = D; w.Z = 64; w.sea = -1;
    w.grid.assign((size_t)W * D * w.Z, air);
    for (int y = 0; y < D; ++y) for (int x = 0; x < W; ++x)
        column(w, x, y, h, skin == grass && smooth(x / 9.f, y / 9.f, 3) > .56f ? moss : skin);
    return "";
}
std::string makeSea(World& w, const Args& a) { w.sea = num(a, "h", 4); return ""; }

void rise(World& w, int cx, int cy, int r, const std::function<float(float)>& height, int skin) {
    for (int y = cy - r - 2; y <= cy + r + 2; ++y) for (int x = cx - r - 2; x <= cx + r + 2; ++x) {
        const float d = std::sqrt(float((x - cx) * (x - cx) + (y - cy) * (y - cy))) + (smooth(x / 4.f, y / 4.f, 11) - .5f) * 3;
        if (x < 0 || y < 0 || x >= w.X || y >= w.Y || d >= r) continue;
        const int t = w.top(x, y), h = std::min(w.Z - 12, t + (int)std::lround(height(d / r)));
        const int s = skin ? skin : skinAt(w, x, y);
        if (t < 0 || h == t) continue;
        for (int z = std::max(0, h + 1); z <= t; ++z) w.set(x, y, z, air);
        column(w, x, y, std::max(0, h), s);
    }
}
std::string makeHill(World& w, const Args& a) {
    const int r = num(a, "r", 12), h = num(a, "h", 8);
    if (r < 2 || r > 80 || h < 1 || h > 40) return "hill is r from 2 to 80, h from 1 to 40";
    rise(w, num(a, "x", w.X / 2), num(a, "y", w.Y / 2), r, [h](float u) { return h * (1 - u * u) * (1 - .35f * u); }, 0);
    return "";
}
std::string makeDip(World& w, const Args& a) {
    const int h = num(a, "h", 4);
    rise(w, num(a, "x", w.X / 2), num(a, "y", w.Y / 2), num(a, "r", 10), [h](float u) { return -h * (1 - u * u); }, sand);
    return "";
}
std::string makeSpeak(World& w, const Args& a) {
    const int h = num(a, "h", 12);
    w.text = str(a, "text", "up we go ");
    rise(w, num(a, "x", w.X / 2), num(a, "y", w.Y / 2), num(a, "r", 14), [h](float u) { return std::ceil(h * (1 - u) / 2) * 2; }, 0);
    const int cx = num(a, "x", w.X / 2), cy = num(a, "y", w.Y / 2), r = num(a, "r", 14) + 2;
    for (int y = cy - r; y <= cy + r; ++y) for (int x = cx - r; x <= cx + r; ++x) {      // every step that shows is made of letters
        const int t = w.top(x, y);
        int low = t;
        for (int k = 0; k < 4; ++k) low = std::min(low, w.top(x + (k == 0) - (k == 1), y + (k == 2) - (k == 3)));
        for (int z = std::max(1, low + 1); z < t; ++z) w.set(x, y, z, words);
    }
    return "";
}
std::string makeHills(World& w, const Args& a) {
    for (int n = num(a, "n", 6), h = num(a, "h", 4), i = 0; i < n; ++i) {
        const int r = 6 + scramble(i, 5) % 9, up = 1 + scramble(i, 6) % std::max(1, h);
        rise(w, scramble(i, 7) % w.X, scramble(i, 8) % w.Y, r, [up](float u) { return up * (1 - u * u); }, 0);
    }
    return "";
}

// Along the points of to=x,y;x,y from x, y: f(x, y) once a step.
std::string along(World& w, const Args& a, const std::function<void(int, int)>& f) {
    float x = num(a, "x", 0), y = num(a, "y", w.Y / 2);
    std::istringstream in(str(a, "to"));
    std::string at;
    bool any = false;
    while (std::getline(in, at, ';')) {
        const size_t c = at.find(',');
        if (c == std::string::npos) return "to is x,y or x,y;x,y";
        const float tx = std::atoi(at.c_str()), ty = std::atoi(at.c_str() + c + 1);
        const int n = std::max(1, (int)std::ceil(std::max(std::fabs(tx - x), std::fabs(ty - y)) * 2));
        for (int i = 0; i <= n; ++i) f((int)std::lround(x + (tx - x) * i / n), (int)std::lround(y + (ty - y) * i / n));
        x = tx; y = ty; any = true;
    }
    return any ? "" : "to is x,y or x,y;x,y";
}
std::string makePath(World& w, const Args& a) {
    const int wide = std::max(1, num(a, "wide", 2)), b = blockOf(str(a, "of", "path"));
    if (b <= 0) return "of is a block: " + str(a, "of");
    return along(w, a, [&](int x, int y) {
        for (int j = 0; j < wide; ++j) for (int i = 0; i < wide; ++i) { const int px = x + i - wide / 2, py = y + j - wide / 2, t = w.top(px, py); if (t >= 0) w.set(px, py, t, b); }
    });
}
std::string makeStrip(World& w, const Args& a) {             // ground one block thin, over nothing, with a hole or two
    const int z = num(a, "z", std::max(1, w.top(num(a, "x", 0) - 1, num(a, "y", w.Y / 2))));
    return along(w, a, [&](int x, int y) { if (chance(x, y, 21) > .12f) w.set(x, y, z, grass); if (chance(x, y, 22) > .75f) w.set(x, y, z - 1, dirt); });
}
std::string makeCut(World& w, const Args& a) {               // nothing from x on, and what is left hangs in the air
    const int x0 = num(a, "x", w.X * 3 / 4);
    for (int y = 0; y < w.Y; ++y) for (int x = 0; x < w.X; ++x) {
        const int rag = (int)(smooth(y / 3.f, 0, 31) * 6) - 3, t = w.top(x, y);
        const float in = std::min({float(x + 4), float(x0 + rag - x), float(y + 4), float(w.Y + 3 - y)});
        const int deep = (int)(in * .8f + smooth(x / 4.f, y / 4.f, 33) * 5);
        for (int z = 0; z < w.Z; ++z) if (in <= 0 || z < t - deep) w.set(x, y, z, air);
    }
    return "";
}
std::string makeCrumbs(World& w, const Args& a) {
    const int cx = num(a, "x", w.X - 10), cy = num(a, "y", w.Y / 2), r = std::max(2, num(a, "r", 12)), z0 = num(a, "z", 13);
    for (int i = 0; i < num(a, "n", 20); ++i) {
        const int x = cx + (int)(scramble(i, 41) % (2 * r)) - r, y = cy + (int)(scramble(i, 42) % (2 * r)) - r, z = z0 + (int)(scramble(i, 43) % 14) - 7;
        if (std::abs(y - cy) < 3 && std::abs(z - z0) < 7) continue;
        const int kind[] = {grass, dirt, stone, moss};
        w.set(x, y, z, kind[i % 4]);
        if (i % 3 == 0) w.set(x, y, z - 1, dirt);
    }
    return "";
}
std::string stand(World& w, const Drawing& d, const Args& a, bool checked);
std::string makeTrees(World& w, const Args& a) {
    const auto d = drawings().find(str(a, "of", "tree"));
    if (d == drawings().end()) return "of is a piece that is drawn: " + str(a, "of");
    const int cx = num(a, "x", w.X / 2), cy = num(a, "y", w.Y / 2), r = std::max(2, num(a, "r", 10));
    std::vector<std::pair<int, int>> put;
    for (int i = 0; i < 400 && (int)put.size() < num(a, "n", 8); ++i) {
        const int x = cx + (int)(scramble(i, cx, 51) % (2 * r)) - r, y = cy + (int)(scramble(i, cy, 52) % (2 * r)) - r, t = w.top(x, y);
        const bool near = std::any_of(put.begin(), put.end(), [&](const std::pair<int, int>& p) { return std::abs(p.first - x) + std::abs(p.second - y) < 5; });
        bool clear = t > w.sea && !near;
        for (int j = -3; j <= 3 && clear; ++j) for (int k = -3; k <= 3; ++k) { const int b = w.at(x + k, y + j, w.top(x + k, y + j)); if (b == path || b == plank || b == brick) clear = false; }
        if (!clear) continue;
        put.push_back({x, y});
        stand(w, d->second, {{"x", std::to_string(x)}, {"y", std::to_string(y)}}, false);
    }
    return "";
}
std::string makeClouds(World& w, const Args& a) {
    const int z = std::min(w.Z - 1, num(a, "h", 34));
    for (int i = 0; i < num(a, "n", 6); ++i) {
        const int cx = scramble(i, 61) % w.X, cy = scramble(i, 62) % w.Y, sx = 5 + scramble(i, 63) % 8, sy = 3 + scramble(i, 64) % 4;
        for (int y = 0; y < sy; ++y) for (int x = 0; x < sx; ++x) w.set(cx + x, cy + y, z, cloud);
        for (int y = 1; y < sy - 1; ++y) for (int x = 2; x < sx - 2; ++x) w.set(cx + x, cy + y, z + 1, cloud);
    }
    return "";
}
std::string makeSign(World& w, const Args& a) {
    const int x = num(a, "x", 0), y = num(a, "y", 0), t = w.top(x, y);
    if (t < 0) return "there is no ground at x, y";
    w.set(x, y, t + 1, wood); w.set(x, y, t + 2, wood);
    w.labels.push_back({{x + .5f, y + .5f, t + 3.6f}, str(a, "text", "HERE")});
    return "";
}
std::string makeBox(World& w, const Args& a) {
    const int b = blockOf(str(a, "of", "stone")), x = num(a, "x", 0), y = num(a, "y", 0), z = num(a, "z", w.top(x, y) + 1);
    if (b < 0) return "of is a block: " + str(a, "of");
    for (int k = 0; k < num(a, "h", 1); ++k) for (int j = 0; j < num(a, "d", 1); ++j) for (int i = 0; i < num(a, "w", 1); ++i) w.set(x + i, y + j, z + k, b);
    return "";
}

const std::map<std::string, Maker>& makers() {
    static const std::map<std::string, Maker> all = {
        {"ground", {"w d h of", makeGround}}, {"sea", {"h", makeSea}}, {"hill", {"x y r h", makeHill}}, {"dip", {"x y r h", makeDip}},
        {"hills", {"n h", makeHills}}, {"speak", {"x y r h text", makeSpeak}}, {"path", {"x y to wide of", makePath}}, {"strip", {"x y z to", makeStrip}},
        {"cut", {"x", makeCut}}, {"crumbs", {"x y z r n", makeCrumbs}}, {"trees", {"x y r n of", makeTrees}}, {"clouds", {"n h", makeClouds}},
        {"sign", {"x y text", makeSign}}, {"box", {"x y z w d h of", makeBox}},
    };
    return all;
}

std::string stand(World& w, const Drawing& d, const Args& a, bool checked) {
    const int turn = ((num(a, "turn", 0) % 4) + 4) % 4, cx = num(a, "x", w.X / 2), cy = num(a, "y", w.Y / 2);
    int deep = 0, wide = 0;
    for (const auto& l : d.layers) { deep = std::max(deep, (int)l.size()); for (const auto& r : l) wide = std::max(wide, (int)r.size()); }
    // The rows of a drawing run from the far side to the near one.
    auto spot = [&](int row, int col, int& x, int& y) {
        const int u = col - wide / 2, v = (deep - 1) / 2 - row;
        x = cx + (turn == 0 ? u : turn == 1 ? -v : turn == 2 ? -u : v);
        y = cy + (turn == 0 ? v : turn == 1 ? u : turn == 2 ? -v : -u);
    };
    int base = -1;
    bool off = false;
    for (int r = 0; r < (int)d.layers[0].size(); ++r) for (int c = 0; c < (int)d.layers[0][r].size(); ++c) {
        if (d.layers[0][r][c] == '.') continue;
        int x, y;
        spot(r, c, x, y);
        if (x < 0 || y < 0 || x >= w.X || y >= w.Y) off = true;
        base = std::max(base, w.top(x, y));
    }
    if (checked && off) return "that is over the edge of the ground (x to " + std::to_string(w.X) + ", y to " + std::to_string(w.Y) + ")";
    if (checked && base < 0 && !a.count("z")) return "there is no ground there: say z=";
    const int z0 = num(a, "z", base + 1);
    for (size_t k = 0; k < d.layers.size(); ++k) for (int r = 0; r < (int)d.layers[k].size(); ++r) for (int c = 0; c < (int)d.layers[k][r].size(); ++c) {
        const char* l = std::strchr(kLetters, d.layers[k][r][c]);
        if (!l || l == kLetters) continue;
        // A short layer is drawn in the middle of the piece.
        int x, y;
        spot(r + (deep - (int)d.layers[k].size()) / 2, c, x, y);
        const int b = (int)(l - kLetters);
        w.set(x, y, z0 + (int)k, b);
        if (k == 0) for (int z = z0 - 1; z > w.top(x, y) && z >= 0 && w.at(x, y, z) == air && z > z0 - 6; --z) w.set(x, y, z, b);      // down to the slope
    }
    return "";
}

// "name key=value key="two words"".
std::string split(const std::string& line, std::string& name, Args& a) {
    size_t i = 0;
    auto word = [&] {
        std::string s;
        while (i < line.size() && line[i] == ' ') ++i;
        for (bool in = false; i < line.size() && (in || line[i] != ' '); ++i) { if (line[i] == '"') in = !in; else s += line[i]; }
        return s;
    };
    name = word();
    for (std::string s; !(s = word()).empty();) {
        const size_t e = s.find('=');
        if (e == std::string::npos) return "\"" + s + "\" is not key=value";
        a[s.substr(0, e)] = s.substr(e + 1);
    }
    return "";
}

std::string play(World& w, const std::string& line) {
    std::string name;
    Args a;
    const std::string wrong = split(line, name, a);
    if (!wrong.empty()) return wrong;
    const auto m = makers().find(name);
    const auto d = drawings().find(name);
    if (m == makers().end() && d == drawings().end()) return "no piece called " + name + " (land_pieces lists them)";
    const std::string takes = " " + (m != makers().end() ? std::string(m->second.takes) : std::string("x y z turn")) + " ";
    for (const auto& kv : a) if (takes.find(" " + kv.first + " ") == std::string::npos) return name + " does not know " + kv.first + "= (it takes" + takes.substr(0, takes.size() - 1) + ")";
    if (w.grid.empty() && name != "ground") return "a world begins with ground";
    return m != makers().end() ? m->second.make(w, a) : stand(w, d->second, a, true);
}

void findLamps(World& w) {
    w.lamps.clear();
    for (int z = 0; z < w.Z; ++z) for (int y = 0; y < w.Y; ++y) for (int x = 0; x < w.X; ++x) if (w.at(x, y, z) == lamp) w.lamps.push_back({x + .5f, y + .5f, z + .5f});
}

const std::map<std::string, std::string>& worlds() {
    static const std::map<std::string, std::string> all = [] {
        std::map<std::string, std::string> out;
        std::istringstream in(kWorlds);
        std::string line, name;
        while (std::getline(in, line)) {
            if (line.rfind("world ", 0) == 0) name = line.substr(6);
            else if (!name.empty()) out[name] += line + "\n";
        }
        return out;
    }();
    return all;
}

}  // namespace

int blockOf(const std::string& name) { for (int i = 0; i < kBlocks; ++i) if (name == kNames[i]) return i; return -1; }
const char* blockName(int b) { return b >= 0 && b < kBlocks ? kNames[b] : "air"; }

int World::top(int x, int y) const {
    if (x < 0 || y < 0 || x >= X || y >= Y) return -1;
    for (int z = Z - 1; z >= 0; --z) { const int b = at(x, y, z); if (b != air && !tree(b)) return z; }
    return -1;
}

float World::stand(float fx, float fy, float fz) const {
    const int x = (int)std::floor(fx), y = (int)std::floor(fy);
    auto solid = [&](int z) { const int b = at(x, y, z); return b != air && b != leaves && b != pine && b != cloud; };
    int z = std::max(0, (int)std::floor(fz) + 2);
    if (solid(z)) { while (z < Z && solid(z)) ++z; return (float)z; }
    while (z > 0 && !solid(z - 1)) --z;
    return z == 0 ? -1.f : (float)z;
}

std::string World::add(const std::string& line) {
    World next = *this;                                     // so that a line which is refused changes nothing
    const std::string wrong = play(next, line);
    if (!wrong.empty()) return wrong;
    next.lines.push_back(line);
    findLamps(next);
    *this = std::move(next);
    return "";
}

std::string World::load(const std::string& text) {
    World w;
    std::string all = text;                                 // on a command line, | ends a line
    std::replace(all.begin(), all.end(), '|', '\n');
    std::istringstream in(all);
    std::string line;
    for (int n = 1; std::getline(in, line); ++n) {
        while (!line.empty() && (line.back() == ' ' || line.back() == '\r')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const std::string wrong = play(w, line);
        if (!wrong.empty()) return "line " + std::to_string(n) + ": " + wrong;
        w.lines.push_back(line);
    }
    if (w.grid.empty()) return "a world begins with ground";
    findLamps(w);
    w.name = name;
    *this = std::move(w);
    return "";
}

bool World::take(int n) {
    if (n < 0 || n >= (int)lines.size()) return false;
    std::string rest;
    for (int i = 0; i < (int)lines.size(); ++i) if (i != n) rest += lines[i] + "\n";
    return load(rest).empty();
}

std::vector<std::string> pieceNames() {
    std::vector<std::string> out;
    for (const auto& m : makers()) out.push_back(m.first);
    for (const auto& d : drawings()) out.push_back(d.first);
    return out;
}
std::string pieceHelp(const std::string& name) {
    const auto m = makers().find(name);
    return m != makers().end() ? m->second.takes : drawings().count(name) ? "x y z turn" : "";
}
std::vector<std::string> worldNames() { std::vector<std::string> out; for (const auto& w : worlds()) out.push_back(w.first); return out; }
const char* worldText(const std::string& name) { const auto w = worlds().find(name); return w == worlds().end() ? nullptr : w->second.c_str(); }

}  // namespace land
