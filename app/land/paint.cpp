#include "paint.h"

#include <map>

namespace land {

float bright(V c) { return .30f * c.x + .59f * c.y + .11f * c.z; }

namespace {
const std::vector<Mode> kModes = {
    {"ega", "the 16 standard colours, shaded with dots", {0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
        0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF}, 0, false},
    {"ega64", "16 of EGA's 64, picked for the world", [] {
        std::vector<uint32_t> all;              // two bits a channel
        for (uint32_t c = 0; c < 64; ++c) all.push_back((c >> 4) * 0x550000 + (c >> 2 & 3) * 0x5500 + (c & 3) * 0x55);
        return all;
    }(), 0, false, 16},
    {"vga", "256 of VGA's 262,144, picked for each picture", {}, 6, false},
    {"cga", "black, cyan, magenta and white", {0x000000, 0x55FFFF, 0xFF55FF, 0xFFFFFF}, 0, false},
    {"green", "one green phosphor, four strengths", {0x001A08, 0x0A6A2C, 0x22B850, 0x7CFF9C}, 0, true},
    {"amber", "one amber phosphor, four strengths", {0x1A0C00, 0x7A4400, 0xD08410, 0xFFD070}, 0, true},
};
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

Mode picked(const Mode& m, const std::vector<Cell>& shown) {
    std::map<uint32_t, int> many;
    for (auto& c : shown) { ++many[c.paper]; if (c.ch != ' ') ++many[c.ink]; }
    Mode out = m;
    out.pick = 0;
    out.palette = {0x000000, 0xFFFFFF, 0xFF55FF, 0xFFFF55};     // the words, Wib and Wob
    std::vector<std::pair<V, float>> want;
    std::vector<float> off;
    for (auto& c : many) { want.push_back({hex(c.first), std::sqrt((float) c.second)}); off.push_back(1e9f); }
    auto have = [&](uint32_t q) { for (size_t i = 0; i < want.size(); ++i) off[i] = std::min(off[i], apart(want[i].first, hex(q))); };
    for (uint32_t q : out.palette) have(q);
    while ((int) out.palette.size() < m.pick) {                 // each time the one that mends the most
        float best = -1;
        uint32_t next = 0;
        for (uint32_t q : m.palette) {
            float mends = 0;
            for (size_t i = 0; i < want.size(); ++i) mends += want[i].second * std::max(0.f, off[i] - apart(want[i].first, hex(q)));
            if (mends > best && std::find(out.palette.begin(), out.palette.end(), q) == out.palette.end()) { best = mends; next = q; }
        }
        out.palette.push_back(next);
        have(next);
    }
    return out;
}

void atMost(std::vector<Cell>& cells, int n) {
    std::map<uint32_t, uint32_t> count, now;
    for (auto& c : cells) { ++count[c.ink]; ++count[c.paper]; }
    if ((int) count.size() <= n) return;
    struct Box { std::vector<uint32_t> of; int channel; float cost; };
    auto part = [](uint32_t c, int k) { return (int) (c >> (16 - 8 * k) & 255); };
    auto box = [&](std::vector<uint32_t> of) {
        Box b {std::move(of), 0, 0};
        const float weight[3] = {.30f, .59f, .11f};
        float widest = 0, many = 0;
        for (uint32_t c : b.of) many += count[c];
        for (int k = 0; k < 3; ++k) {
            int lo = 255, hi = 0;
            for (uint32_t c : b.of) { lo = std::min(lo, part(c, k)); hi = std::max(hi, part(c, k)); }
            if ((hi - lo) * weight[k] > widest) { widest = (hi - lo) * weight[k]; b.channel = k; }
        }
        b.cost = widest * widest * std::sqrt(many);
        return b;
    };
    std::vector<uint32_t> all;
    for (auto& c : count) all.push_back(c.first);
    std::vector<Box> boxes {box(all)};
    while ((int) boxes.size() < n) {                            // the widest box is cut in two
        auto big = std::max_element(boxes.begin(), boxes.end(), [](const Box& a, const Box& b) { return a.cost < b.cost; });
        if (big->cost <= 0) break;
        const int k = big->channel;
        std::vector<uint32_t> of = std::move(big->of);
        std::sort(of.begin(), of.end(), [&](uint32_t a, uint32_t b) { return part(a, k) != part(b, k) ? part(a, k) < part(b, k) : a < b; });
        const int middle = (part(of.front(), k) + part(of.back(), k)) / 2;
        size_t cut = 1;
        while (cut + 1 < of.size() && part(of[cut], k) <= middle) ++cut;
        *big = box({of.begin(), of.begin() + (long) cut});
        boxes.push_back(box({of.begin() + (long) cut, of.end()}));
    }
    for (auto& b : boxes) {
        uint32_t best = b.of[0];                                // the one there is most of, so nothing gets a colour that was not there
        for (uint32_t c : b.of) if (count[c] > count[best]) best = c;
        for (uint32_t c : b.of) now[c] = best;
    }
    for (auto& c : cells) { c.ink = now[c.ink]; c.paper = now[c.paper]; }
}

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

V Painter::behind(const Cell& was) const { return hex(was.ch == 0x2593 || was.ch == 0x2580 ? was.ink : was.paper); }
Cell Painter::over(uint32_t ch, V ink, const Cell& was) const { return mark(ch, ink, behind(was)); }

}  // namespace land
