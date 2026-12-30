#include "bend.h"

namespace land {

namespace {
const float kCrust = 5;                         // below this much ground the ball is solid
int cell(float v) { return (int) std::floor(v); }
}  // namespace

// The ball ----------------------------------------------------------------------------------------------------------
// Distances from the middle of the ground are kept, so its edge is the far side of the ball.

V Bend::in(V p) const {
    if (!ball()) return p;
    const V v = p - middle();
    const float flat = std::hypot(v.x, v.z), r = size(v), d = std::atan2(flat, v.y) / curve, k = flat > 1e-6f ? d / flat : 0;
    return {.5f + v.x * k, r - 1 / curve + level, .5f + v.z * k};
}

Hit Bend::castBall(const Solid& s, V from, V way, float reach, V& flatAt) const {
    Hit h;
    float top = (float) s.ground->full;
    for (auto& l : s.loose) top = std::max(top, l.at.y + l.grid->H);
    const V v = from - middle();
    const float r = 1 / curve + top - level, b = dot(v, way), c = dot(v, v) - r * r, under = b * b - c;
    if (under <= 0) return h;
    float t = std::max(0.f, -b - std::sqrt(under)), was = t;
    const float end = std::min(reach, -b + std::sqrt(under));
    struct Found { int stuff {0}, owner {0}, body {-1}; int c[3]; V on; };
    auto look = [&](V g) {
        Found f;
        auto in = [&](const Grid& q, V off, int body, int who) {
            const V p = g - off;
            const int x = cell(p.x), y = cell(p.y), z = cell(p.z), k = q.get(x, y, z);
            if (k && (body >= 0 || s.arrive.here(x, y, z))) f = {k, body < 0 ? q.owner[q.at(x, y, z)] : who, body, {x, y, z}, {p.x - x, p.y - y, p.z - z}};
        };
        in(*s.ground, {}, -1, 0);
        for (size_t i = 0; i < s.loose.size() && !f.stuff; ++i) in(*s.loose[i].grid, s.loose[i].at, (int) i, s.loose[i].who);
        if (!f.stuff && g.y < level - kCrust) f = {1, 0, -1, {cell(g.x), cell(level - kCrust) - 1, cell(g.z)}, {g.x - cell(g.x), 1, g.z - cell(g.z)}};
        return f;
    };
    while (t < end) {
        const V g = in(from + way * t);
        if (g.y >= top + .3f) { was = t; t += std::max(.15f, (g.y - top) * .8f); continue; }
        const Found f = look(g);
        if (!f.stuff) { was = t; t += .14f + .003f * t; continue; }
        float a = was, z = t;                   // it is between these two: near enough after six halvings
        for (int k = 0; k < 6; ++k) { const float m = (a + z) / 2; if (look(in(from + way * m)).stuff) z = m; else a = m; }
        const V o = in(from + way * a);
        flatAt = in(from + way * z);
        const Found q = look(flatAt);
        const V off = q.body < 0 ? V {} : s.loose[q.body].at;
        h.far = z; h.stuff = q.stuff; h.owner = q.owner; h.body = q.body;
        h.x = q.c[0]; h.y = q.c[1]; h.z = q.c[2];
        h.face = cell(o.y - off.y) > h.y ? 2 : cell(o.x - off.x) != h.x ? 1 : cell(o.z - off.z) != h.z ? 3 : cell(o.y - off.y) < h.y ? 4 : 2;
        h.on = {clamp(q.on.x), clamp(q.on.y), clamp(q.on.z)};
        return h;
    }
    return h;
}

// Folds -------------------------------------------------------------------------------------------------------------

Turn Bend::folded(char side, int many) const {
    Turn t;
    for (auto& l : lines) {
        if (l.side != side || many-- <= 0) continue;
        const float c = std::cos(l.turn * kTurn), s = std::sin(l.turn * kTurn), way = side == 'e' || side == 'n' ? 1.f : -1.f;
        const bool x = side == 'e' || side == 'w';
        Turn q;
        if (x) { q.x = {c, s * way, 0}; q.y = {-s * way, c, 0}; } else { q.z = {0, s * way, c}; q.y = {0, c, -s * way}; }
        const V hinge = x ? V {l.where, l.y, 0} : V {0, l.y, l.where};
        q.o = hinge - q.way(hinge);
        t = {t.way(q.x), t.way(q.y), t.way(q.z), t.o + t.way(q.o)};
    }
    return t;
}

Turn Bend::at(V p) const {
    if (ball()) {
        const float dx = p.x - .5f, dz = p.z - .5f, d = std::hypot(dx, dz), a = std::min(d * curve, kPi), c = std::cos(a), s = std::sin(a);
        const float ex = d > 1e-5f ? dx / d : 1, ez = d > 1e-5f ? dz / d : 0;
        const V up {ex * s, c, ez * s}, out {ex * c, -s, ez * c}, aside {-ez, 0, ex};
        return {out * ex - aside * ez, up, out * ez + aside * ex, {}};
    }
    for (char side : {'e', 'w', 'n', 's'}) {
        const float v = side == 'e' || side == 'w' ? p.x : p.z;
        int many = 0;
        for (auto& l : lines) many += l.side == side && (side == 'e' || side == 'n' ? v >= l.where : v < l.where);
        if (many) return folded(side, many);
    }
    return {};
}

V Bend::out(V p) const {
    if (flat()) return p;
    const Turn t = at(p);
    return ball() ? middle() + t.y * (1 / curve + p.y - level) : t.o + t.way(p);
}

float Bend::open(V p) const {
    float k = 1;
    for (auto& l : lines) {
        if (std::fabs(l.turn) <= 90) continue;
        float next = 1e9f, before = -1e9f;      // the page before this line and the one after it
        const float sign = l.side == 'e' || l.side == 'n' ? 1.f : -1.f, v = (l.side == 'e' || l.side == 'w' ? p.x : p.z) * sign, at1 = l.where * sign;
        for (auto& m : lines) if (m.side == l.side) { const float q = m.where * sign; if (q > at1) next = std::min(next, q); if (q < at1) before = std::max(before, q); }
        if (v >= before && v < next) k = std::min(k, std::sin(clamp((180 - std::fabs(l.turn)) / 90) * kPi / 2));
    }
    return k;
}

Hit Bend::cast(const Solid& s, V from, V way, float reach, V& flatAt) const {
    if (ball()) return castBall(s, from, way, reach, flatAt);
    Hit best;
    auto page = [&](char side, int many, Part part) {
        const Turn t = folded(side, many);
        const V o = t.back(from - t.o), d = t.back(way);
        const Hit h = land::cast(s, o, d, std::min(reach, best.far), &part);
        if (h) { best = h; flatAt = o + d * h.far; }
    };
    const float far = 1e6f;
    Part mid {-far, far, -far, far};
    for (auto& l : lines) {
        if (l.side == 'e') mid.x1 = std::min(mid.x1, l.where);
        if (l.side == 'w') mid.x0 = std::max(mid.x0, l.where);
        if (l.side == 'n') mid.z1 = std::min(mid.z1, l.where);
        if (l.side == 's') mid.z0 = std::max(mid.z0, l.where);
    }
    page('e', 0, mid);
    for (char side : {'e', 'w', 'n', 's'}) {
        std::vector<float> at;
        for (auto& l : lines) if (l.side == side) at.push_back(l.where);
        for (size_t i = 0; i < at.size(); ++i) {
            const bool more = i + 1 < at.size();
            Part p = side == 'e' || side == 'w' ? Part {-far, far, -far, far} : Part {mid.x0, mid.x1, -far, far};     // a corner goes with east or west
            if (side == 'e') { p.x0 = at[i]; if (more) p.x1 = at[i + 1]; }
            if (side == 'w') { p.x1 = at[i]; if (more) p.x0 = at[i + 1]; }
            if (side == 'n') { p.z0 = at[i]; if (more) p.z1 = at[i + 1]; }
            if (side == 's') { p.z1 = at[i]; if (more) p.z0 = at[i + 1]; }
            page(side, (int) i + 1, p);
        }
    }
    return best;
}

}  // namespace land
