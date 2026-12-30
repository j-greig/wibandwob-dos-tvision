#include "ray.h"

namespace land {

namespace {

bool walk(const Grid& g, V off, const Arrive* arrive, V from, V way, float reach, Hit& best, const Part* part = nullptr) {
    const float o[3] = {from.x - off.x + g.W / 2, from.y - off.y, from.z - off.z + g.D / 2}, d[3] = {way.x, way.y, way.z};
    const int n[3] = {g.W, std::min(g.H, g.full), g.D};
    float in = 0, out = std::min(reach, best.far), inv[3], low[3] {0, 0, 0}, high[3] {(float) n[0], (float) n[1], (float) n[2]};
    if (part) {
        low[0] = std::max(low[0], part->x0 - off.x + g.W / 2); high[0] = std::min(high[0], part->x1 - off.x + g.W / 2);
        low[2] = std::max(low[2], part->z0 - off.z + g.D / 2); high[2] = std::min(high[2], part->z1 - off.z + g.D / 2);
        if (low[0] >= high[0] || low[2] >= high[2]) return false;
    }
    int face = 0;
    for (int k = 0; k < 3; ++k) {
        inv[k] = std::fabs(d[k]) < 1e-8f ? (d[k] < 0 ? -1e8f : 1e8f) : 1 / d[k];
        float a = (low[k] - o[k]) * inv[k], b = (high[k] - o[k]) * inv[k];
        if (a > b) std::swap(a, b);
        if (a > in) { in = a; face = k; }
        out = std::min(out, b);
    }
    if (in >= out) return false;
    int c[3], step[3];
    float next[3], each[3];
    for (int k = 0; k < 3; ++k) {
        c[k] = std::max(0, std::min(n[k] - 1, (int) std::floor(o[k] + d[k] * (in + 1e-4f))));
        step[k] = d[k] >= 0 ? 1 : -1;
        each[k] = std::fabs(inv[k]);
        next[k] = (c[k] + (d[k] >= 0) - o[k]) * inv[k];
    }
    float t = in;
    while (t < out) {
        const size_t i = ((size_t) c[2] * g.W + c[0]) * g.H + c[1];
        if (const int s = g.stuff[i]) {
            if (!arrive || arrive->here(c[0] - g.W / 2, c[1], c[2] - g.D / 2)) {
                best.far = t; best.stuff = s;
                best.face = face == 1 ? (d[1] < 0 ? 2 : 4) : face == 0 ? 1 : 3;
                best.x = c[0] - g.W / 2; best.y = c[1]; best.z = c[2] - g.D / 2;
                best.on = {clamp(o[0] + d[0] * t - c[0]), clamp(o[1] + d[1] * t - c[1]), clamp(o[2] + d[2] * t - c[2])};
                best.owner = g.owner[i];
                return true;
            }
        }
        const int k = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
        t = next[k];
        next[k] += each[k];
        c[k] += step[k];
        face = k;
        if (c[k] < 0 || c[k] >= n[k]) break;
    }
    return false;
}

}  // namespace

Hit cast(const Solid& s, V from, V way, float reach, const Part* part) {
    Hit h;
    if (s.ground) walk(*s.ground, {}, &s.arrive, from, way, reach, h, part);
    for (size_t i = 0; i < s.loose.size(); ++i)
        if (walk(*s.loose[i].grid, s.loose[i].at, nullptr, from, way, reach, h, part)) { h.body = (int) i; h.owner = s.loose[i].who; }
    return h;
}

bool blocked(const Solid& s, V from, V way, float reach) {
    Hit h;
    if (s.ground && walk(*s.ground, {}, &s.arrive, from, way, reach, h)) return true;
    for (auto& l : s.loose) if (walk(*l.grid, l.at, nullptr, from, way, reach, h)) return true;
    return false;
}

}  // namespace land
