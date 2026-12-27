#include "paint.h"

namespace land {

namespace {
const std::vector<Mode> kModes = {
    {"ega", "the 16 standard colours, shaded with dots", {0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
        0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF}, 0, false},
    {"vga", "262,144 colours, six bits a channel", {}, 6, false},
    {"green", "one green phosphor, four strengths", {0x001A08, 0x0A6A2C, 0x22B850, 0x7CFF9C}, 0, true},
    {"amber", "one amber phosphor, four strengths", {0x1A0C00, 0x7A4400, 0xD08410, 0xFFD070}, 0, true},
};
float bright(V c) { return .30f * c.x + .59f * c.y + .11f * c.z; }
float apart(V a, V b) {
    const V d = a - b;
    const float l = bright(d);
    const float rg = d.x - d.y, bg = d.z - d.y;          // the hue counts as much as the brightness
    return l * l * 1.8f + .22f * rg * rg + .16f * bg * bg + .06f * (d.x - d.z) * (d.x - d.z);
}
uint32_t packed(V c) { auto b = [](float v) { return (uint32_t) (clamp(v) * 255 + .5f); }; return b(c.x) << 16 | b(c.y) << 8 | b(c.z); }
int place(V c) { auto b = [](float v) { return (int) (clamp(v) * 31 + .5f); }; return b(c.x) << 10 | b(c.y) << 5 | b(c.z); }
}  // namespace

const std::vector<Mode>& modes() { return kModes; }
const Mode* mode(const std::string& name) { for (auto& m : kModes) if (name == m.name) return &m; return nullptr; }

Painter::Painter(const Mode& m) : how(m) {
    if (m.palette.empty()) return;
    table.resize(32768);
    pure.resize(32768);
    const int n = (int) m.palette.size();
    std::vector<V> pal;
    for (uint32_t c : m.palette) pal.push_back(hex(c));
    const float dim = bright(pal.front()), range = bright(pal.back()) - dim;
    struct Try { V look; Cell cell; float cost; };
    std::vector<Try> tries;
    for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) for (int k = 0; k < (i == j ? 1 : j > i ? 3 : 0); ++k) {
        const float ink = i == j ? 0 : .25f * (k + 1);
        // two colours far from each other make noise, not a third colour
        tries.push_back({mix(pal[i], pal[j], ink), {i == j ? ' ' : uint32_t(0x2591 + k), m.palette[j], m.palette[i]}, i == j ? 0 : .002f + apart(pal[i], pal[j]) * (m.grey ? .02f : .075f)});
    }
    for (int c = 0; c < 32768; ++c) {
        V v {(c >> 10) / 31.f, (c >> 5 & 31) / 31.f, (c & 31) / 31.f};
        if (!m.grey) {                          // few colours: lean towards the clear ones, or everything in shade turns grey
            v = v * (1 + .38f * (1 - bright(v)));
            const float l = bright(v), most = std::max({v.x, v.y, v.z}), least = std::min({v.x, v.y, v.z});
            v = V {l, l, l} + (v - V {l, l, l}) * (1 + .9f * clamp((most - least) * 5));
            v = {clamp(v.x), clamp(v.y), clamp(v.z)};
        } else { const float b = dim + bright(v) * range; v = {b, b, b}; }
        float best = 1e9f, one = 1e9f;
        for (auto& t : tries) {
            const float lb = bright(t.look);
            const float d = (m.grey ? (lb - v.x) * (lb - v.x) : apart(t.look, v)) + t.cost;
            if (d < best) { best = d; table[c] = t.cell; }
            if (t.cell.ch == ' ' && d < one) { one = d; pure[c] = t.cell.paper; }
        }
    }
}

uint32_t Painter::nearest(V c) const {
    if (!pure.empty()) {
        for (uint32_t q : how.palette) if (q == packed(c)) return q;         // a colour of the palette stays what it is
        return pure[place(c)];
    }
    const float top = float((1 << how.bits) - 1);
    auto r = [&](float v) { return std::floor(clamp(v) * top + .5f) / top; };
    return packed({r(c.x), r(c.y), r(c.z)});
}
Cell Painter::flat(V c) const {
    if (!table.empty()) return table[place(c)];
    const uint32_t p = nearest(c);
    return {' ', p, p};
}
Cell Painter::halves(V upper, V lower) const {
    const uint32_t a = nearest(upper), b = nearest(lower);
    if (a == b) return flat(mix(upper, lower, .5f));
    return {0x2580, a, b};
}
Cell Painter::mark(uint32_t ch, V ink, V paper) const {
    Cell c {ch, nearest(ink), nearest(paper)};
    if (c.ink == c.paper) {                     // the nearest colour of the palette that can be told from the paper
        if (how.palette.empty()) { c.ink = nearest(bright(paper) > .5f ? paper * .6f : mix(paper, V {1, 1, 1}, .35f)); return c; }
        float best = 1e9f;
        const V p = hex(c.paper);
        for (uint32_t q : how.palette) {
            const float d = apart(hex(q), ink) + (apart(hex(q), p) < .03f ? 9 : 0);
            if (d < best) { best = d; c.ink = q; }
        }
    }
    return c;
}

Cell Painter::over(uint32_t ch, V ink, const Cell& was) const {
    const uint32_t paper = was.ch == 0x2593 || was.ch == 0x2580 ? was.ink : was.paper;
    return mark(ch, ink, hex(paper));
}

}  // namespace land
