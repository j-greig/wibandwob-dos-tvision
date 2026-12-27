// The picture of a place at a time: rays for the ground, water and sky, then whoever stands in it, then weather and words.
#include <cstring>

#include "place.h"

namespace land {

Place::Place() : pieces(stuffs), base(128, 56, 128), floor((size_t) 128 * 128, 0) {}

double Place::length() const {
    if (told < 0) return -told;
    return std::max({told, hour.last(), sea.last(), fog.last(), reach.last(), shots.empty() ? 0 : shots.back().at}) + 2;
}

void Place::put(int x, int y, int z, int stuff, double at) {
    if (!base.inside(x, y, z)) return;
    if (at <= 0) { base.set(x, y, z, stuff, number()); nowAt = -1; return; }
    changes.push_back({at, base.at(x, y, z), (uint8_t) stuff, (uint16_t) number()});
    sorted = false;
}
void Place::groundAt(double t) {
    if (!sorted) { std::stable_sort(changes.begin(), changes.end(), [](const Change& a, const Change& b) { return a.at < b.at; }); sorted = true; nowAt = -1; }
    if (nowAt < 0 || t < nowAt) {
        now = base;
        for (auto& c : changes) if (c.stuff) now.full = std::max(now.full, (int) (c.index % base.H) + 1);
        done = 0;
    }
    for (; done < changes.size() && changes[done].at <= t; ++done) { now.stuff[changes[done].index] = changes[done].stuff; now.owner[changes[done].index] = changes[done].owner; }
    nowAt = t;
}
int Place::floorAt(float x, float z) const {
    const int i = (int) std::floor(x + .5f), k = (int) std::floor(z + .5f);
    return base.inside(i, 0, k) ? floor[column(i, k)] : 0;
}
const Place::Being* Place::who(const std::string& name) const { for (auto& b : beings) if (b.name == name) return &b; return nullptr; }

float Place::Raft::deck(float dx, float dz) const {     // the first top with air over it
    const int x = (int) std::floor(dx + .5f), z = (int) std::floor(dz + .5f);
    bool in = false;
    for (int y = 0; y < piece.H; ++y) { if (piece.get(x, y, z)) in = true; else if (in) return (float) y; }
    return in ? (float) piece.H : 0;
}

// Blocks are centred on whole numbers here: a being at 3 stands in the middle of block 3, which the grid keeps from 3 to 4.
V Place::stand(const Being& b, double t, bool& walking, bool& sitting) const {
    walking = sitting = false;
    for (auto& s : b.sits) if (s.first <= t) sitting = s.second;
    size_t i = 0;
    while (i + 1 < b.steps.size() && b.steps[i + 1].at <= t) ++i;
    auto rides = [&](const Step& s, double when) {
        V v = s.to;
        for (auto& r : rafts) if (r.name == s.on) {
            const V a = r.at.now(when);
            v = {a.x + s.to.x, a.y + r.deck(s.to.x, s.to.z) + r.bob * std::sin((float) when * 1.3f), a.z + s.to.z};
        }
        return v;
    };
    std::function<V(size_t, double)> place = [&](size_t k, double when) -> V {
        const Step& s = b.steps[k];
        if (s.kind == 2) return rides(s, when);
        if (s.kind == 1 || k == 0) return s.to;
        const float u = clamp((float) ((when - s.at) / std::max(.05, s.over)));
        if (u >= 1) return s.to;
        const V from = place(k - 1, s.at);
        V v = mix(from, s.to, mix(u, ease(u), .35f));
        v.y = s.to.y < 0 && b.steps[k - 1].kind != 2 ? -1 : s.to.y < 0 ? -1 : mix(from.y < 0 ? floorAt(from.x, from.z) : from.y, s.to.y, u);
        return v;
    };
    const Step& s = b.steps[i];
    V v = place(i, t);
    walking = s.kind == 0 && t < s.at + s.over;
    if (walking) sitting = false;
    if (v.y < 0) {                                      // on the ground: a step up takes a moment
        float sum = 0;
        int n = 0;
        for (int k = -2; k <= 2; ++k) {
            V q = walking ? place(i, clamp((float) (t + k * .09), (float) s.at, (float) (s.at + s.over))) : v;
            int f = floorAt(q.x, q.z);
            const int x = (int) std::floor(q.x + .5f), z = (int) std::floor(q.z + .5f);
            for (int y = f; y > 0 && nowAt >= 0; --y) if (now.get(x, y - 1, z)) { f = y; break; }      // the ground may have gone
            sum += f; ++n;
        }
        v.y = sum / n;
    }
    v.y += b.lift;
    return v;
}
V Place::faceOf(const std::string& name, double t) const {
    if (const Being* b = who(name)) { bool w, s; V v = stand(*b, t, w, s); return v + V {.5f, b->card->tall * (b->card->solid ? .6f : .78f), .5f}; }
    for (auto& r : rafts) if (r.name == name) return r.at.now(t) + V {.5f, r.piece.H * .5f, .5f};
    return {};
}
const Place::Say* Place::saying(const std::string& name, double t) const {
    for (auto& s : says) if (s.who == name && t >= s.at && t < s.at + s.over) return &s;
    return nullptr;
}

Solid Place::solidAt(double t) const {
    Solid s;
    s.ground = &now;
    s.arrive = {arriveX, arriveZ, reach.now(t)};
    for (auto& r : rafts) { V a = r.at.now(t); a.y += r.bob * std::sin((float) t * 1.3f); s.loose.push_back({&r.piece, a, r.who}); }
    for (auto& f : falls) if (t >= f.at && t < f.at + f.over) {
        const float u = (float) ((t - f.at) / f.over);
        s.loose.push_back({&f.piece, f.to + V {0, f.from * (1 - u * u), 0}, f.who});
    }
    return s;
}

namespace {
struct Spot { V colour; Hit hit; float far {1e9f}; bool wet {false}; V at; };
const V kOut[5] = {{}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, -1, 0}};
int kin(int face) { return face == 2 || face == 4 ? 1 : face == 1 ? 0 : 2; }
}  // namespace

Frame Place::frame(double t, int w, int h) {
    groundAt(t);
    if (!painter) painter.reset(new Painter(*mode(modeName)));
    const Solid solid = solidAt(t);
    const Day d = day(hour.now(t), air.west);
    const float water = sea.now(t), far = fog.now(t);
    const bool wet = water > -900;
    const Eye eye = [&] {
        Eye e = filmed(shots, t, w, h, [&](const std::string& n, double s) { return faceOf(n, s); });
        const int x = (int) std::floor(e.at.x), z = (int) std::floor(e.at.z);       // never inside the ground
        int y = (int) std::floor(e.at.y - .4f);
        while (y < now.H && now.get(x, y, z)) ++y;
        if (y > (int) std::floor(e.at.y - .4f)) e.at.y = y + .6f;
        if (wet) e.at.y = std::max(e.at.y, water + .5f);
        return e;
    }();

    // Lights: the ones carried and placed, and the pieces that glow.
    std::vector<Lamp> lamps;
    for (auto& f : fires) if (t >= f.from && t < f.to) lamps.push_back({f.on.empty() ? f.at + V {.5f, .5f, .5f} : faceOf(f.on, t) + V {.8f, -1, -.4f}, f.colour * (.94f + .06f * std::sin((float) t * 9 + f.line)), f.reach});
    std::vector<V> lit1;
    const float dusk = clamp(d.dark * 1.5f - .1f);
    if (dusk > 0) {
        std::vector<bool> glows(256);
        bool any = false;
        for (size_t i = 0; i < stuffs.all.size(); ++i) if (stuffs.all[i].glow) glows[i] = any = true;
        std::vector<std::pair<float, Lamp>> found;
        for (size_t i = 0; any && i < now.stuff.size(); ++i) if (now.stuff[i] && glows[now.stuff[i]]) {
            const int y = (int) (i % now.H), x = (int) (i / now.H % now.W) - now.W / 2, z = (int) (i / now.H / now.W) - now.D / 2;
            const float on = clamp((dusk - .75f * chance(x, z, 61)) * 6);
            if (on > 0) found.push_back({size(V {(float) x, (float) y, (float) z} - eye.at), {{x + .5f, y + .5f, z + .5f}, V {1, .72f, .36f} * on, 12}});
        }
        for (auto& l : solid.loose) for (size_t i = 0; any && i < l.grid->stuff.size(); ++i) if (l.grid->stuff[i] && glows[l.grid->stuff[i]])
            found.push_back({0, {l.at + V {i / l.grid->H % l.grid->W - l.grid->W / 2 + .5f, i % l.grid->H + .5f, float(i / l.grid->H / l.grid->W) - l.grid->D / 2 + .5f}, V {1, .72f, .36f} * dusk, 12}});
        std::sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first < b.first; });
        for (size_t i = 0; i < found.size() && i < 24; ++i) lamps.push_back(found[i].second);
    }
    struct Shown { const Being* b; V feet; bool walks, sits; };
    std::vector<Shown> shown;
    std::vector<Post> posts;
    for (auto& b : beings) if (t >= b.from && t < b.gone) {
        Shown s {&b, {}, false, false};
        s.feet = stand(b, t, s.walks, s.sits) + V {.5f, 0, .5f};
        shown.push_back(s);
        posts.push_back({s.feet, b.card->tall * .9f, b.card->solid ? b.card->tall * .3f : .7f});
    }

    // The colour a ray comes back with.
    const V up {0, 1, 0};
    auto ground = [&](const Hit& k, V at) {
        const Stuff& s = stuffs.all[k.stuff];
        const V sign = kOut[k.face] * ((k.face == 1 && at.x < k.x + .5f + (k.body >= 0 ? solid.loose[k.body].at.x : 0)) || (k.face == 3 && at.z < k.z + .5f + (k.body >= 0 ? solid.loose[k.body].at.z : 0)) ? -1.f : 1.f);
        V c = k.face == 2 ? s.top : s.side;
        if (s.lip && k.face != 2 && k.on.y > .68f) c = s.top * .9f;
        c = c * (1 + (.14f * chance(k.x, k.z, k.y) - .07f) * s.grain * clamp(1.3f - k.far / 45));         // far off, a hill is one thing and not a thousand
        if (s.glow) return mix(c, s.top, .5f) * mix(.9f, 1.15f, dusk);
        const V light = lit(solid, d, lamps, posts, at, sign);
        c = times(c, light);
        if (wet && at.y < water + .25f) c = mix(c, seaColour * .8f, .4f);
        return c;
    };
    auto haze = [&](V c, float at, V way) {
        const float u = clamp((at - far * .35f) / (far * .65f));
        if (u <= 0) return c;
        return mix(c, sky(d, Air {air.west, 0, 0, air.tint, air.squares}, unit(V {way.x, std::max(0.f, way.y), way.z}), t, false), std::pow(u, .8f));
    };
    auto look = [&](V from, V way) {
        Spot s;
        s.hit = cast(solid, from, way, std::min(far, 320.f));
        if (wet && way.y < -1e-4f) {
            const float at = (water - from.y) / way.y;
            if (at > 0 && at < s.hit.far) {
                const V p = from + way * at;
                const float bx = std::floor(p.x * 1.5f), bz = std::floor(p.z * 1.5f), near1 = clamp(30 / (at + 6));
                const float a = noise(bx * .35f + (float) t * .5f, bz * .5f, 21) - .5f, b = noise(bx * .4f, bz * .35f - (float) t * .6f, 22) - .5f;
                const float calm = clamp(45 / (at + 12), .12f, 1);              // far waves are too small to see
                const V n = unit(V {a * .22f * calm, 1, b * .3f * calm});
                V back = way - n * (2 * dot(way, n));
                back.y = std::max(back.y, .02f);
                back = unit(back);
                const Hit r = cast(solid, p + up * .02f, back, 70);
                V seen = r ? times(r.face == 2 ? stuffs.all[r.stuff].top : stuffs.all[r.stuff].side, d.shade + d.sunlight * .4f) : sky(d, Air {air.west, air.clouds * .7f, 0, air.tint, air.squares}, back, t);
                if (r && stuffs.all[r.stuff].glow) seen = stuffs.all[r.stuff].top;
                const float skim = std::pow(1 - clamp(-dot(way, n)), 3.f);
                V deep = times(seaColour * 1.25f, d.shade + d.sunlight * .45f);
                if (s.hit) { const float down = (s.hit.far - at); deep = mix(ground(s.hit, from + way * s.hit.far), deep, clamp(.35f + down * .22f)); }
                for (auto& l : lamps) { const float q = 1 - size(l.at - p) / (l.reach * 1.2f); if (q > 0) deep = deep + l.colour * (q * q * .5f); }
                s.colour = mix(deep, seen, .18f + .72f * skim) + V {1, 1, 1} * (a * .10f * near1);
                s.wet = true; s.far = at; s.at = p;
                s.colour = haze(s.colour, std::min(at, far), way);
                if (far > 1e4f) s.colour = mix(s.colour, d.low, clamp((at - 90) / 400) * .8f);
                return s;
            }
        }
        if (s.hit) { s.far = s.hit.far; s.at = from + way * s.far; s.colour = haze(ground(s.hit, s.at), s.far, way); }
        else s.colour = far < 1e4f ? mix(sky(d, air, way, t), haze({}, 1e9f, way), clamp(1 - way.y * 3) * clamp(200 / far)) : sky(d, air, way, t);
        return s;
    };
    std::vector<Spot> spots((size_t) w * h * 2);
    for (int y = 0; y < h * 2; ++y) for (int x = 0; x < w; ++x) spots[(size_t) y * w + x] = look(eye.at, eye.way(x + .5f, y / 2.f + .25f));

    // Colours to characters. Marks belong to their block, so they move with it.
    Frame f;
    f.w = w; f.h = h;
    f.cells.resize((size_t) w * h);
    f.owners.resize((size_t) w * h);
    std::vector<float> depth((size_t) w * h);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const size_t i = (size_t) y * w + x;
        const Spot &a = spots[(size_t) (2 * y) * w + x], &b = spots[(size_t) (2 * y + 1) * w + x];
        Cell& c = f.cells[i];
        const V both = mix(a.colour, b.colour, .5f);
        depth[i] = std::max(a.far, b.far) * dot(eye.way(x + .5f, y + .5f), eye.ahead);
        f.owners[i] = (uint16_t) b.hit.owner;
        const bool same = a.hit.stuff == b.hit.stuff && a.hit.face == b.hit.face && a.hit.body == b.hit.body && a.wet == b.wet;
        if (!same) { c = painter->halves(a.colour, b.colour); continue; }
        if (a.wet) {
            const float cells = eye.fx / a.far;
            const int u = (int) std::floor(b.at.x * 2 + std::sin((float) t * .8f + b.at.z)), v = (int) std::floor(b.at.z * 2);
            if (cells > .8f && chance(u, v, (int) (t * 1.4 + chance(u, v) * 3)) > .86f) c = painter->mark(chance(u, v, 9) > .5f ? '~' : 0x2248, mix(both, V {1, 1, 1}, .45f), both);
            else c = painter->flat(both);
            continue;
        }
        if (!a.hit) { c = std::fabs(a.colour.x + a.colour.y + a.colour.z - b.colour.x - b.colour.y - b.colour.z) > .5f ? painter->halves(a.colour, b.colour) : painter->flat(both); continue; }
        const Stuff& s = stuffs.all[b.hit.stuff];
        const float cells = eye.fx / b.far;             // how many cells wide a block is here
        const bool block = a.hit.x == b.hit.x && a.hit.y == b.hit.y && a.hit.z == b.hit.z;
        if (s.glow && cells >= 4) {                     // near by, a lamp is panes of light in a frame, not one flat patch
            const V& o = b.hit.on;
            const float p = kin(b.hit.face) == 0 ? o.z : o.x, q = b.hit.face == 2 ? o.z : o.y, thin = std::max(.09f, .8f / cells);
            if (std::min(p, 1 - p) < thin || std::min(q, 1 - q) < thin * .5f || std::fabs(p - .5f) < thin * .5f) { c = painter->flat(times(both, V {.62f, .30f, .06f})); continue; }
        }
        if (cells >= 5) {                    // near by, every block has its edges
            const Hit& r = spots[(size_t) (2 * y + 1) * w + std::min(x + 1, w - 1)].hit;
            const bool beside = r.face == b.hit.face && r.body == b.hit.body && r.stuff && (r.x != b.hit.x || (b.hit.face == 1 && r.z != b.hit.z)) && r.y == b.hit.y;
            if (beside && b.hit.face != 2) { c = painter->mark(0x2502, both * .62f, both); continue; }
            if (!block && b.hit.face != 2) { c = painter->mark(0x2500, both * .62f, both); continue; }
            if (!block && b.hit.face == 2) { c = painter->mark('_', both * .7f, both); continue; }
        }
        const float light = both.x + both.y + both.z;
        if (std::fabs(a.colour.x + a.colour.y + a.colour.z - b.colour.x - b.colour.y - b.colour.z) > .22f + .12f * light) { c = painter->halves(a.colour, b.colour); continue; }       // the rim of a shadow
        const std::vector<uint32_t>& set = b.hit.face == 2 ? s.marks : s.sideMarks;
        if (cells > 1.1f && cells < 60 && !set.empty()) {
            const int n = std::max(1, 1 << (int) std::floor(std::log2(std::max(1.f, cells * .8f))));     // places for marks along a block
            const V& o = b.hit.on;
            const float p = kin(b.hit.face) == 0 ? o.z : o.x, q = b.hit.face == 2 ? o.z : o.y;
            int k = b.hit.x * 71 + b.hit.y * 1013 + (int) std::floor(p * n), m = b.hit.z * 57 + b.hit.face * 7 + (int) std::floor(q * std::max(1, n / 2));
            const float sway = s.leaf ? std::floor((float) t * .9f + chance(k, m, 5) * 5) : 0;
            const float roll = chance(k, m, 31 + (int) sway * 3);
            if (roll < .40f) {
                const uint32_t ch = set[(size_t) (roll / .40f * set.size())];
                if (ch) { c = painter->mark(ch, chance(k, m, 8) < .65f ? both * .62f : mix(both, V {1, 1, .9f}, .4f), both); continue; }
            }
        }
        c = painter->flat(both);
    }

    // Cards, the furthest first.
    auto stamp = [&](int x, int y, float z, uint32_t ch, V ink, const V* paper) {
        if (x < 0 || y < 0 || x >= w || y >= h || depth[(size_t) y * w + x] < z) return false;
        Cell& c = f.cells[(size_t) y * w + x];
        if (paper) c = painter->mark(ch, ink, *paper); else c = painter->over(ch, ink, c);
        return true;
    };
    std::vector<std::pair<float, size_t>> order;
    for (size_t i = 0; i < shown.size(); ++i) order.push_back({-dot(shown[i].feet - eye.at, eye.ahead), i});
    std::sort(order.begin(), order.end());
    for (auto& o : order) {
        const Shown& s = shown[o.second];
        const Card& card = *s.b->card;
        const Say* line = saying(s.b->name, t);
        float x, y, z, hx, hy, hz;
        Seen seen {s.b->name, line ? line->words : "", 0, 0, 0, 0, true};
        const bool ahead = eye.place(s.feet, x, y, z) && eye.place(s.feet + V {0, card.tall, 0}, hx, hy, hz);
        if (!ahead) { f.seen.push_back(seen); continue; }
        float rows = y - hy;
        const float true1 = std::max(rows, .5f);
        if (!card.solid) for (auto& q : says) if (q.who == s.b->name) {            // whoever speaks is near enough to be read
            const float in = ease((float) ((t - q.at + .5) / .5)) * ease((float) ((q.at + q.over + .4 - t) / .4));
            if (in > 0) rows = std::max(rows, mix(rows, 6.2f, in));
        }
        Pick pick = fitting(card, rows);
        pick.into = clamp((pick.into - .5f) * 8 + .5f);         // one size or the other: a shot that stops half way would leave a mixture
        // they keep their own colours, day and night: with 16 colours any light on them would make them somebody else
        const bool few = modeName == "ega" && card.ega.x >= 0;
        const V colour = few ? card.ega : haze(card.colour * mix(1.f, .86f, d.dark), z, eye.ahead), dark = colour * (few ? 0 : .12f);
        const int pose = s.sits ? kSit : s.walks ? ((int) std::floor(t * 3.4 + o.second * .5) % 2 ? kOther : kStep) : kStand;
        const bool blink = std::fmod(t + 1.7 * o.second, 3.9) < .13;
        const int bottom = (int) std::floor(y + .5f) - 1, mid = (int) std::floor(x);
        // Drawn larger than they are, to be read, they would look over a ridge that hides them: then nothing is drawn.
        bool gone = false;
        if (rows > true1 * 1.15f) {
            const int tall1 = std::max(1, (int) std::round(true1)), wide1 = tall1 / 2;
            int all = 0, behind = 0;
            for (int r = 0; r < tall1; ++r) for (int q = -wide1; q <= wide1; ++q) {
                const int cx = mid + q, cy = bottom - r;
                if (cx < 0 || cy < 0 || cx >= w || cy >= h) continue;
                ++all; behind += depth[(size_t) cy * w + cx] < z - .8f;
            }
            gone = behind > .7f * all;
        }
        for (int which = 0; which < 2; ++which) {
            const Drawing& g = card.sizes[which ? pick.b : pick.a];
            if (which && pick.into <= 0) continue;
            const auto& rowsOf = g.poses[pose];
            int cells = 0, hid = 0;
            for (int r = 0; r < g.rows; ++r) for (int q = 0; q < g.cols; ++q) {
                uint32_t ch = rowsOf[r][q];
                const bool in = g.inside[(size_t) r * g.cols + q];
                const int cx = mid - g.cols / 2 + q, cy = bottom - g.rows + 1 + r;
                const bool can = !gone && cx >= 0 && cy >= 0 && cx < w && cy < h && depth[(size_t) cy * w + cx] >= z - .8f;
                if (in && r < g.head) { ++cells; hid += !can; }
                if (ch == ' ' && !in) continue;
                if (pick.a != pick.b && ((in ? .5f : chance(q - g.cols / 2, g.rows - r, 17)) < pick.into) != (which == 1)) continue;        // a face is whole; legs give way cell by cell
                if (ch == '%') {
                    const int beat = (int) std::floor(t * (line && line->sung ? 5 : 9));
                    const float m = chance(beat, (int) o.second, 3);
                    const bool wob = s.b->name == "wob";
                    ch = !line ? (wob ? 0x2500 : 0x25E1) : wob ? (m < .3f ? 0x2500 : m < .65f ? 'v' : 0x25BD) : (m < .3f ? 0x25E1 : m < .6f ? 'o' : 'O');
                }
                if (ch == 0x25D5 && blink) ch = 0x2500;
                if (can) { Cell& c = f.cells[(size_t) cy * w + cx]; c = in ? painter->mark(ch, dark, colour) : painter->over(ch, colour, c); }
            }
            if ((pick.into < .5f) == (which == 0)) seen = {s.b->name, seen.saying, mid + .5f, bottom - g.rows + 1 + g.head * .5f, g.face, cells ? hid / (float) cells : 0, mid - g.face / 2 < 0 || mid + g.face / 2 >= w || bottom - g.rows + 1 < 0 || bottom - g.rows + g.head >= h};
        }
        for (auto& l : fires) if (l.on == s.b->name && t >= l.from && t < l.to) { const Drawing& g = card.sizes[pick.a]; stamp(mid + g.cols / 2 + 1, bottom - g.rows / 3, z - 1, rows > 5 ? 0x25D8 : 0x25AA, V {1, .95f, .5f}, nullptr); }
        f.seen.push_back(seen);
    }
    for (auto& e : eyes) {
        float x, y, z, near1 = 1e9f;
        if (!eye.place(e.at + V {.5f, .5f, .5f}, x, y, z)) continue;
        for (auto& s : shown) near1 = std::min(near1, size(s.feet - e.at));
        const float wide = eye.fx / z;
        const uint32_t ch = near1 < 5 && std::fmod(t + e.line, 3.3) > .13 ? 0x25D5 : 0x2500;
        if (wide > 2.5f) { const int apart = std::max(1, (int) (wide * .28f)); for (int k : {-apart, apart}) stamp((int) x + k, (int) y, z - 1.2f, ch, V {1, 1, .95f}, nullptr); }
    }
    for (auto& s : signs) {
        float x, y, z;
        if (!eye.place(s.at + V {.5f, .5f, .5f}, x, y, z) || eye.fx / z < 2.2f) continue;
        const int n = (int) s.words.size();
        const V board = times(V {.80f, .60f, .36f}, mix(d.shade + d.sunlight * .5f, V {1, 1, 1}, .4f)), ink = board * .2f;
        for (int k = -1; k <= n; ++k) stamp((int) x - n / 2 + k, (int) y, z - 1, k < 0 || k == n ? ' ' : s.words[k], ink, &board);
        for (int k = 1; k < 1 + (int) (eye.fy / z * 2); ++k) stamp((int) x, (int) y + k, z - .5f, 0x2502, board * .7f, nullptr);
    }
    for (auto& b : flocks) for (int k = 0; k < b.many; ++k) {
        const float a = (float) t * (.35f + .1f * chance(k, b.line)) + k * 2.4f, r = b.wide * (.6f + .5f * chance(k, 3));
        float x, y, z;
        if (eye.place(b.at + V {std::cos(a) * r, 1.5f * std::sin(a * 1.7f + k), std::sin(a) * r}, x, y, z))
            stamp((int) x, (int) y, z, std::fmod(t * 2.2 + k * .37, 1) < .5 ? 'v' : 0x02C6, mix(V {.1f, .1f, .15f}, V {.9f, .9f, .9f}, d.dark), nullptr);
    }
    for (auto& q : weathers) if (t >= q.from && t < q.to) {
        const float room = 26, in = clamp((float) (t - q.from) / 3) * clamp((float) (q.to - t) / 3);
        const int n = (int) (q.many * in * (q.kind == 'r' ? 700 : 480));
        for (int k = 0; k < n; ++k) {
            V v = q.kind == 'r' ? V {-1.5f, -17, 0} : q.kind == 'k' ? V {.3f, 1.4f, .2f} : V {.8f, q.kind == 'p' ? -1.1f : -2.2f, .3f};
            V p = V {chance(k, 1), chance(k, 2), chance(k, 3)} * room + v * (float) t;
            if (q.kind != 'r') p = p + V {std::sin((float) t * .9f + k), 0, std::cos((float) t * .7f + k)} * .5f;
            auto wrap = [&](float a, float about) { a -= about - room / 2; return about - room / 2 + a - std::floor(a / room) * room; };
            const V mid = eye.at + eye.ahead * (room * .42f);
            p = {wrap(p.x, mid.x), wrap(p.y, mid.y), wrap(p.z, mid.z)};
            float x, y, z;
            if (!eye.place(p, x, y, z) || z < 1) continue;
            static const char* const kDots = "*+.";
            if (q.kind == 'r') { const V c = mix(V {.6f, .75f, .95f}, d.shade, .3f); stamp((int) x, (int) y, z, z < 9 ? 0x2502 : '\'', c, nullptr); }
            else if (q.kind == 'k') stamp((int) x, (int) y, z, z < 8 ? '*' : 0x00B7, V {1, .75f, .25f}, nullptr);
            else stamp((int) x, (int) y, z, q.kind == 'p' ? (z < 9 ? '%' : ',') : kDots[z < 6 ? 0 : z < 12 ? 1 : 2], q.kind == 'p' ? V {1, .65f, .78f} : V {1, 1, 1}, nullptr);
        }
    }

    // The words, typed as they are said.
    if (captions) {
        std::vector<const Say*> on;
        for (auto& s : says) if (t >= s.at && t < s.at + s.over + .5) on.push_back(&s);
        struct Row { std::vector<uint32_t> text; size_t typed; const Say* say; };
        std::vector<Row> rows;
        for (auto* s : on) {
            const std::vector<uint32_t> all = glyphs(s->words);
            const size_t shown1 = (size_t) (all.size() * clamp((float) ((t - s->at) / (s->over * .8))) + .999f), wide = (size_t) std::max(12, w - 14);
            size_t from = 0;
            while (from < all.size()) {
                size_t to = std::min(all.size(), from + wide);
                if (to < all.size()) { size_t cut = to; while (cut > from && all[cut] != ' ') --cut; if (cut > from) to = cut; }
                rows.push_back({{all.begin() + from, all.begin() + to}, shown1 > from ? shown1 - from : 0, s});
                from = to + (to < all.size() && all[to] == ' ');
            }
        }
        const int first = captions == 2 ? 2 : h - 3 - (int) rows.size();
        for (size_t r = 0; r < rows.size(); ++r) {
            const Being* b = who(rows[r].say->who);
            const auto voice = voices.find(rows[r].say->who);
            const V colour = voice != voices.end() ? voice->second : !b ? V {1, 1, 1} : modeName == "ega" && b->card->ega.x >= 0 ? b->card->ega : b->card->colour, black {};
            const int n = (int) rows[r].text.size(), x0 = (w - n) / 2, y = first + (int) r;
            if (y < 0 || y >= h) continue;
            for (int k = -1; k <= n; ++k) if (x0 + k >= 0 && x0 + k < w)
                f.cells[(size_t) y * w + x0 + k] = k < 0 || k == n || (size_t) k >= rows[r].typed ? Cell {' ', 0, painter->nearest(black)} : painter->mark(rows[r].text[k], colour, black);
        }
    }
    // The palette turns: every place that shows one of these colours shows the next.
    for (auto& r : rounds) if (t >= r.from && t < r.to) {
        std::vector<uint32_t> of;
        for (auto& c : r.colours) of.push_back(painter->nearest(c));
        const long n = (long) of.size(), by = ((long) std::floor((t - r.from) * r.speed) % n + n) % n;
        auto next = [&](uint32_t c) { for (long i = 0; i < n; ++i) if (of[i] == c) return of[(i + by) % n]; return c; };
        for (auto& c : f.cells) { c.ink = next(c.ink); c.paper = next(c.paper); }
    }
    return f;
}

std::string Place::lines() const {
    std::string o;
    for (auto& s : says) { char n[64]; std::snprintf(n, sizeof n, "%.2f %.2f ", s.at, s.over); o += n + s.who + (s.sung ? " sing " : " say ") + s.words + "\n"; }
    return o;
}

std::vector<Moan> Place::check(int w, int h) {
    std::vector<Moan> out = moans;
    const double end = length();
    auto secs = [](double t) { char b[32]; std::snprintf(b, sizeof b, "%.1f s", t); return std::string(b); };
    std::vector<int> looks(given.size() + 1);
    std::map<int, int> unread, hidden, away;
    std::map<std::string, double> lost, wet;
    std::vector<double> when;
    for (double t = .05; t < end; t += std::max(.5, end / 90)) when.push_back(t);
    for (auto& s : says) for (double u : {.15, .5, .85}) when.push_back(s.at + s.over * u);
    for (auto& u : unseens) for (double d1 = .05; d1 < u.over; d1 += .1) when.push_back(u.at + d1);
    std::sort(when.begin(), when.end());
    const int held = captions;
    V was {};
    double before = -1;
    int behind = 0;
    for (double t : when) {
        const Frame f = frame(t, w, h);
        for (uint16_t o : f.owners) if (o < looks.size()) ++looks[o];
        for (auto& s : f.seen) {
            const Being* b = who(s.name);
            if (!s.out && s.face > 0 && s.hidden < .9f) ++looks[b->line];
            for (auto& u : unseens) if (u.who == s.name && t >= u.at && t < u.at + u.over && !s.out && s.hidden < .7f) { if (!u.first) u.first = t; u.last = t; }
            const Say* q = saying(s.name, t);
            if (!q || b->card->solid) continue;
            if (s.out) ++away[q->line]; else if (s.hidden > .4f) ++hidden[q->line]; else if (s.face < 7) ++unread[q->line];
        }
        size_t shot = 0;
        while (shot + 1 < shots.size() && shots[shot + 1].at <= t) ++shot;
        if (!shots.empty()) for (auto& s : f.seen) if (s.name == shots[shot].follow && (s.out || s.hidden > .6f)) { if (++behind == 3) out.push_back({0, "the camera follows " + s.name + " but cannot see them round " + secs(t)}); break; } else if (s.name == shots[shot].follow) behind = 0;
        for (auto& b : beings) if (t >= b.from && t < b.gone) {
            bool walks, sits;
            const V p = stand(b, t, walks, sits);
            const int x = (int) std::floor(p.x + .5f), z = (int) std::floor(p.z + .5f);
            bool ground = false;
            for (int y = floorAt(p.x, p.z); y > 0 && !ground; --y) ground = now.get(x, y - 1, z) != 0;
            size_t k = 0;
            while (k + 1 < b.steps.size() && b.steps[k + 1].at <= t) ++k;
            if (b.steps[k].kind != 2 && b.steps[k].to.y < 0 && !ground && !lost.count(b.name)) lost[b.name] = t;
            else if (p.y + 1 < sea.now(t) && !wet.count(b.name)) wet[b.name] = t;
        }
        const Eye e = filmed(shots, t, w, h, [&](const std::string& n, double s) { return faceOf(n, s); });
        if (now.get((int) std::floor(e.at.x), (int) std::floor(e.at.y), (int) std::floor(e.at.z)))
            if (out.empty() || out.back().what.find("camera is in the ground") == std::string::npos) out.push_back({0, "the camera is in the ground at " + secs(t) + " (it was lifted out)"});
        bool cut = false;
        for (auto& s : shots) cut |= s.cut && s.at > before && s.at <= t;
        if (before >= 0 && !cut && size(e.ahead - was) / (t - before) > 1.2f) out.push_back({0, "the camera turns very fast at " + secs(t)});
        was = e.ahead; before = t;
    }
    captions = held;
    for (auto& u : unseens) if (u.first) { out.push_back({u.line, u.who + " is in view from " + secs(u.first) + " to " + secs(u.last)}); u.first = u.last = 0; }
    for (auto& s : says) {
        const std::string words = s.who + "'s \"" + s.words.substr(0, 24) + "\" at " + secs(s.at);
        if (away[s.line]) out.push_back({s.line, words + ": the face is not in the picture"});
        if (hidden[s.line]) out.push_back({s.line, words + ": something stands in front of the face"});
        if (unread[s.line]) out.push_back({s.line, words + ": the face is less than 7 cells wide"});
        if (glyphs(s.words).size() / s.over > 22) out.push_back({s.line, words + ": too fast to read"});
        for (auto& q : says) if (&q > &s && q.who == s.who && q.at < s.at + s.over && s.at < q.at + q.over) out.push_back({q.line, q.who + " says two things at once at " + secs(q.at)});
    }
    for (auto& p : lost) out.push_back({who(p.first)->line, p.first + " stands on nothing at " + secs(p.second)});
    for (auto& p : wet) out.push_back({who(p.first)->line, p.first + " is under water at " + secs(p.second)});
    for (size_t i = 1; i <= given.size(); ++i) {
        const std::string& l = given[i - 1];
        if ((!l.compare(0, 4, "put ") || !l.compare(0, 6, "being ") || !l.compare(0, 5, "raft ") || !l.compare(0, 6, "write ")) && !looks[i]) {
            bool wrong = false;
            for (auto& m : moans) wrong |= m.line == (int) i;
            if (!wrong) out.push_back({(int) i, "is never seen: " + l.substr(0, 60)});
        }
    }
    return out;
}

}  // namespace land
