// Rays through the grid, light, and cells in five kinds of colour.
#include "land.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace land {
namespace {

const float kPi = 3.14159265f, kFar = 400;

Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(Vec a) { return std::sqrt(dot(a, a)); }
Vec unit(Vec a) { return a * (1 / std::max(1e-9f, length(a))); }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float clamp(float x, float a = 0, float b = 1) { return std::max(a, std::min(b, x)); }
float ease(float a, float b, float x) { x = clamp((x - a) / (b - a)); return x * x * (3 - 2 * x); }

unsigned scramble(int a, int b, int c = 0) {
    unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u + (unsigned)c * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
float chance(int a, int b, int c = 0) { return (scramble(a, b, c) & 0xFFFFFF) / float(0x1000000); }

// ---------------------------------------------------------------- the 256
//
// 0-15 the desk's own sixteen. 16-167 a ramp of eight for each material. 176-191 the sky, from the horizon up.
// 192-199 water, which takes turns. 200-203 stars, the same. 204-251 grass and trees in the haze.

const int kRamp = 16, kSky = 176, kWater = 192, kStars = 200, kMost = 204;
const int kFaint = 204, kFaintMost = 252;                    // what grows, further off: six materials, four shades, two distances
const int kGrown[6] = {grass, moss, dirt, snow, leaves, pine};
const uint32_t kEga[16] = {0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA, 0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF};
//                              air       grass     moss      dirt      stone     ore       wood      leaves    pine      brick     plank     glass     sand      snow      path      cloth     words     lamp      cloud
const uint32_t kBase[kBlocks] = {0x000000, 0x7FC04A, 0x559438, 0x99704A, 0x84848C, 0x4E8890, 0x7A5634, 0x569A34, 0x2E6E46, 0xB4604A, 0xBE9258, 0xF4D878, 0xE4D49C, 0xEEF2FC, 0xD6B882, 0xF05A6E, 0xF4E6C4, 0xFFE68C, 0xFFFFFF, 0x3C78D8};
struct Skin { const char *top, *side; };                    // what is written on a face; blanks keep it quiet
const Skin kSkin[kBlocks] = {{"", ""}, {"  \"  , ' ", "  .  "}, {" , '\" ;", "  .  "}, {" . :", "  . : "}, {"  .  - ", "   -  ."}, {" * ", "  *  "}, {" o ", "|"},
    {"  & %", " %  &"}, {" ^  ^", " ^ ^ "}, {" ", "= - "}, {"=", "-  "}, {"+", "+"}, {"  . ", "  . "}, {"    .", "     "}, {" .   ", "   "}, {"~", "~"}, {" ", " "}, {"*", "*"}, {" ", " "}, {"~", "~"}};

struct F3 { float r, g, b; };
F3 of(uint32_t v) { return {float(v >> 16 & 255), float(v >> 8 & 255), float(v & 255)}; }
F3 of(RGB c) { return {float(c.r), float(c.g), float(c.b)}; }
F3 mix(F3 a, F3 b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
F3 times(F3 a, F3 b) { return {a.r * b.r, a.g * b.g, a.b * b.b}; }
RGB six(F3 c) {                                             // a VGA colour register holds six bits of each
    auto q = [](float v) { const int k = (int)std::lround(clamp(v / 255) * 63); return (uint8_t)(k << 2 | k >> 4); };
    return {q(c.r), q(c.g), q(c.b)};
}
RGB plain(uint32_t v) { return {(uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v}; }
float apart(F3 a, F3 b) {                                   // how different two colours look, roughly
    const float r = a.r - b.r, g = a.g - b.g, l = a.b - b.b, m = (a.r + b.r) / 512;
    return (2 + m) * r * r + 4 * g * g + (3 - m) * l * l;
}
float bright(F3 c) { return (.3f * c.r + .59f * c.g + .11f * c.b) / 255; }

struct Hour { float at; F3 shade, sun; uint32_t low, high; };       // the tint of the dark and of the lit, the horizon and the top of the sky
const Hour kHours[] = {
    {0, {.10f, .13f, .30f}, {1.f, .80f, .48f}, 0x101C40, 0x04061A},
    {4.5f, {.10f, .13f, .30f}, {1.f, .80f, .48f}, 0x182650, 0x04061A},
    {6.2f, {.30f, .24f, .44f}, {1.f, .74f, .56f}, 0xFFA878, 0x4A5C9C},
    {8.5f, {.38f, .42f, .60f}, {1.f, .96f, .86f}, 0xCFE4F4, 0x5A9AE8},
    {15.5f, {.38f, .42f, .60f}, {1.f, 1.f, .94f}, 0xBCDCFA, 0x4C8CE8},
    {17.6f, {.34f, .26f, .46f}, {1.f, .76f, .46f}, 0xFFC070, 0x6070B8},
    {19.f, {.24f, .16f, .38f}, {1.f, .60f, .42f}, 0xF46A50, 0x342C70},
    {20.6f, {.10f, .13f, .30f}, {1.f, .80f, .48f}, 0x2A2C60, 0x080A26},
    {24.f, {.10f, .13f, .30f}, {1.f, .80f, .48f}, 0x101C40, 0x04061A},
};

// ---------------------------------------------------------------- rays

struct Hit { int block {air}, x {0}, y {0}, z {0}, axis {2}, sign {1}; float t {kFar}; };

bool cast(const World& w, Vec o, Vec d, float most, Hit& h, bool light = false, bool clouds = true) {
    const float O[3] = {o.x, o.y, o.z}, D[3] = {d.x, d.y, d.z};
    const int N[3] = {w.X, w.Y, w.Z};
    float in = 0, out = most;
    int axis = -1;
    for (int k = 0; k < 3; ++k) {
        if (std::fabs(D[k]) < 1e-7f) { if (O[k] < 0 || O[k] >= N[k]) return false; continue; }
        float a = -O[k] / D[k], b = (N[k] - O[k]) / D[k];
        if (a > b) std::swap(a, b);
        if (a > in) { in = a; axis = k; }
        out = std::min(out, b);
    }
    if (in >= out) return false;
    int c[3], step[3];
    float next[3], by[3];
    for (int k = 0; k < 3; ++k) {
        const float p = O[k] + D[k] * (in + 1e-4f);
        c[k] = std::max(0, std::min(N[k] - 1, (int)std::floor(p)));
        step[k] = D[k] > 0 ? 1 : -1;
        by[k] = std::fabs(D[k]) < 1e-7f ? 1e9f : std::fabs(1 / D[k]);
        next[k] = std::fabs(D[k]) < 1e-7f ? 1e9f : (c[k] + (step[k] > 0) - O[k]) / D[k];
    }
    for (float t = in; t < out;) {
        const int b = w.at(c[0], c[1], c[2]);
        if (b != air && !(light && (b == lamp || b == cloud || b == glass)) && (clouds || b != cloud)) {
            h.block = b; h.x = c[0]; h.y = c[1]; h.z = c[2]; h.t = t;
            h.axis = axis < 0 ? 2 : axis; h.sign = axis < 0 ? 1 : -step[axis];
            return true;
        }
        const int k = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
        t = next[k];
        next[k] += by[k];
        c[k] += step[k];
        axis = k;
        if (c[k] < 0 || c[k] >= N[k]) return false;
    }
    return false;
}

struct Spot { int colour {0}, level {0}, haze {0}; Hit hit; float depth {kFar}; float u {0}, v {0}; bool drawn {false}; };

void put(Cell& c, const char* g) { std::strncpy(c.g, g, 4); c.g[4] = 0; }

// The tripods, at any height in rows; at nine they are the drawing of the brand, line for line.
struct Figure { int w, h; std::vector<std::string> g; std::vector<char> body; };      // body: 1 on the fill, 2 a line on what is behind
Figure figure(const std::string& who, int h, bool walking, bool talking, float beat) {
    const bool wob = who == "wob";
    if (who == "scramble") {
        if (h < 3) return {3, 1, {"^", ".", "^"}, {1, 1, 1}};
        return {7, 1, {"/", "ᐠ", "｡", "ꞈ", "｡", "ᐟ", "\\"}, {1, 1, 1, 1, 1, 1, 1}};
    }
    if (h < 4) return h < 2 ? Figure {2, 1, {"▙", "▟"}, {2, 2}} : Figure {3, 2, {"█", "▄", "█", "╱", "│", "╲"}, {2, 2, 2, 2, 2, 2}};
    const int head = std::max(3, (int)std::lround(h * 5 / 9.f)), w = std::max(7, (int)std::lround(h * 11 / 9.f)) | 1, legs = h - head;
    Figure f {w, h, std::vector<std::string>((size_t)w * h, " "), std::vector<char>((size_t)w * h, 0)};
    auto dot = [&](int x, int y, const char* s, char b = 1) { if (x >= 0 && y >= 0 && x < w && y < h) { f.g[(size_t)y * w + x] = s; f.body[(size_t)y * w + x] = b; } };
    const int horn = std::max(2, (int)std::lround(w * .2f)), z = w - 1 - horn, n = std::max(1, (int)std::lround(head * .4f)), b = head - 1, m = w / 2;
    for (int y = 0; y < head; ++y) for (int x = 0; x < w; ++x) if (y >= n || x <= horn || x >= z) dot(x, y, " ");
    for (int x = 1; x < w - 1; ++x) { if (x < horn || x > z) dot(x, 0, "─"); if (x > horn && x < z) dot(x, n, "─"); dot(x, b, "─"); }
    for (int y = 1; y < b; ++y) { dot(0, y, "│"); dot(w - 1, y, "│"); if (y < n) { dot(horn, y, "│"); dot(z, y, "│"); } }
    dot(0, 0, wob ? "┌" : "╭"); dot(z, 0, wob ? "┌" : "╭"); dot(horn, 0, "┐"); dot(w - 1, 0, "┐");
    dot(horn, n, "└"); dot(z, n, "┘"); dot(0, b, "└"); dot(w - 1, b, "┘"); dot(m, b, "┬");
    const int look = std::max(1, std::min(b - 1, n > 1 ? n / 2 : 1));
    const bool blink = std::fmod(beat + wob * 1.7f, 4.3f) < .16f;
    dot(std::max(1, horn / 2), look, wob ? "○" : blink ? "-" : "◕");
    dot(std::min(w - 2, (z + w) / 2), look, wob ? (blink ? "-" : "◕") : "○");
    const bool open = talking && std::fmod(beat * 5, 2.f) < 1;
    if (b - n > 1) dot(m, (n + b + 1) / 2, wob ? (open ? "▽" : "─") : (open ? "o" : "◡"));
    const float step = walking ? std::sin(beat * 7 + wob * 1.5f) : 0;
    const int neck = legs > 3 ? std::max(1, legs / 4) : 0;
    for (int y = 0; y < legs; ++y) {
        dot(m, head + y, "│", 2);
        if (y < neck) continue;
        const int k = y - neck + 1, swing = (int)std::lround(step * k / std::max(1, legs - neck) * 1.4f);
        dot(m - k - (swing > 0 ? swing : 0), head + y, "╱", 2);
        dot(m + k - (swing < 0 ? swing : 0), head + y, "╲", 2);
    }
    return f;
}

// With two colours or four, the nearest one says nothing. These are chosen: what a thing is made of picks its colour and
// light picks how much of it.
struct Few { uint8_t a, b, shade, solid; };
Few few(int i, F3 want, bool mono, float night) {
    const int black = 0;
    if (i < 16) { const float v = bright(want); if (mono) return {(uint8_t)(v > .5f), (uint8_t)(v > .5f), 0, (uint8_t)(v > .5f)}; const uint8_t c = i == 0 ? 0 : i == 15 || i == 7 || i == 14 ? 3 : i == 13 || i == 12 || i == 4 || i == 5 ? 2 : 1; return {c, c, 0, c}; }
    int m = air, l = 0, faint = 0;
    if (i >= kRamp && i < kSky) { m = (i - kRamp) / 8; l = (i - kRamp) % 8; }
    else if (i >= kFaint && i < kFaintMost) { m = kGrown[(i - kFaint) / 8]; l = (i - kFaint) % 8 / 2 * 2 + 1; faint = 1; }
    auto on = [&](uint8_t paper, uint8_t ink, int s) { return s <= 0 ? Few {paper, paper, 0, paper} : s >= 4 ? Few {ink, ink, 0, ink} : Few {paper, ink, (uint8_t)s, s > 2 ? ink : paper}; };
    if (mono) {
        if (i >= kSky && i < kWater) return on(black, 1, night < .5f && i < kSky + 3 ? 1 : 0);
        if (i >= kWater && i < kStars) return on(black, 1, (i - kWater) % 8 == 0 ? 1 : 0);
        if (i >= kStars && i < kMost) return on(black, 1, 4);
        const int more = m == path || m == sand || m == snow || m == words || m == plank ? 1 : m == lamp || m == cloud || m == glass ? 3 : m == dirt || m == pine || m == wood ? -2 : m == leaves || m == stone || m == brick ? -1 : 0;
        const int s = (l + 1) / 2 - 1 + more - faint;
        return on(black, 1, s);
    }
    const uint8_t cyan = 1, pink = 2, white = 3;
    if (i >= kSky && i < kWater) { const int up = i - kSky; return night > .6f ? on(black, cyan, 0) : on(cyan, white, 3 - up / 3); }
    if (i >= kWater && i < kStars) { const int k = (i - kWater) % 8; return night > .6f ? on(black, cyan, k == 0 ? 3 : 1) : k == 0 ? on(cyan, white, 4) : on(black, cyan, 3); }
    if (i >= kStars && i < kMost) return on(black, white, 4);
    if (m == lamp || m == cloud || m == glass) return on(cyan, white, 4);
    if (m == snow || m == words) return l > 5 ? on(black, white, 4) : on(black, l > 3 ? white : cyan, std::max(1, l - 2));
    if (m == path || m == sand || m == plank) return l > 5 ? on(pink, white, 2) : on(black, pink, l > 3 ? 4 : 2);
    if (m == dirt || m == wood || m == brick || m == cloth) return on(black, pink, l > 4 && (m == brick || m == cloth) ? 4 : std::max(m == wood ? 1 : 0, l / 2));
    if (m == stone || m == ore) return on(black, white, std::max(1, l / 2));
    if (faint) return on(cyan, white, 1);
    return l > 5 && m != pine && m != leaves ? on(black, cyan, 4) : on(black, cyan, std::max(0, l / 2 - (m == pine)));
}

const char* const kShade[5] = {" ", "░", "▒", "▓", "█"};

}  // namespace

Vec Camera::eye() const {
    const float y = yaw * kPi / 180, p = pitch * kPi / 180;
    return at - Vec {std::sin(y) * std::cos(p), std::cos(y) * std::cos(p), -std::sin(p)} * dist;
}

bool modeOf(const std::string& name, Mode& out) {
    for (Mode m : {Mode::mono, Mode::cga, Mode::ega, Mode::ega64, Mode::vga}) if (name == modeName(m)) { out = m; return true; }
    return false;
}
const char* modeName(Mode m) { return m == Mode::mono ? "mono" : m == Mode::cga ? "cga" : m == Mode::ega ? "ega" : m == Mode::ega64 ? "ega64" : "vga"; }

// ---------------------------------------------------------------- the hour's 256, and how a poorer mode makes them

void Painter::colours(const World& w, const Look& look) {
    const int t = (int)(look.seconds * 6);                  // the colours that take turns
    const float hr = std::round(look.hour * 20) / 20;
    const bool all = hr != hour || look.mode != mode || !(look.ink == ink) || w.name + std::to_string(w.lines.size()) != made;
    if (!all && t == turn) return;
    hour = hr; mode = look.mode; ink = look.ink; turn = t; made = w.name + std::to_string(w.lines.size());
    const Hour *a = kHours, *b = kHours + 1;
    while (b->at < hr) { ++a; ++b; }
    const float k = (hr - a->at) / (b->at - a->at);
    const F3 shade = mix(a->shade, b->shade, k), sun = mix(a->sun, b->sun, k), low = mix(of(a->low), of(b->low), k), high = mix(of(a->high), of(b->high), k);
    if (all) {
        for (int i = 0; i < 16; ++i) full[i] = plain(kEga[i]);
        for (int m = 1; m < kBlocks; ++m) for (int l = 0; l < 8; ++l) {
            F3 c = times(of(kBase[m]), mix(shade, sun, std::pow(l / 7.f, 1.15f)));
            if (m == lamp) c = mix({255, 190, 90}, {255, 246, 200}, l / 7.f);
            if (m == cloud) c = mix(mix(low, {255, 255, 255}, .25f), times({255, 255, 255}, sun), ease(5.5f, 8, hr) * (1 - ease(18, 20, hr)) * .7f + .06f * l);
            full[kRamp + m * 8 + l] = six(c);
        }
        for (int i = 0; i < 16; ++i) full[kSky + i] = six(mix(low, high, std::pow(i / 15.f, .8f)));
        for (int g = 0; g < 6; ++g) for (int l = 0; l < 4; ++l) for (int d = 0; d < 2; ++d)
            full[kFaint + g * 8 + l * 2 + d] = six(mix(of(full[kRamp + kGrown[g] * 8 + 1 + l * 2]), low, d ? .62f : .34f));
    }
    const F3 deep = mix(times({44, 96, 190}, mix(shade, sun, .5f)), high, .25f), pale = mix(times({150, 206, 255}, mix(shade, sun, .7f)), low, .45f);
    for (int i = 0; i < 8; ++i) { const int p = (i + t) & 7; full[kWater + i] = six(mix(deep, pale, p == 0 ? .75f : p == 1 ? .4f : p == 7 ? .3f : .08f)); }
    for (int i = 0; i < 4; ++i) full[kStars + i] = six(mix(high, {255, 255, 255}, (i + t / 3) % 4 == 0 ? .35f : .95f));
    if (all) for (int d = 0; d < 4; ++d) for (int i = 0; i < 256; ++i) {       // haze is another number, found among the same 256
        if (!d || i < kRamp + 8 || i >= kSky) { haze[d][i] = (uint8_t)i; continue; }
        const F3 want = mix(of(full[i]), low, d * .22f);
        float least = 1e18f;
        for (int j = kRamp + 8; j < kFaintMost; ++j) { if (j >= kWater && j < kFaint) continue; const float e = apart(want, of(full[j])); if (e < least) { least = e; haze[d][i] = (uint8_t)j; } }
    }
    if (mode == Mode::vga) { if (all) for (int i = 0; i < 256; ++i) way[i] = {(uint8_t)i, (uint8_t)i, 0, (uint8_t)i}; return; }

    if (all) {
        own.clear();
        if (mode == Mode::mono) own = {{0, 0, 0}, ink};
        else if (mode == Mode::cga) for (int i : {0, 11, 13, 15}) own.push_back(plain(kEga[i]));
        else if (mode == Mode::ega) for (int i = 0; i < 16; ++i) own.push_back(plain(kEga[i]));
        else {                                              // sixteen out of EGA's sixty-four, the ones this place needs most at this hour
            for (int i : {0, 13, 14, 15}) own.push_back(plain(kEga[i]));
            std::vector<std::pair<F3, float>> need;
            std::array<bool, kBlocks> here {};
            for (uint8_t g : w.grid) here[g] = true;
            for (int m = 1; m < kBlocks; ++m) if (here[m]) for (int l = 1; l < 8; ++l) need.push_back({of(full[kRamp + m * 8 + l]), m == grass || m == moss || m == snow || m == words || m == dirt ? 3.f : m == lamp ? .5f : 1.f});
            for (int i = 0; i < 16; i += 2) need.push_back({of(full[kSky + i]), 4.f});
            while (own.size() < 16) {
                RGB best {0, 0, 0};
                float least = 1e30f;
                for (int c = 0; c < 64; ++c) {
                    const RGB q = {(uint8_t)((c >> 4) * 85), (uint8_t)((c >> 2 & 3) * 85), (uint8_t)((c & 3) * 85)};
                    if (std::find(own.begin(), own.end(), q) != own.end()) continue;
                    float sum = 0;
                    for (const auto& n : need) { float e = apart(n.first, of(q)); for (const RGB& o : own) e = std::min(e, apart(n.first, of(o))); sum += e * n.second; }
                    if (sum < least) { least = sum; best = q; }
                }
                own.push_back(best);
            }
        }
    }
    const int n = (int)own.size();
    for (int i = 0; i < 256; ++i) {
        if (!all && (i < kWater || i >= kMost)) continue;
        Mix& x = way[i];
        const F3 want = of(full[i]);
        if (mode == Mode::mono || mode == Mode::cga) { const Few y = few(i, want, mode == Mode::mono, 1 - ease(4.8f, 6.2f, hr) * (1 - ease(18.4f, 20, hr))); x = {y.a, y.b, y.shade, y.solid}; continue; }
        float least = 1e18f, one = 1e18f;
        for (int p = 0; p < n; ++p) {
            const float e = apart(want, of(own[p]));
            if (e < one) { one = e; x.solid = (uint8_t)p; }
            if (e < least) { least = e; x.a = x.b = (uint8_t)p; x.shade = 0; }
            for (int q = 0; q < n; ++q) for (int s = 1; s < 4; ++s) {
                if (q == p || (s != 2 && q == p)) continue;
                const float far = apart(of(own[p]), of(own[q])), m = apart(want, mix(of(own[p]), of(own[q]), s * .25f)) + far * .09f;
                if (m < least) { least = m; x.a = (uint8_t)p; x.b = (uint8_t)q; x.shade = (uint8_t)s; }
            }
        }
    }
}

// ---------------------------------------------------------------- the picture

void Painter::paint(Picture& out, int W, int H, const World& w, const Camera& c, const Look& look, const std::vector<Being>& beings) {
    out.W = W; out.H = H;
    out.cells.assign((size_t)W * H, Cell {});
    out.seen.clear();
    if (W <= 0 || H <= 0) return;
    colours(w, look);
    const Vec eye = c.eye(), f = unit(c.at - eye), r = unit(cross(f, {0, 0, 1})), up = cross(r, f);
    out.inside = w.at((int)std::floor(eye.x), (int)std::floor(eye.y), (int)std::floor(eye.z)) != air;
    // A cell is twice as tall as it is wide, so two dots, one over the other, are square.
    const float scale = H / std::tan(c.fov * kPi / 360);    // dots to a block, one block away
    const float a = (look.hour - 6) / 12 * kPi;
    const Vec sun = unit({std::cos(a), -.55f, std::sin(a)}), moon = unit({-.35f, -.6f, .7f});
    const float day = ease(-.06f, .22f, sun.z), night = 1 - ease(-.15f, .1f, sun.z);

    std::vector<Vec> lamps;
    for (const Vec& l : w.lamps) lamps.push_back(l);
    for (const Being& b : beings) if (b.lamp) lamps.push_back(b.at + Vec {.9f, -.6f, 1.6f});

    bool under = true;                                      // clouds are for looking up at: from above them they would hide everything
    for (int z = std::max(0, (int)eye.z + 2); under && z > 20; --z) for (int i = 0; i < w.X * w.Y; ++i) if (z < w.Z && w.grid[(size_t)z * w.X * w.Y + i] == cloud) { under = false; break; }
    std::vector<Spot> spots((size_t)W * H * 2);
    for (int y = 0; y < H * 2; ++y) for (int x = 0; x < W; ++x) {
        Spot& s = spots[(size_t)y * W + x];
        const Vec d = unit(f + r * ((x + .5f - W / 2.f) / scale) + up * ((H - y - .5f) / scale));
        Hit h;
        cast(w, eye, d, kFar, h, false, under);
        const float level = w.sea + .85f, t = w.sea >= 0 && d.z < -1e-4f ? (level - eye.z) / d.z : -1;
        if (t > 0 && t < h.t && (h.block != air || t < kFar)) {
            h = Hit {};
            h.block = water; h.t = t;
            h.x = (int)std::floor(eye.x + d.x * t); h.y = (int)std::floor(eye.y + d.y * t); h.z = w.sea;
        }
        s.hit = h;
        if (h.block == air) {
            const float el = std::asin(clamp(d.z, -1, 1));
            s.colour = kSky + (int)clamp(el * 15 / .85f + .5f, 0, 15);
            const Vec lit = day > .02f || sun.z > -.12f ? sun : moon;
            const float sx = dot(d, unit(cross(lit, {0, 0, 1}))), sy = dot(d, cross(unit(cross(lit, {0, 0, 1})), lit)), side = .085f;
            if (dot(d, lit) > .5f && std::fabs(sx) < side && std::fabs(sy) < side) s.colour = kRamp + lamp * 8 + 7;       // a square sun
            else if (night > .5f || el < -.05f) {           // and stars, below the edge of the world too
                const int i = (int)std::floor(std::atan2(d.x, d.y) * 38), j = (int)std::floor(el * 38);
                if ((night > .5f || (w.sea < 0 && el < -.2f)) && chance(i, j, 71) < .035f) {
                    const float ci = (i + .5f) / 38, cj = (j + .5f) / 38, px = std::fabs(std::atan2(d.x, d.y) - ci), py = std::fabs(el - cj);
                    if (px < .5f / scale && py < .5f / scale) s.colour = kStars + (int)(scramble(i, j, 72) & 3);
                }
            }
            continue;
        }
        s.depth = h.t * dot(d, f);
        const Vec at = eye + d * h.t;
        const float lx = at.x - h.x, ly = at.y - h.y, lz = at.z - h.z;
        s.u = clamp(h.axis == 0 ? ly : lx, 0, .999f);
        s.v = clamp(h.axis == 2 ? ly : lz, 0, .999f);
        s.haze = (int)clamp((s.depth - look.haze * .45f) / (look.haze * .55f) * 4, 0, 3);
        if (h.block == water) {
            const float lod = std::exp2(std::max(0.f, std::ceil(std::log2(s.depth / scale / std::max(.05f, -d.z) * 1.4f)))), wx = at.x / lod, wy = at.y / lod;     // longer waves further off
            const float ripple = std::sin(wx * .35f + wy * .21f) * 1.7f + std::sin(wy * .5f - wx * .13f) * 1.3f + wy * .45f;
            s.colour = kWater + ((int)std::floor(ripple) & 7);
            if (lod > 16) s.colour = kSky + 2;
            continue;
        }
        const Vec n = {h.axis == 0 ? (float)h.sign : 0, h.axis == 1 ? (float)h.sign : 0, h.axis == 2 ? (float)h.sign : 0};
        const Vec from = at + n * .02f;
        float l = 1.1f + (h.axis == 2 ? (h.sign > 0 ? 1.0f : -.6f) : h.axis == 0 ? .25f : 0.f) - night * .7f;
        const float face = dot(n, sun);
        Hit in;
        if (day > 0 && face > 0 && !cast(w, from, sun, 90, in, true)) l += day * (2.2f + 3.6f * face);
        if (night > 0 && dot(n, moon) > 0 && !cast(w, from, moon, 90, in, true)) l += night * 1.3f * dot(n, moon);
        const float reach = 11;
        float warm = 0;
        for (const Vec& q : lamps) {
            const Vec to = q - from;
            const float far = length(to);
            if (far >= reach || far < 1e-3f) continue;
            const float turned = dot(n, to) / far;
            if (turned > -.2f) warm = std::max(warm, (1 - far / reach) * (.45f + .55f * std::max(0.f, turned)));
        }
        l += warm * 7.5f * (1 - day * .85f);
        int skin = h.block;
        if ((skin == grass || skin == moss || skin == snow || skin == path) && h.axis != 2 && s.v < .7f) skin = dirt;
        if (skin == lamp || (skin == glass && day < .6f)) l = 7;
        if (skin == cloud) l = h.axis == 2 && h.sign > 0 ? 7 : 3;
        s.level = (int)clamp(l + .5f, 0, 7);
        s.colour = haze[s.haze][kRamp + skin * 8 + s.level];
    }

    const bool vga = look.mode == Mode::vga;
    const int black = 0, white = vga || look.mode == Mode::ega ? 15 : look.mode == Mode::mono ? 1 : 3;
    auto same = [](const Hit& p, const Hit& q) { return p.block == q.block && p.x == q.x && p.y == q.y && p.z == q.z && p.axis == q.axis; };
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        Cell& cell = out.cells[(size_t)y * W + x];
        const Spot &s = spots[(size_t)y * 2 * W + x], &q = spots[((size_t)y * 2 + 1) * W + x];
        const Mix &m = way[s.colour], &k = way[q.colour];
        const float wide = s.hit.block == air ? 0 : scale / std::max(.1f, s.depth);          // cells to a block
        if (s.colour != q.colour && (m.solid != k.solid || vga)) {
            put(cell, "▀");
            cell.ink = m.solid; cell.paper = k.solid;
            if (look.mode == Mode::mono && m.shade != k.shade && m.a == k.a) { put(cell, kShade[std::max(m.shade, k.shade)]); cell.ink = 1; cell.paper = 0; }
            if (!q.hit.block && q.colour >= kStars && q.colour < kMost) { put(cell, "."); cell.ink = k.solid; cell.paper = m.solid; }
            if (!s.hit.block && s.colour >= kStars && s.colour < kMost) { put(cell, "·"); cell.ink = m.solid; cell.paper = k.solid; }
            continue;
        }
        cell.paper = m.a; cell.ink = m.b;
        put(cell, kShade[m.shade]);
        if (s.hit.block == air) continue;
        // Something to write with: the same stuff three shades away.
        const int base = s.hit.block == water ? s.colour : kRamp + s.hit.block * 8 + (s.level > 3 ? s.level - 2 : s.level + 2);
        const uint8_t pen = s.hit.block == water ? way[kWater + ((s.colour - kWater + 3) & 7)].solid : way[haze[s.haze][base]].solid;
        const uint8_t line = pen != m.solid ? pen : mode == Mode::mono ? (uint8_t)(m.solid ? 0 : 1) : (uint8_t)black;
        if (wide < 2.2f || s.haze > 1) continue;
        const Spot* left = x > 0 ? &spots[(size_t)y * 2 * W + x - 1] : nullptr;
        const Spot* under = y + 1 < H ? &spots[((size_t)y * 2 + 2) * W + x] : nullptr;
        const bool solid = m.shade == 0;
        const bool ground = s.hit.axis == 2 && (s.hit.block == grass || s.hit.block == moss || s.hit.block == snow || s.hit.block == path || s.hit.block == sand);
        if (look.lines && wide > 5 && !ground && s.hit.block != water && s.hit.block != lamp && s.hit.block != cloud) {
            const bool l = left && !same(left->hit, s.hit) && left->depth > s.depth - 1.5f, u = under && !same(under->hit, s.hit) && std::fabs(under->depth - s.depth) < 6;
            if (l || u) { if (solid || !l) { put(cell, l && u ? "└" : l ? "│" : "_"); if (solid) cell.ink = line; else { cell.paper = m.solid; cell.ink = line == m.solid ? (uint8_t)black : line; } } continue; }
        }
        if (!solid) continue;
        const char* g = s.hit.axis == 2 ? kSkin[s.hit.block].top : kSkin[s.hit.block].side;
        const size_t len = std::strlen(g);
        const float fine = clamp(wide / 2, 1, 6);
        const char ch = len ? g[scramble(s.hit.x * 7 + (int)(s.u * fine), s.hit.y * 5 + s.hit.z * 3, (int)(s.v * fine)) % len] : ' ';
        if (ch != ' ') { cell.g[0] = ch; cell.g[1] = 0; cell.ink = line; }
    }

    auto project = [&](Vec p, float& x, float& y, float& z) {
        const Vec v = p - eye;
        z = dot(v, f);
        if (z < .3f) return false;
        x = W / 2.f + dot(v, r) / z * scale;
        y = (H - dot(v, up) / z * scale) / 2;
        return true;
    };
    auto depthAt = [&](int x, int y) { return std::max(spots[(size_t)y * 2 * W + x].depth, spots[((size_t)y * 2 + 1) * W + x].depth); };

    if (!w.text.empty()) {                                  // a letter for each block of words that shows its face
        std::map<std::array<int, 4>, char> met;
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
            const Hit& h = spots[(size_t)y * 2 * W + x].hit;
            if (h.block != words || h.axis == 2) continue;
            if (!met.insert({{h.x, h.y, h.z, h.axis}, 1}).second) continue;
            float px, py, pz;
            const Vec mid = {h.x + (h.axis == 0 ? (h.sign > 0 ? 1.f : 0.f) : .5f), h.y + (h.axis == 1 ? (h.sign > 0 ? 1.f : 0.f) : .5f), h.z + .5f};
            if (!project(mid, px, py, pz)) continue;
            const int cx = (int)std::floor(px), cy = (int)std::floor(py);
            if (cx < 0 || cy < 0 || cx >= W || cy >= H || scale / pz < 1.05f) continue;
            if (!same(spots[(size_t)cy * 2 * W + cx].hit, h) && !same(spots[((size_t)cy * 2 + 1) * W + cx].hit, h)) continue;
            const Spot& s = spots[(size_t)cy * 2 * W + cx];
            // It reads from left to right on every side, and a step down goes on with the sentence.
            const int along = h.axis == 1 ? (h.sign < 0 ? h.x : w.X - h.x) : (h.sign > 0 ? h.y : w.Y - h.y), n = (int)w.text.size();
            const char ch = w.text[(size_t)(((along + (w.Z - h.z) * 17) % n + n) % n)];
            if (ch == ' ') continue;
            Cell& cell = out.cells[(size_t)cy * W + cx];
            cell.g[0] = ch; cell.g[1] = 0;
            cell.paper = way[kRamp + words * 8 + s.level].solid;
            cell.ink = (uint8_t)(cell.paper == black ? white : black);
        }
    }

    struct Stand { float z; const Being* b; const Label* l; };
    std::vector<Stand> all;
    for (const Being& b : beings) all.push_back({dot(b.at - eye, f), &b, nullptr});
    for (const Label& l : w.labels) all.push_back({dot(l.at - eye, f), nullptr, &l});
    std::sort(all.begin(), all.end(), [](const Stand& p, const Stand& q) { return p.z > q.z; });
    for (const Stand& s : all) {
        float x, y, z;
        if (!project(s.b ? s.b->at : s.l->at, x, y, z)) continue;
        if (s.l) {
            const int n = (int)s.l->text.size() + 2, left = (int)std::lround(x) - n / 2, row = (int)std::floor(y);
            for (int i = 0; i < n; ++i) {
                const int px = left + i;
                if (px < 0 || row < 0 || px >= W || row >= H || z > depthAt(px, row) + .5f) continue;
                Cell& cell = out.cells[(size_t)row * W + px];
                cell.g[0] = i && i < n - 1 ? s.l->text[(size_t)i - 1] : ' '; cell.g[1] = 0;
                cell.ink = (uint8_t)black; cell.paper = (uint8_t)white;
            }
            continue;
        }
        const std::string& who = s.b->who;
        const float tall = (who == "scramble" ? .9f : 3.3f) * scale / z / 2;
        const Figure g = figure(who, std::min(60, (int)std::lround(tall)), s.b->walking, s.b->talking, s.b->beat);
        const int left = (int)std::lround(x - g.w / 2.f), foot = (int)std::lround(y), topRow = foot - g.h;
        uint8_t fill = who == "wib" ? 13 : who == "wob" ? 14 : 15;
        if (look.mode == Mode::cga) fill = who == "wib" ? 2 : 3; else if (look.mode == Mode::mono) fill = 1; else if (look.mode == Mode::ega64) fill = who == "wib" ? 1 : who == "wob" ? 2 : 3;
        const bool outline = (look.mode == Mode::mono || look.mode == Mode::cga) && who == "wob";        // the two of them must differ without colour too
        int cells = 0, shown = 0;
        for (int j = 0; j < g.h; ++j) for (int i = 0; i < g.w; ++i) {
            const char b = g.body[(size_t)j * g.w + i];
            if (!b) continue;
            ++cells;
            const int px = left + i, py = topRow + j;
            if (px < 0 || py < 0 || px >= W || py >= H || z > depthAt(px, py) + .6f) continue;
            ++shown;
            Cell& cell = out.cells[(size_t)py * W + px];
            const uint8_t behind = way[spots[(size_t)py * 2 * W + px].colour].solid;
            put(cell, g.g[(size_t)j * g.w + i].c_str());
            if (b == 1) { cell.ink = outline ? fill : (uint8_t)black; cell.paper = outline ? (uint8_t)black : fill; }
            else { cell.ink = fill; cell.paper = behind == fill ? (uint8_t)black : behind; }
        }
        out.seen[who] = {shown > 0, left + g.w / 2, topRow, g.h, cells ? 1 - float(shown) / cells : 1};
    }

    if (vga) out.colours.assign(full.begin(), full.end()); else out.colours = own;
}

}  // namespace land
