#include "light.h"

namespace land {

namespace {
struct Key { float hour; uint32_t low, mid, high, sun, shade; float dark; };
const Key kKeys[] = {
    {0, 0x1B2440, 0x0C1230, 0x060818, 0x000000, 0x28304E, 1},
    {4.6f, 0x2A3558, 0x141C40, 0x080C22, 0x000000, 0x303A5C, 1},
    {5.8f, 0xF0A078, 0x7C7C9C, 0x34487C, 0xFFB080, 0x5C6080, .4f},
    {7, 0xFFDCA8, 0xB4D0E4, 0x7CA8DC, 0xFFE4B8, 0x8C98AC, 0},
    {10, 0xBCE4F8, 0x84C0F8, 0x5090EC, 0xFFFAEC, 0xA4B0C0, 0},
    {15, 0xCCE8F4, 0x90C4F4, 0x5C98E8, 0xFFF4DC, 0xA4ACB8, 0},
    {17.4f, 0xFFE0A0, 0xD4D8C8, 0x70A8E4, 0xFFE2AC, 0x9C98A4, 0},
    {18.8f, 0xFFB468, 0xF8BC88, 0x88A4C4, 0xFFC088, 0x8C8494, .05f},
    {19.6f, 0xFF8850, 0xE89880, 0x6C80AC, 0xFF9C68, 0x786C84, .2f},
    {20.2f, 0xE06C54, 0x8C6C88, 0x3C5080, 0x000000, 0x585878, .5f},
    {21.2f, 0x6C5474, 0x2C3460, 0x141C40, 0x000000, 0x383E60, .85f},
    {22.5f, 0x1B2440, 0x0C1230, 0x060818, 0x000000, 0x28304E, 1},
    {24, 0x1B2440, 0x0C1230, 0x060818, 0x000000, 0x28304E, 1},
};
}  // namespace

Day day(double hour, float west, float noon) {
    float h = (float) std::fmod(std::fmod(hour, 24) + 24, 24);
    int i = 0;
    while (kKeys[i + 1].hour < h) ++i;
    const Key &a = kKeys[i], &b = kKeys[i + 1];
    const float u = (h - a.hour) / (b.hour - a.hour);
    auto c = [&](uint32_t p, uint32_t q) { return mix(hex(p), hex(q), u); };
    Day d;
    d.low = c(a.low, b.low); d.mid = c(a.mid, b.mid); d.high = c(a.high, b.high);
    d.sunlight = c(a.sun, b.sun); d.shade = c(a.shade, b.shade);
    d.dark = mix(a.dark, b.dark, u);
    const float along = (h - 6) / 14;
    d.up = noon * std::sin(along * kPi);
    if (along < 0 || along > 1) d.up = -std::fabs(58 * std::sin(clamp(along < 0 ? -along : along - 1, 0, .5f) * kPi));
    const float side = (west + 150 * (1 - clamp(along, -.1f, 1.1f))) * kTurn, up = d.up * kTurn;
    d.sun = {std::sin(side) * std::cos(up), std::sin(up), std::cos(side) * std::cos(up)};
    if (d.up <= 0) d.sunlight = {};
    return d;
}

Day dayWith(V sun) {
    const float up = std::asin(clamp(sun.y, -1, 1)) / kTurn, off = 14 * std::asin(clamp(std::fabs(up) / 58)) / kPi;
    Day d = day(up > 0 ? 20 - off : 20 + off, 0);
    d.sun = sun; d.up = up;
    if (up <= 0) d.sunlight = {};
    return d;
}

V sky(const Day& d, const Air& a, V way, double t, bool sun) {
    const float up = std::asin(clamp(way.y, -1, 1)) / kTurn, side = std::atan2(way.x, way.z) / kTurn;
    float u = clamp(up / 42);
    if (a.squares) u = std::floor(u * 9) / 9;
    V c = u < .4f ? mix(d.low, d.mid, u / .4f) : mix(d.mid, d.high, (u - .4f) / .6f);
    c = times(c, a.tint);
    if (up < 0) c = mix(c, V {.03f, .04f, .09f}, clamp(-up / 30) * .85f);           // under the edge of the world
    if (way.y > .03f && a.clouds > 0) {                                             // square clouds on a ceiling
        const float k = 26 / way.y, x = way.x * k + (float) t * .7f, z = way.z * k;
        if (k < 260 && noise(x / 15, z / 11, 77) * .7f + .3f * chance((int) std::floor(x / 6), (int) std::floor(z / 5), 78) > 1 - a.clouds * 1.9f)
            c = mix(c, mix(mix(V {1, 1, 1}, d.sunlight, .35f), d.shade, d.dark > .3f ? .9f : .1f), .75f * clamp((260 - k) / 90));
    }
    if (a.stars > 0 && d.dark > .35f && std::fabs(up) < 80) {
        const int i = (int) std::floor(side * 1.1f), j = (int) std::floor(up * 1.1f);
        if (chance(i, j, 5) > .988f && std::sin(t * 2 + i) > -.8) c = mix(c, V {1, 1, .92f}, clamp((d.dark - .35f) * 1.8f) * (.5f + .5f * chance(i, j, 6)));
    }
    if (sun && d.up > -6) {
        const float s = std::atan2(d.sun.x, d.sun.z) / kTurn, dx = std::remainder(side - s, 360.f), dy = up - d.up, half = 4.2f;
        const float edge = std::max(std::fabs(dx), std::fabs(dy));
        if (edge < half) c = V {1, .95f, .62f};
        else if (edge < half * 1.7f) c = mix(c, V {1, .92f, .6f}, .35f);
    }
    if (d.dark > .6f) {                                                             // the moon, across from where the sun went
        const float dx = std::remainder(side - (a.west + 38), 360.f), dy = up - 27;
        if (std::max(std::fabs(dx), std::fabs(dy)) < 3 && !(dx > 0 && dy > 0)) c = V {.93f, .93f, .86f};
    }
    return c;
}

V rainbow(const Day& d, V way, V under, float strength, float wide) {
    if (d.up <= 0 || strength <= 0) return under;
    static const V kBands[6] = {hex(0xFF5555), hex(0xFFAA00), hex(0xFFFF55), hex(0x55FF55), hex(0x5555FF), hex(0xAA00AA)};        // from the outside in
    const float off = std::acos(clamp(-dot(way, d.sun), -1, 1)) / kTurn, u = (42 + wide / 2 - off) / wide;
    if (u >= 0 && u < 1) return mix(under, kBands[(int) (u * 6)], strength);
    if (u >= 1) return mix(under, V {1, 1, 1}, .16f * strength);         // the sky inside it is lighter
    return under;
}

V lit(const Solid& s, const Day& d, const std::vector<Lamp>& lamps, const std::vector<Post>& posts, V at, V out) {
    const V off = at + out * .02f;
    const V side = std::fabs(out.y) > .5f ? V {1, 0, 0} : cross(out, V {0, 1, 0}), other = cross(side, out);
    float open = 0;                                                                 // corners and hollows are darker
    for (int q = 0; q < 4; ++q) {
        const float a = q * kPi / 2 + .6f;
        open += !blocked(s, off, unit(out * .75f + side * std::cos(a) + other * std::sin(a)), 3.5f);
    }
    V light = d.shade * ((.62f + .38f * open / 4) * (out.y > .5f ? 1.15f : out.y < -.5f ? .6f : .92f));
    float sun = d.up > 0 ? dot(out, d.sun) : 0;
    if (out.y > .5f) sun = std::max(sun, d.up > 0 ? .34f : 0);                      // a low sun still warms the ground
    if (sun > .02f && !blocked(s, off, d.sun, 90)) {
        for (auto& p : posts) {
            const float x = p.feet.x - off.x, z = p.feet.z - off.z, flat = std::hypot(d.sun.x, d.sun.z);
            const float along = (x * d.sun.x + z * d.sun.z) / std::max(flat, 1e-4f), aside = std::fabs(x * d.sun.z - z * d.sun.x) / std::max(flat, 1e-4f);
            const float high = off.y + along * d.sun.y / std::max(flat, 1e-4f);
            if (along > -.4f && aside < p.wide && high > p.feet.y - .3f && high < p.feet.y + p.tall) { sun *= .15f; break; }
        }
        light = light + d.sunlight * (sun * .85f);
    }
    for (auto& l : lamps) {
        const V v = l.at - off;
        const float far = size(v);
        if (far > l.reach) continue;
        const V way = v * (1 / std::max(far, 1e-4f));
        const float face = std::max(.25f, dot(out, way)), k = 1 - far / l.reach;
        if (dot(out, way) < -.1f || blocked(s, off, way, far - 1.1f)) continue;
        light = light + l.colour * (face * k * k * 3.2f);
    }
    return light;
}

}  // namespace land
