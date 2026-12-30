#include "camera.h"

namespace land {

void Eye::aim(V from, V to, float lens, int cols, int rows) {
    at = from; look = to; w = cols; h = rows;
    ahead = unit(to - from);
    right = cross({0, 1, 0}, ahead);
    right = size(right) < 1e-4f ? V {1, 0, 0} : unit(right);
    up = cross(ahead, right);
    fx = w / 2.f / std::tan(clamp(lens, .5f, 140) * kTurn / 2);
    fy = fx / 2;                                // a cell is twice as tall as it is wide
}
V Eye::way(float x, float y) const { return unit(ahead + right * ((x - w / 2.f) / fx) - up * ((y - h / 2.f) / fy)); }
bool Eye::place(V p, float& x, float& y, float& far) const {
    const V d = p - at;
    far = dot(d, ahead);
    if (far < .2f) return false;
    x = w / 2.f + dot(d, right) / far * fx;
    y = h / 2.f - dot(d, up) / far * fy;
    return true;
}

namespace {
struct Pose { float n[10]; };                   // the place looked at, then log distance, bearing, height angle, lens, and where the eye is
Pose posed(const Shot& s, double t, const Where& where) {
    V look = s.look, eye = s.eye;
    if (!s.follow.empty()) {
        look = where(s.follow, t);
        const float a = (180 + s.around + s.turn * (float) (t - s.at)) * kTurn;
        eye = look + V {std::sin(a) * s.away, s.up, std::cos(a) * s.away};
    }
    if (!s.from.empty()) eye = where(s.from, t);
    if (!s.lookAt.empty()) look = where(s.lookAt, t);
    if (!s.from.empty()) look = eye + unit(look - eye) * .5f;       // a head turns where it is, it does not swing round what it saw
    const V d = eye - look;
    const float n = std::max(size(d), .05f);
    return {{look.x, look.y, look.z, std::log(n), std::atan2(d.x, d.z) / kTurn, std::asin(clamp(d.y / n, -1, 1)) / kTurn, s.lens, eye.x, eye.y, eye.z}};
}
}  // namespace

Eye filmed(const std::vector<Shot>& shots, double t, int w, int h, const Where& where) {
    static const std::vector<Shot> plain(1);
    const auto& all = shots.empty() ? plain : shots;
    int i = 0;
    const int n = (int) all.size();
    while (i + 1 < n && all[i + 1].at <= t) ++i;
    int first = i, last = i;                    // the shots this movement is made of: from one cut to the next
    while (first > 0 && !all[first].cut) --first;
    while (last + 1 < n && !all[last + 1].cut) ++last;
    const int j = std::min(i + 1, last), before = std::max(i - 1, first), after = std::min(j + 1, last);
    Pose p[4] = {posed(all[before], t, where), posed(all[i], t, where), posed(all[j], t, where), posed(all[after], t, where)};
    for (int side : {0, 2, 3}) {                // bearings go the short way round
        const float from = side == 3 ? p[2].n[4] : p[1].n[4];
        p[side].n[4] = from + std::remainder(p[side].n[4] - from, 360.f);
    }
    Pose o = p[1];
    if (j > i) {
        const double a = all[before].at, b = all[i].at, c = all[j].at, d = all[after].at, span = std::max(1e-3, c - b);
        const float u = clamp((float) ((t - b) / span)), u2 = u * u, u3 = u2 * u;
        for (int k = 0; k < 10; ++k) {
            const float step = p[2].n[k] - p[1].n[k];
            auto slope = [&](float x, float y, double from, double to) { return to - from < 1e-3 ? 0.f : (float) ((y - x) / (to - from) * span); };
            float m0 = before == i ? step * .4f : slope(p[0].n[k], p[2].n[k], a, c), m1 = after == j ? step * .4f : slope(p[1].n[k], p[3].n[k], b, d);
            if (m0 * step <= 0) m0 = 0; else if (std::fabs(m0) > 2.5f * std::fabs(step)) m0 = 2.5f * step;     // no swinging past a shot
            if (m1 * step <= 0) m1 = 0; else if (std::fabs(m1) > 2.5f * std::fabs(step)) m1 = 2.5f * step;
            o.n[k] = (2 * u3 - 3 * u2 + 1) * p[1].n[k] + (u3 - 2 * u2 + u) * m0 + (3 * u2 - 2 * u3) * p[2].n[k] + (u3 - u2) * m1;
        }
    }
    const float hand = mix(all[i].drift, all[j].drift, j > i ? clamp((float) ((t - all[i].at) / std::max(1e-3, all[j].at - all[i].at))) : 0);
    const float r = std::exp(o.n[3]), a = o.n[4] * kTurn, e = o.n[5] * kTurn, s = (float) t;
    const V look {o.n[0], o.n[1], o.n[2]};
    const V shake {std::sin(s * .61f) + .5f * std::sin(s * 1.37f + 1), .7f * std::sin(s * .83f + 2) + .3f * std::sin(s * 1.9f), std::sin(s * .47f + 4)};
    // Round what is looked at, or straight from place to place: a head that turns where it stands does not swing out behind itself.
    const V back = V {std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)} * r;
    auto apart = [&](int k) { return size(V {p[2].n[k] - p[1].n[k], p[2].n[k + 1] - p[1].n[k + 1], p[2].n[k + 2] - p[1].n[k + 2]}); };
    const float straight = j > i ? ease((1 - apart(7) / std::max(apart(0), 1e-3f)) / .65f) : 0;
    const V off = (V {o.n[7], o.n[8], o.n[9]} - (look + back)) * straight;
    Eye eye;
    eye.aim(look + back + off + shake * hand, look + off + shake * (hand * .4f), o.n[6], w, h);
    return eye;
}

}  // namespace land
