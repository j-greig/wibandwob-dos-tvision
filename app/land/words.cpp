// The language of a world file. One table says every word, what it takes and what it does; the page is made from it.
#include <cstdlib>
#include <functional>
#include <sstream>

#include "place.h"

namespace land {

std::string near(const std::string& word, const std::vector<std::string>& known) {
    std::string best;
    size_t cost = word.size() / 2 + 1;
    for (auto& k : known) {
        std::vector<size_t> row(k.size() + 1);
        for (size_t j = 0; j <= k.size(); ++j) row[j] = j;
        for (size_t i = 1; i <= word.size(); ++i) {
            size_t was = row[0];
            row[0] = i;
            for (size_t j = 1; j <= k.size(); ++j) {
                const size_t up = row[j];
                row[j] = std::min({up + 1, row[j - 1] + 1, was + (word[i - 1] != k[j - 1])});
                was = up;
            }
        }
        if (row.back() < cost) { cost = row.back(); best = k; }
    }
    return best.empty() ? "" : ", did you mean " + best + "?";
}

struct Words {
    Place& p;
    std::vector<std::string> plain;                     // the words without =
    std::map<std::string, std::string> named;           // the ones with it
    std::string bad;

    std::string say(size_t i, const std::string& other = "") const { return i < plain.size() ? plain[i] : other; }
    float number(const std::string& s) { char* end; const float v = std::strtof(s.c_str(), &end); if (*end || s.empty()) fail("\"" + s + "\" should be a number"); return v; }
    float num(size_t i, float other) { return i < plain.size() ? number(plain[i]) : other; }
    float need(size_t i, const char* what) { if (i < plain.size()) return number(plain[i]); fail(std::string("needs ") + what); return 0; }
    bool has(const char* k) const { return named.count(k) != 0; }
    float val(const char* k, float other) { auto i = named.find(k); return i == named.end() ? other : number(i->second); }
    std::string str(const char* k, const std::string& other = "") const { auto i = named.find(k); return i == named.end() ? other : i->second; }
    void fail(const std::string& what) { if (bad.empty()) bad = what; }
    int stuff(const std::string& name) {
        const int s = p.stuffs.find(name);
        if (s < 0) fail("no stuff called " + name + near(name, p.stuffs.names()));
        return std::max(0, s);
    }
    int stuffOr(const char* k, const char* other) { return stuff(str(k, other)); }
    V colour(const std::string& s) {
        if (s.size() == 7 && s[0] == '#') return hex((uint32_t) std::strtoul(s.c_str() + 1, nullptr, 16));
        fail("a colour is written #RRGGBB, not " + s);
        return {};
    }
    V triple(const std::string& s) {
        V v;
        char c;
        std::istringstream in(s);
        if (!(in >> v.x >> c >> v.y >> c >> v.z)) fail("\"" + s + "\" should be x,y,z");
        return v;
    }
    double at() { const double t = val("at", 0); p.told = std::max(p.told, t + val("over", 0)); return t; }
    double over(float other = -1) { return val("over", other); }
    Place::Being* being(const std::string& name) {
        for (auto& b : p.beings) if (b.name == name) return &b;
        std::vector<std::string> all;
        for (auto& b : p.beings) all.push_back(b.name);
        fail("nobody called " + name + " is here yet" + near(name, all) + " (write: being " + name + " X Z)");
        return nullptr;
    }
    // A piece's blocks, all at once or one at a time from the bottom up.
    void build(const Grid& g, int x, int y, int z, double when, double span) {
        std::vector<std::pair<float, std::pair<V, int>>> order;
        for (int k = -(g.D / 2); k < g.D - g.D / 2; ++k) for (int i = -(g.W / 2); i < g.W - g.W / 2; ++i) for (int j = 0; j < g.H; ++j)
            if (const int s = g.get(i, j, k)) order.push_back({j + chance(i, k, j), {V {float(x + i), float(y + j), float(z + k)}, s}});
        std::sort(order.begin(), order.end(), [](auto& a, auto& b) { return a.first < b.first; });
        for (size_t n = 0; n < order.size(); ++n) {
            const V& v = order[n].second.first;
            p.put((int) v.x, (int) v.y, (int) v.z, order[n].second.second, when > 0 || span > 0 ? std::max(1e-3, when + span * n / order.size()) : 0);
        }
    }

    // grow -------------------------------------------------------------------------------------------------------
    void column(int x, int z, int low, int high, int top, int under) {
        for (int y = std::max(0, low); y < high; ++y) p.put(x, y, z, y == high - 1 ? top : y >= high - 3 ? p.stuffs.find("earth") : under);
        p.lay(x, z, high);
    }
    void grow() {
        const std::string what = say(0);
        const int top = stuffOr("stuff", "grass"), under = stuffOr("under", "stone");
        if (what == "island" || what == "hill" || what == "flat") {
            const int X = (int) need(1, "X"), Z = (int) need(2, "Z");
            const float R = what == "flat" ? 0 : need(3, "how far across: R"), y0 = val("y", what == "hill" ? 0 : 12), rough = val("rough", 1), high = val("high", what == "hill" ? 8 : 0);
            const int wide = what == "flat" ? (int) need(3, "WIDE") : (int) (2 * R * 1.3f), deep = what == "flat" ? (int) need(4, "DEEP") : wide;
            const float thick = val("thick", what == "flat" ? 3 : R * .8f);
            for (int z = Z - deep / 2; z < Z - deep / 2 + deep; ++z) for (int x = X - wide / 2; x < X - wide / 2 + wide; ++x) {
                if (!p.base.inside(x, 0, z)) continue;
                const float d = std::hypot(float(x - X), float(z - Z)) / std::max(R, 1.f), wob = (noise(x / 5.f, z / 5.f, p.seed) - .5f) * .45f * std::min(rough, 1.5f);
                if (what == "flat") column(x, z, (int) (y0 - thick), (int) (y0 + (noise(x / 7.f, z / 7.f, p.seed + 3) > .62f && rough > 0 ? rough : 0)), top, under);
                else if (what == "island") {
                    if (d + wob > 1) continue;
                    const float in = 1 - (d + wob);
                    column(x, z, (int) (y0 - 1 - thick * std::pow(in, .6f) * (.7f + .6f * chance(x, z, p.seed))), (int) std::round(y0 + high * ease(in * 1.4f) + rough * (noise(x / 6.f, z / 6.f, p.seed + 1) - .5f) * 2), top, under);
                } else {
                    if (d >= 1) continue;
                    const int f = p.floor[p.column(x, z)];
                    if (!f && !has("y")) continue;          // a hill stands on ground
                    const int h = (int) std::round((f ? f : y0) + high * ease(1 - d) + rough * (wob * 3) * (1 - d));
                    if (h > f) { if (f) p.put(x, f - 1, z, p.stuffs.find("earth")); column(x, z, f ? f : (int) y0, h, top, under); }
                }
            }
        } else if (what == "path" || what == "steps" || what == "bridge") {
            const bool bridge = what == "bridge";
            const int n = bridge ? 3 : 2;
            V a {need(1, "where it begins"), bridge ? need(2, "Y") : 0, need(n, "Z")}, b {need(n + 1, "where it ends"), bridge ? need(n + 2, "Y") : 0, need(2 * n, "Z")};
            if (!bridge) { a.y = (float) p.floorAt(a.x, a.z); b.y = (float) p.floorAt(b.x, b.z); }
            const int s = stuffOr("stuff", bridge ? "plank" : what == "steps" ? "stone" : "sand"), wide = (int) val("wide", 2);
            const float far = std::hypot(b.x - a.x, b.z - a.z), bend = val("bend", 0);
            const V side = unit(V {b.z - a.z, 0, a.x - b.x});
            const double when = has("at") || has("over") ? at() : 0, span = val("over", 0);
            for (float d = 0; d <= far; d += .4f) for (float w = -(wide - 1) / 2.f; w <= (wide - 1) / 2.f + .01f; w += .5f) {
                const float u = d / std::max(far, .1f);
                const V v = mix(a, b, u) + side * (w + bend * std::sin(u * kPi));
                const int x = (int) std::floor(v.x), z = (int) std::floor(v.z);
                if (!p.base.inside(x, 0, z)) continue;
                const double t = when > 0 || span > 0 ? std::max(1e-3, when + span * u) : 0;
                if (what == "path") { const int f = p.floor[p.column(x, z)]; if (f > 0) p.put(x, f - 1, z, s, t); continue; }
                const float sag = bridge ? val("sag", 0) * std::sin(u * kPi) : 0;
                const int y = (int) std::round(v.y - sag);
                if (bridge) { p.put(x, y - 1, z, s, t); p.lay(x, z, y); continue; }
                const int f = p.floor[p.column(x, z)];
                for (int k = std::min(f ? f - 1 : y - 1, y - 1); k < y; ++k) p.put(x, k, z, s, t);
                for (int k = y; k < std::max(f, y + 3); ++k) p.put(x, k, z, 0, t);
                p.lay(x, z, y);
            }
        } else if (what == "wood") {
            const int X = (int) need(1, "X"), Z = (int) need(2, "Z"), many = (int) val("many", 12);
            const float R = need(3, "how far across: R"), clear = val("clear", 0);
            std::vector<std::string> names;
            std::istringstream in(str("piece", "tree"));
            for (std::string s; std::getline(in, s, ',');) names.push_back(s);
            std::vector<V> stood;
            for (int k = 0, got = 0; k < many * 12 && got < many; ++k) {
                const float a = chance(k, p.seed, 91) * 2 * kPi, r = R * std::sqrt(mix(clear * clear / std::max(R * R, 1.f), 1, chance(k, p.seed, 92)));
                const int x = X + (int) std::round(std::sin(a) * r), z = Z + (int) std::round(std::cos(a) * r), f = p.floorAt((float) x, (float) z);
                if (!f || !p.base.inside(x, f - 1, z) || p.base.top(x, z) != f) continue;
                const Stuff& on = p.stuffs.all[p.base.get(x, f - 1, z)];
                if (!on.lip && !has("anywhere")) continue;              // not on paths, sand or roofs
                bool room = true;
                for (auto& s : stood) room &= std::hypot(s.x - x, s.z - z) > val("apart", 3);
                if (!room) continue;
                const std::string& name = names[(size_t) (chance(k, p.seed, 93) * names.size())];
                const Card* card = p.cards.find(name);
                const Grid* g = p.pieces.find(name);
                if (!g && !card) { fail("no drawing or piece called " + name + near(name, things())); return; }
                if (card) stands(card, (float) x, -1, (float) z, has("at") || has("over") ? at() + val("over", 0) * chance(k, p.seed, 95) : 0, 0, 0, val("pop", 0));
                else build(turned(*g, (int) (chance(k, p.seed, 94) * 4)), x, f, z, has("at") || has("over") ? at() + val("over", 0) * chance(k, p.seed, 95) : 0, 0);
                stood.push_back({(float) x, 0, (float) z});
                ++got;
            }
            if (stood.empty()) fail("found no room on the ground there");
        } else if (what == "edge") {
            const float from = need(1, "where it begins to break: FROM"), to = need(2, "where nothing is left: TO");
            const std::string way = str("way", "north");
            const int dx = way == "east" ? 1 : way == "west" ? -1 : 0, dz = way == "north" ? 1 : way == "south" ? -1 : 0;
            if (!dx && !dz) { fail("way= is north, east, south or west"); return; }
            Grid& g = p.base;
            for (int z = -g.D / 2; z < g.D - g.D / 2; ++z) for (int x = -g.W / 2; x < g.W - g.W / 2; ++x) {
                const float u = (x * dx + z * dz - from) / std::max(to - from, 1.f);
                if (u <= 0) continue;
                const float hold = chance((int) std::floor(x / 2.f), (int) std::floor(z / 2.f), p.seed + 7) * .7f + chance(x, z, p.seed + 8) * .3f;
                const int f = p.floor[p.column(x, z)];
                if (hold < std::pow(u, .8f) * 1.02f) { for (int y = 0; y < g.H; ++y) g.set(x, y, z, 0); p.lay(x, z, 0); }
                else for (int y = 0; y < f - 1; ++y) if (chance(x * 31 + y, z, p.seed + 9) < u * 1.3f || y < f - 2 - (1 - u) * 6) g.set(x, y, z, 0);      // worn from below
            }
        } else fail("grow what? island hill flat path steps bridge wood edge" + near(what, {"island", "hill", "flat", "path", "steps", "bridge", "wood", "edge"}));
    }

    // things -----------------------------------------------------------------------------------------------------
    // A drawing that stands there and faces us.
    void stands(const Card* c, float x, float y, float z, double when, float fall, float over, float pop) {
        Place::Being b;
        b.name = c->name + " " + std::to_string(p.beings.size());       // a name nobody can write
        b.card = c; b.line = p.number(); b.from = when; b.thing = true; b.fall = fall; b.over = over; b.pop = pop;
        b.steps.push_back({0, 0, {x, y, z}, 1, ""});
        p.beings.push_back(b);
    }
    std::vector<std::string> things() const { auto a = p.pieces.names(), b = p.cards.names(); a.insert(a.end(), b.begin(), b.end()); return a; }
    void put() {
        if (const Card* c = p.cards.find(say(0))) {
            const float x = need(1, "X"), z = need(2, "Z");
            const int f = p.floorAt(x, z);
            if (!has("y") && !f) { fail("there is no ground at " + say(1) + " " + say(2) + ": give y="); return; }
            const double when = at();
            stands(c, x, has("y") ? val("y", 0) : has("up") ? f + val("up", 0) : -1, z, when, val("fall", 0), val("over", 0), val("pop", 0));
            return;
        }
        const Grid* g = p.pieces.find(say(0));
        if (!g) { fail("no drawing or piece called " + say(0) + near(say(0), things())); return; }
        const int x = (int) need(1, "X"), z = (int) need(2, "Z"), f = p.floorAt((float) x, (float) z);
        const int y = has("y") ? (int) val("y", 0) : f + (int) val("up", 0);
        if (!has("y") && !f) { fail("there is no ground at " + say(1) + " " + say(2) + ": give y="); return; }
        const Grid t = turned(*g, (int) val("turn", 0));
        const double when = at();
        if (has("fall")) {
            const float from = val("fall", 12);
            const double takes = std::max(.25, .12 * std::sqrt((double) from) * 1.6);
            p.falls.push_back({when, takes, t, {(float) x, (float) y, (float) z}, from, p.number()});
            build(t, x, y, z, when + takes, 0);
        } else build(t, x, y, z, when, val("over", 0));
    }
    void block() { p.put((int) need(1, "X"), (int) need(2, "Y"), (int) need(3, "Z"), stuff(say(0)), at()); p.lay((int) num(1, 0), (int) num(3, 0), (int) num(2, 0) + 1); }
    void fill() {
        const bool air = say(0) == "air";
        int x = (int) need(1, "X"), z = (int) need(3, "Z");
        const int s = air ? 0 : stuff(say(0)), y = (int) need(2, "Y"), w = (int) need(4, "WIDE"), h = (int) need(5, "HIGH"), d = (int) need(6, "DEEP");
        if (named.count("from") && str("from") != "corner") fail("fill from=corner, or leave it out: X and Z are the middle");
        if (named.count("from")) { x += w / 2; z += d / 2; }
        p.boxes.push_back({p.number(), x - w / 2, y, z - d / 2, w, h, d, at(), air});
        if (air) {                                          // from the top down
            const double when = at(), span = val("over", 0);
            for (int j = 0; j < h; ++j) for (int k = 0; k < d; ++k) for (int i = 0; i < w; ++i)
                p.put(x + i - w / 2, y + j, z + k - d / 2, 0, when + span * (h - 1 - j + chance(x + i, z + k, y + j)) / h);
            return;
        }
        Grid g(w, h, d);
        for (int k = 0; k < d; ++k) for (int i = 0; i < w; ++i) { for (int j = 0; j < h; ++j) g.set(i - w / 2, j, k - d / 2, s); p.lay(x + i - w / 2, z + k - d / 2, y + h); }
        build(g, x, y, z, at(), val("over", 0));
    }
    void take() {
        const int x = (int) need(0, "X"), z = (int) need(1, "Z");
        const float r = need(2, "how far: R"), keep = val("keep", 0), above = val("above", 0);
        const double when = std::max(1e-3, at()), span = val("over", 0);
        const float far = r + 1;
        for (int k = (int) -far; k <= far; ++k) for (int i = (int) -far; i <= far; ++i) {
            const float d = std::hypot((float) i, (float) k);
            if (d > r || d < keep || !p.base.inside(x + i, 0, z + k)) continue;
            // the furthest first, one at a time
            const double t = when + span * clamp(1 - (d - keep) / std::max(r - keep, .5f) * .8f - .2f * chance(x + i, z + k, 44));
            for (int y = (int) above; y < p.base.H; ++y) p.put(x + i, y, z + k, 0, t + .04 * chance(x + i, z + k, y));
            for (auto& b : p.beings) if (b.thing && above <= 0 && (int) std::floor(b.steps[0].to.x + .5f) == x + i && (int) std::floor(b.steps[0].to.z + .5f) == z + k) b.gone = std::min(b.gone, t);      // what stood there leaves too
        }
    }
    void write() {
        const int s = stuffOr("stuff", "plank");
        const Grid g = turned(Pieces::word(say(0), s, (int) val("thick", 1)), (int) val("turn", 0));
        const int x = (int) need(1, "X"), z = (int) need(2, "Z");
        build(g, x, has("y") ? (int) val("y", 0) : p.floorAt((float) x, (float) z), z, at(), val("over", 0));
    }
    // A word as big as a bridge: it leaves the mouth of whoever says it and lands standing in the gap, its top the way across.
    void span() {
        const V a {need(1, "where it begins: X"), 0, need(2, "Z")}, b {need(3, "where it ends: X"), 0, need(4, "Z")};
        const std::string by = str("by");
        if (say(0).empty()) { fail("needs the word, in \"quotes\""); return; }
        if (!by.empty() && !being(by)) return;
        const int fa = p.floorAt(a.x, a.z), fb = p.floorAt(b.x, b.z), y = has("y") ? (int) val("y", 0) : std::max(fa, fb), s = stuffOr("stuff", "plank");
        if (!y) { fail("neither end has ground: give y="); return; }
        const float far = std::hypot(b.x - a.x, b.z - a.z);
        const double when = at(), lands = when + (by.empty() ? 0 : .45), gone = val("until", 1e9);
        Place::Span q {a + V {0, (float) y, 0}, b + V {0, (float) y, 0}, val("tall", 5), colour(str("colour", "#FFD000")), {}, {}, when, gone, by};
        Pieces::marks(say(0), q.rows, q.whose);
        const V way = unit(b - a), side {way.z, 0, -way.x};         // the letters are on the side one reads them from
        const float wide = val("wide", 3);
        q.a = q.a + side * (wide / 2); q.b = q.b + side * (wide / 2);
        if (gone < 1e8) p.told = std::max(p.told, gone);
        for (float d = 0; d < far; d += .4f) for (float w = -wide / 2 + .2f; w < wide / 2; w += .5f) {
            const V v = a + way * d + side * w;
            const int x = (int) std::floor(v.x), z = (int) std::floor(v.z);
            if (!p.base.inside(x, y - 1, z)) continue;
            p.put(x, y - 1, z, s, std::max(1e-3, lands));
            if (gone < 1e8) p.put(x, y - 1, z, 0, gone);
            p.lay(x, z, y);
        }
        p.spans.push_back(q);
    }
    // A sentence one can walk on: a word to each step, crossing gaps in the ground at the height of its two ends.
    void road() {
        std::vector<std::string> said;
        std::istringstream in(say(0));
        for (std::string w; in >> w;) said.push_back(w);
        if (said.empty()) { fail("needs the words, in \"quotes\""); return; }
        const V a {need(1, "where it begins: X"), 0, need(2, "Z")}, b {need(3, "where it ends: X"), 0, need(4, "Z")};
        const std::string by = str("by");
        if (!by.empty() && !being(by)) return;
        const float far = std::hypot(b.x - a.x, b.z - a.z), deep = far / said.size(), wide = std::max(1.f, val("wide", 5)), bend = val("bend", 0);
        if (deep < 1) { fail("is too short for " + std::to_string(said.size()) + " words: a word needs a block, so make it longer or say less"); return; }
        const int fa = p.floorAt(a.x, a.z), fb = p.floorAt(b.x, b.z), s = stuffOr("stuff", "plank");
        if (!has("y") && (!fa || !fb)) { fail("one of its ends has no ground: give y="); return; }
        const double when = at(), span = val("over", 0), lasts = val("lasts", 0);
        if (lasts > 0) p.told = std::max(p.told, when + span + lasts);
        const V side = unit(V {b.z - a.z, 0, a.x - b.x});
        auto place = [&](float u) { V v = mix(a, b, u) + side * (bend * std::sin(u * kPi)); v.y = has("y") ? val("y", 0) : mix((float) fa, (float) fb, u); return v; };
        std::vector<int> done((size_t) p.base.W * p.base.D);            // a block belongs to the first word that takes it
        for (size_t k = 0; k < said.size(); ++k) {
            const double t = when > 0 || span > 0 ? std::max(1e-3, when + span * k / said.size()) : 0, gone = lasts > 0 ? t + lasts : 1e9;
            for (float d = 0; d < deep; d += .4f) for (float w = -(wide - 1) / 2; w <= (wide - 1) / 2 + .01f; w += .5f) {
                const float u = (k * deep + d) / far;
                const V v = place(u) + side * w;
                const int x = (int) std::floor(v.x + .5f), z = (int) std::floor(v.z + .5f);
                if (!p.base.inside(x, 0, z) || done[p.column(x, z)]++) continue;
                const int ground = has("y") ? 0 : p.floor[p.column(x, z)], y = ground ? ground : (int) std::round(v.y);
                const int was = p.base.get(x, y - 1, z);
                p.put(x, y - 1, z, s, t);
                p.lay(x, z, y);
                if (lasts > 0) p.put(x, y - 1, z, was, gone + .3 * chance(x, z, 71));
            }
            const float mid = (k + .5f) / said.size();
            V v = place(mid);
            v.y = (float) p.floorAt(v.x, v.z);
            p.treads.push_back({v + V {.5f, 0, .5f}, unit(place(mid + .01f) - place(mid - .01f)), p.stuffs.all[s].top, wide, deep, glyphs(said[k]), t, gone, by});
        }
    }
    void raft() {
        const Grid* g = p.pieces.find(say(1));
        if (!g) { fail("no piece called " + say(1) + near(say(1), p.pieces.names())); return; }
        Place::Raft r {say(0), turned(*g, (int) val("turn", 0)), Keys<V>(V {need(2, "X"), need(3, "Y"), need(4, "Z")}), val("bob", .15f), p.number()};
        for (auto& o : p.rafts) if (o.name == r.name) { fail("there is already a raft called " + r.name); return; }
        p.rafts.push_back(r);
    }
    void move() {
        for (auto& r : p.rafts) if (r.name == say(0)) { const V to {need(1, "X"), need(2, "Y"), need(3, "Z")}; const double t = at(); r.at.add(t, to, over()); return; }
        std::vector<std::string> all;
        for (auto& r : p.rafts) all.push_back(r.name);
        fail("no raft called " + say(0) + near(say(0), all));
    }

    void card() {
        Card c;
        c.name = say(0);
        if (say(1).size() != 7 || say(1)[0] != '#') { fail("needs a name, a #COLOUR, how tall it is, and its rows in \"quotes\""); return; }
        c.colour = colour(say(1));
        c.tall = need(2, "TALL");
        if (c.tall <= 0) { fail("TALL is in blocks, more than 0"); return; }
        if (plain.size() < 4) { fail("needs its rows, each in \"quotes\", the top one first"); return; }
        c.solid = val("solid", 1) > 0; c.full = val("full", 0) > 0; c.glow = val("glow", 0) > 0; c.flag = val("flag", 0) > 0;
        if (has("foot")) {
            const std::string f = str("foot", "");
            if (f.size() < 9 || f[0] != '#' || f[7] != ':') { fail("foot= is #COLOUR:PART, as in foot=#7A5532:.2, the lowest PART of it in another colour"); return; }
            c.foot = colour(f.substr(0, 7)); c.footPart = std::strtof(f.c_str() + 8, nullptr);
        }
        const std::string e = p.cards.draw(c, {plain.begin() + 3, plain.end()});
        if (!e.empty()) fail(e);
    }

    // somebody ---------------------------------------------------------------------------------------------------
    void being() {
        const std::string name = say(0), as = str("as", name);
        const Card* c = p.cards.find(as);
        if (!c) { fail("no card called " + as + near(as, p.cards.names())); return; }
        for (auto& b : p.beings) if (b.name == name) { fail(name + " is already here: use walk, or stand with x and z"); return; }
        Place::Being b;
        b.name = name; b.card = c; b.line = p.number(); b.from = at(); b.gone = val("until", 1e9); b.lift = val("up", 0); b.pop = val("pop", 0);
        b.steps.push_back({0, 0, {need(1, "X"), has("y") ? val("y", 0) : -1, need(2, "Z")}, 1, ""});
        if (has("sit")) b.sits.push_back({0, val("sit", 1) > 0});
        p.beings.push_back(b);
    }
    void add(Place::Being* b, Place::Step s) {
        if (!b) return;
        if (!b->steps.empty() && s.at < b->steps.back().at) fail(b->name + " has a later step before this line: write their steps in order");
        b->steps.push_back(s);
    }
    void walk() {
        Place::Being* b = being(say(0));
        if (!b) return;
        const V to {need(1, "X"), has("y") ? val("y", 0) : -1, need(2, "Z")};
        double when = has("at") ? at() : 0;
        if (!has("at") && b->steps.size() > 1) when = b->steps.back().at + b->steps.back().over;      // straight on from the last step
        const V from = b->steps.back().to;
        const double takes = has("over") ? over() : std::max(.3, std::hypot(to.x - from.x, to.z - from.z) / (double) val("speed", 2.2f));
        Place::Step step {when, takes, to, 0, "", has("near"), {}};
        if (step.even) {
            const std::string near = str("near", "");
            if (near.find(',') != std::string::npos) step.by = triple(near);
            else if (const Place::Being* other = being(near)) step.by = other->steps.back().to;
        }
        add(b, step);
        b->sits.push_back({when, false});
        p.told = std::max(p.told, when + takes);
    }
    void ride() {
        bool there = false;
        for (auto& r : p.rafts) there |= r.name == say(1);
        Place::Being* rider = being(say(0));
        if (!rider) return;
        if (!there) {
            if (!being(say(1))) return;
            std::vector<std::string> under {say(1)};
            for (size_t i = 0; i < under.size() && i < 99; ++i) {
                if (under[i] == rider->name) { fail(under[i] + " cannot ride somebody who rides them"); return; }
                if (auto* b = p.who(under[i])) for (auto& s : b->steps) if (s.kind == 2) under.push_back(s.on);
            }
        }
        add(rider, {at(), 0, {num(2, 0), val("y", 0), num(3, 0)}, 2, say(1)});
    }
    void look() {
        auto* b = being(say(0));
        if (!b) return;
        Place::Gaze g {at(), {}, say(1), 1};
        if (g.who == "us") g.kind = 2;
        else if (g.who.find(',') != std::string::npos) { g.kind = 0; g.to = triple(g.who); }
        else if (g.who.empty()) { fail("needs what to look at: us, a name, or x,y,z"); return; }
        else being(g.who);
        b->gazes.push_back(g);
        std::stable_sort(b->gazes.begin(), b->gazes.end(), [](auto& x, auto& y) { return x.at < y.at; });
    }
    void rainbow() { p.bows.push_back({at(), val("until", 1e9), std::max(.05f, val("over", 3)), clamp(val("wide", 7), 1, 40), p.number()}); }
    void sit() { if (auto* b = being(say(0))) b->sits.push_back({at(), true}); }
    void stand() {
        auto* b = being(say(0));
        if (!b) return;
        b->sits.push_back({at(), false});
        if (plain.size() > 2) add(b, {at(), 0, {num(1, 0), has("y") ? val("y", 0) : -1, num(2, 0)}, 1, ""});
    }
    void leave() { if (auto* b = being(say(0))) b->gone = at(); }
    void speak(bool sung) {
        if (!p.voices.count(say(0)) && !being(say(0))) return;
        if (say(1).empty()) { fail("needs the words, in \"quotes\""); return; }
        const double when = at(), takes = val("over", std::max(1.f, say(1).size() * (sung ? .11f : .06f)));
        p.says.push_back({when, takes, say(0), say(1), sung, p.number(), val("unseen", 0) != 0});
        p.told = std::max(p.told, when + takes);
    }

    void voice() { p.voices[say(0)] = colour(str("colour", "#AAAAAA")); }
    void unseen() { if (being(say(0))) p.unseens.push_back({say(0), at(), val("over", 1), p.number()}); }
    void shy() { if (being(say(0))) p.shies.push_back({say(0), at(), val("over", 30), p.number()}); }
    void meet() { if (being(say(0))) p.meetings.push_back({say(0), at(), 0, p.number()}); }
    void answer() {
        if (!being(say(0))) return;
        if (say(1).empty()) { fail("needs the words, in \"quotes\""); return; }
        p.answers.push_back({0, val("over", std::max(1.4f, say(1).size() * .06f)), say(0), say(1), false, p.number()});
    }
    void view() {
        if (!being(say(0))) return;
        if (say(1).empty()) { fail("needs the words, in \"quotes\""); return; }
        if (p.spot) { fail("with spot the camera stays where it is: a view needs somebody who goes round"); return; }
        const float within = val("within", 14);
        if (within < 1 || within > 90) { fail("within= is 1 to 90 degrees"); return; }
        p.views.push_back({{0, val("over", std::max(1.4f, say(1).size() * .06f)), say(0), say(1), false, p.number()}, val("around", 0), clamp(val("up", 0), -30, 88), within});
    }
    void note() {
        const std::string n = say(0);
        if (n.empty()) { fail("needs a note, as C-3 or F#4"); return; }
        p.notes.push_back({at(), val("over", .25f), clamp(val("loud", .6f)), n, str("tone", "pluck"), ""});
    }
    void tune() {
        const std::string all = say(0);
        const double beat = val("beat", .25f);
        const int times = std::max(1, std::min(200, (int) val("times", 1)));
        if (beat < .02) { fail("beat= is seconds, .02 or more"); return; }
        double t = at();
        for (int k = 0; k < times; ++k) {
            std::istringstream in(all);
            for (std::string n; in >> n;) {
                const size_t colon = n.find(':');
                const double beats = colon == std::string::npos ? 1 : std::atof(n.c_str() + colon + 1);
                n = n.substr(0, colon);
                if (beats <= 0) { fail("a note lasts as in C-3:2, two beats"); return; }
                if (n != "-") p.notes.push_back({t, val("over", (float) (beats * beat * .9)), clamp(val("loud", .4f)), n, str("tone", "pluck"), ""});
                t += beats * beat;
            }
        }
    }
    void spot() { p.spot = true; }
    void cycle() {
        Place::Round r {{}, val("speed", 3), at(), val("until", 1e9)};
        for (auto& c : plain) r.colours.push_back(colour(c));
        if (r.colours.size() < 2) { fail("needs two colours or more, as #RRGGBB"); return; }
        p.rounds.push_back(r);
    }

    // looking ----------------------------------------------------------------------------------------------------
    void camera() {
        Shot s;
        if (!p.shots.empty()) { s.lens = p.shots.back().lens; s.drift = p.shots.back().drift; }
        s.at = at();
        if (!p.shots.empty() && s.at < p.shots.back().at) fail("write the camera's shots in order of time");
        s.cut = val("cut", 0) > 0;
        s.take = val("take", 0) > 0;
        s.lens = val("lens", s.lens);
        s.drift = val("drift", s.drift);
        if (has("follow")) {
            s.follow = str("follow");
            s.away = val("away", s.away); s.up = val("up", s.up); s.around = val("around", 0); s.turn = val("turn", 0);
        } else if (has("from")) {
            s.from = str("from");
            being(s.from);
            if (!has("look")) { fail("from=" + s.from + " needs look=: x,y,z or a name"); return; }
            if (!has("drift")) s.drift = .02f;
        } else s.eye = {need(0, "X Y Z, or follow=SOMEBODY"), need(1, "Y"), need(2, "Z")};
        const std::string look = str("look");
        if (look.find(',') != std::string::npos) { s.look = triple(look); if (has("follow")) fail("with follow=, look= takes a name"); }
        else if (!look.empty()) s.lookAt = look;
        for (auto& n : {s.follow, s.lookAt}) if (!n.empty()) {
            bool raft = false;
            for (auto& r : p.rafts) raft |= r.name == n;
            if (!raft) being(n);
        }
        p.shots.push_back(s);
    }
    void hour() { p.hour.add(at(), need(0, "the hour, 0 to 24 (more than 24 is the next day)"), over()); if (has("west")) p.air.west = val("west", 0); }
    void sky() {
        p.air.clouds = val("clouds", p.air.clouds); p.air.stars = val("stars", p.air.stars); p.air.west = val("west", p.air.west); p.air.noon = clamp(val("noon", p.air.noon), 5, 89);
        p.air.squares = val("bands", p.air.squares) > 0;
        if (has("tint")) p.air.tint = colour(str("tint"));
    }
    void endless() {
        if (p.curve.any() || !p.folds.empty()) { fail("the ground is folded or a planet: it has an end"); return; }
        p.plain = (int) need(0, "how high the ground is");
        p.plainStuff = stuffOr("stuff", "sand");
        p.mirage = clamp(val("mirage", 0), 0, 5);
        if (p.plain < 1) { fail("the ground is 1 high or more"); p.plain = 1; }
    }
    void sea() { p.sea.add(at(), need(0, "how high the water is"), over()); if (has("colour")) p.seaColour = colour(str("colour")); }
    void fog() { p.fog.add(at(), need(0, "how far one can see"), over()); }
    void arrive() { p.arriveX = need(0, "X"); p.arriveZ = need(1, "Z"); const double t = at(); p.reach.add(0, val("from", 0)); p.reach.add(t, val("to", 120), std::max(.1, over(4))); }
    void planet() {
        if (p.plain) { fail("the plain is ground without an end: it cannot be a planet"); return; }
        if (!p.folds.empty()) { fail("the ground is folded already: a world has a planet or folds"); return; }
        const float r = need(0, "RADIUS, or 0 for flat");
        if (r != 0 && (r < 4 || r > 1000)) { fail("the radius is 4 to 1000 blocks, or 0 for flat"); return; }
        if (has("y")) p.ballY = val("y", 0);
        const double when = at();
        p.curve.add(when, r ? 1 / r : 0, when > 0 ? std::max(.05, over(4)) : -1);
    }
    void fold() {
        if (p.plain) { fail("the plain is ground without an end: it cannot be folded"); return; }
        const std::string side = say(0);
        if (p.curve.any()) { fail("the ground is a planet already: a world has a planet or folds"); return; }
        if (side != "east" && side != "west" && side != "north" && side != "south") { fail("fold east, west, north or south"); return; }
        const float where = need(1, "where the line is"), turn = need(2, "how many DEGREES");
        const double when = at();
        Place::Fold* f = nullptr;
        for (auto& q : p.folds) if (q.side == side[0] && q.where == where) f = &q;
        if (!f) {
            const bool x = side == "east" || side == "west";
            const float under = (float) std::max(p.floorAt(x ? where : 0, x ? 0 : where), p.floorAt(x ? where - 1 : 0, x ? 0 : where - 1));
            const float sign = side == "east" || side == "north" ? 1.f : -1.f;
            auto next = p.folds.begin();                    // of one side, the nearest to the middle first
            while (next != p.folds.end() && !(next->side == side[0] && next->where * sign > where * sign)) ++next;
            f = &*p.folds.insert(next, {side[0], where, has("y") ? val("y", 0) : under, Keys<float>(0.f)});
        }
        f->turn.add(when, turn, when > 0 ? std::max(.05, over(3)) : -1);
    }
    void lamp() {
        Place::Fire f {at(), val("until", 1e9), {}, colour(str("colour", "#FFC060")), val("reach", 9), str("on"), p.number()};
        if (f.on.empty()) f.at = {need(0, "X Y Z, or on=SOMEBODY"), need(1, "Y"), need(2, "Z")}; else being(f.on);
        p.fires.push_back(f);
    }
    void weather() {
        const std::string k = say(0);
        if (k != "snow" && k != "rain" && k != "petals" && k != "sparks") { fail("weather is snow, rain, petals or sparks"); return; }
        p.weathers.push_back({k == "sparks" ? 'k' : k[0], at(), val("until", 1e9), val("many", 1)});
    }
    void birds() { p.flocks.push_back({{need(0, "X"), need(1, "Y"), need(2, "Z")}, (int) val("many", 5), val("wide", 8), p.number()}); }
    void thread() {
        Place::Thread s {glyphs(say(0)), {}, colour(str("colour", "#FF5555")), std::max(.05f, val("apart", has("tall") ? val("tall", 1) * .85f : .45f)), at(), over(4), val("tall", 0), val("fly", 0) > 0};
        if (s.words.empty() || plain.size() < 7 || (plain.size() - 1) % 3) { fail("needs \"words\" and two places or more, X Y Z each"); return; }
        if (!s.fly) s.words.push_back(' ');
        for (size_t i = 1; i < plain.size(); i += 3) s.through.push_back({num(i, 0), num(i + 1, 0), num(i + 2, 0)});
        p.threads.push_back(s);
    }
    void drawn() {
        const std::string how = say(0);
        if (how != "lines" && how != "faces") { fail("drawn lines or faces"); return; }
        p.drawn.push_back({at(), how == "faces" ? 0 : val("own", 0) > 0 ? 2 : 1});
    }
    void eyes() { p.eyes.push_back({{need(0, "X"), need(1, "Y"), need(2, "Z")}, p.number()}); }
    void sign() { p.signs.push_back({{need(1, "X"), has("y") ? val("y", 0) : p.floorAt(num(1, 0), num(2, 0)) + 2.f, need(2, "Z")}, glyphs(say(0)), p.number()}); }
    void size() {
        if (!p.changes.empty() || p.base.full) { fail("size comes before anything is built"); return; }
        p.base = Grid((int) clamp(need(0, "WIDE"), 8, 400), (int) clamp(need(1, "HIGH"), 8, 120), (int) clamp(need(2, "DEEP"), 8, 400));
        p.floor.assign((size_t) p.base.W * p.base.D, 0);
    }
    void mode() {
        std::vector<std::string> all;
        for (auto& m : modes()) all.push_back(m.name);
        if (!land::mode(say(0))) { fail("no mode called " + say(0) + near(say(0), all)); return; }
        p.displays.push_back({at(), say(0)});
    }
    void length() { p.told = -need(0, "SECONDS"); }
    void seed() { p.seed = (int) need(0, "N"); }
    void captions() {
        const std::string c = say(0);
        if (c != "off" && c != "bottom" && c != "top" && c != "clear") fail("captions off, bottom, top or clear (each line where no face is)");
        p.captions = c == "off" ? 0 : c == "top" ? 2 : c == "clear" ? 3 : 1;
    }
    void stuffLine() { std::string s; for (auto& w : plain) s += w + " "; const std::string e = p.stuffs.add(s); if (!e.empty()) fail(e); }
};

namespace {
struct Verb { const char* name; const char* takes; const char* keys; const char* says; std::function<void(Words&)> run; };
const std::vector<Verb>& table() {
    static const std::vector<Verb> t = {
        {"mode", "ega|ega64|vga|cga|green|amber", "at", "the display: ega when this line is left out. With at= it changes on the way", [](Words& w) { w.mode(); }},
        {"drawn", "lines|faces", "at own", "lines: edges typed on black, like a drawing in a notebook; own=1: Wib, Wob and Scramble keep their colours. faces: flat colour, when this line is left out", [](Words& w) { w.drawn(); }},
        {"cycle", "#COLOUR #COLOUR ...", "speed at until", "palette rotation: whatever shows one of these colours shows the next, speed= times a second. In ega, #0000AA #5555FF #00AAAA makes the sea run", [](Words& w) { w.cycle(); }},
        {"length", "SECONDS", "", "how long the film is; the last thing that happens, and 2 s, when left out", [](Words& w) { w.length(); }},
        {"size", "WIDE HIGH DEEP", "", "how many blocks the world may take: 128 56 128 when left out", [](Words& w) { w.size(); }},
        {"seed", "N", "", "another number is another world", [](Words& w) { w.seed(); }},
        {"stuff", "NAME LETTER #TOP #SIDE MARKS SIDEMARKS lip|glow|leaf|flat grain=N east=#COLOUR eastmarks=MARKS", "", "a new material, or an old one changed. Marks are typed on the face, _ is a blank one. grain= how much one block differs from the next: 1, or 0 for a calm wall. flat: the same colour in any light, so one side of it looks like a drawing. east=: another colour for the faces that look east and west, eastmarks= other marks. With drawn lines, flat is typed all over with its marks, so a block can be made of words", [](Words& w) { w.stuffLine(); }},

        {"hour", "H", "at over west", "the hour of the day. Sunrise 6, sunset 20; two of these make the sun move", [](Words& w) { w.hour(); }},
        {"sky", "", "clouds stars west noon tint bands", "west= the bearing where the sun sets: 0 north, 90 east. noon= how high it stands at 13 h: 58, or 89 for shadows straight below. clouds= 0 to .5", [](Words& w) { w.sky(); }},
        {"sea", "Y", "at over colour", "water up to this height; two of these make it rise or fall. No line, no sea: the world hangs in the sky", [](Words& w) { w.sea(); }},
        {"fog", "FAR", "at over", "nothing can be seen beyond this many blocks", [](Words& w) { w.fog(); }},
        {"weather", "snow|rain|petals|sparks", "at until many", "over the whole view", [](Words& w) { w.weather(); }},
        {"rainbow", "", "at until over wide", "round the shadow of whoever looks, 42 degrees out, so the camera and each pair of eyes have their own. Needs a sun that is up and lower than 42 degrees; the lower, the bigger. over= to come and to go; wide= degrees", [](Words& w) { w.rainbow(); }},
        {"arrive", "X Z", "at over from to", "the ground appears block by block, outwards from here", [](Words& w) { w.arrive(); }},

        {"plain", "Y", "stuff mirage", "ground that goes on without an end, this high; what is grown stands on it. mirage= so many degrees of it under the horizon show the sky by day, as over hot sand: 0 when left out, .5 is much", [](Words& w) { w.endless(); }},
        {"grow island", "X Z R", "y high thick rough stuff under", "ground that hangs in the air, or stands in a sea", [](Words& w) { w.grow(); }},
        {"grow hill", "X Z R", "high rough stuff under y", "raises the ground that is there", [](Words& w) { w.grow(); }},
        {"grow flat", "X Z WIDE DEEP", "y thick rough stuff under", "a plain", [](Words& w) { w.grow(); }},
        {"grow path", "X Z X Z", "wide bend stuff at over", "along the ground as it lies", [](Words& w) { w.grow(); }},
        {"grow steps", "X Z X Z", "wide bend stuff at over", "an even climb from the one place to the other, cut or built", [](Words& w) { w.grow(); }},
        {"grow bridge", "X Y Z X Y Z", "wide bend sag stuff at over", "through the air", [](Words& w) { w.grow(); }},
        {"grow wood", "X Z R", "piece many apart clear anywhere at over pop", "drawings scattered on the ground. piece=tree,flower mixes them", [](Words& w) { w.grow(); }},
        {"grow edge", "FROM TO", "way", "the ground breaks up from here on until nothing is left", [](Words& w) { w.grow(); }},

        {"planet", "RADIUS", "at over y", "the ground rolled up into a ball so many blocks from its middle to the ground at 0 0; 0 is flat again. The edge of the ground is the far side: 3.14 x RADIUS away. Shots are written as if it were flat and go round with what they look at", [](Words& w) { w.planet(); }},
        {"fold", "east|west|north|south WHERE DEGREES", "at over y", "the ground beyond this line (an X or a Z) turns up on a hinge: 90 is a wall, 180 lies shut on top. Again with another at= it moves. More lines on one side make a chain. Drawings lie down as their page shuts", [](Words& w) { w.fold(); }},
        {"put", "CARD|PIECE X Z", "y up turn at over fall pop", "stands a drawing on the ground, or a piece made of blocks. over= bit by bit; fall= dropped from that high; pop= a drawing lies flat and swings up in so many seconds", [](Words& w) { w.put(); }},
        {"card", "NAME #COLOUR TALL \"ROW\" \"ROW\" ...", "solid full glow flag foot", "a drawing of your own, TALL blocks high, its top row first. Once more with another number of rows: how it looks from nearer or further. Then put NAME, or being X Z as=NAME. solid=0: only its lines. full=1: the gaps in it are filled too. foot=#COLOUR:PART: its lowest PART in another colour", [](Words& w) { w.card(); }},
        {"block", "STUFF X Y Z", "at", "one block", [](Words& w) { w.block(); }},
        {"fill", "STUFF X Y Z WIDE HIGH DEEP", "at over from", "a box of them; X and Z are its middle, or its lowest corner with from=corner, Y is its lowest block. fill air takes away what is there", [](Words& w) { w.fill(); }},
        {"take", "X Z R", "keep above at over", "the blocks round here leave, the furthest first, until those within keep= are left", [](Words& w) { w.take(); }},
        {"write", "\"WORDS\" X Z", "y stuff thick turn at over", "words five blocks tall", [](Words& w) { w.write(); }},
        {"road", "\"words\" X Z X Z", "wide bend y stuff by at over lasts", "a sentence to walk on, a word to each step. It crosses gaps in the ground. over= as it is said, word by word; lasts= each word goes again after so many seconds; by=wib is in their colour", [](Words& w) { w.road(); }},
        {"span", "\"word\" X Z X Z", "by at until tall y wide stuff colour", "a word as big as a bridge: it flies from the mouth of by= and lands standing in the gap, its top the way across; at until= it falls. One line for each word of a sentence, end to end. Read from the side that has its beginning on the left", [](Words& w) { w.span(); }},
        {"sign", "\"words\" X Z", "y", "a board with typed words, read from near by", [](Words& w) { w.sign(); }},
        {"raft", "NAME PIECE X Y Z", "bob turn", "a piece that can move and be ridden", [](Words& w) { w.raft(); }},
        {"move", "NAME X Y Z", "at over", "takes a raft there", [](Words& w) { w.move(); }},
        {"lamp", "X Y Z", "on colour reach at until", "a light. on=wib is carried. Pieces with lit blocks are lamps already: they come on at dusk one by one", [](Words& w) { w.lamp(); }},
        {"birds", "X Y Z", "many wide", "a flock going round", [](Words& w) { w.birds(); }},
        {"thread", "\"WORDS\" X Y Z X Y Z ...", "at over apart colour tall fly", "words in one line through all these places, let out over so many seconds, said again until the end is reached. Things in front hide it. apart= how many blocks from letter to letter. tall= big letters, that many blocks high. fly=1: said once, and the words travel the whole way together, the first letter ahead", [](Words& w) { w.thread(); }},
        {"eyes", "X Y Z", "", "eyes on a block, shut until somebody comes by", [](Words& w) { w.eyes(); }},

        {"being", "NAME X Z", "as y up at until sit pop", "somebody: wib, wob, scramble or the tower. The size follows the camera, from a dot to the whole figure", [](Words& w) { w.being(); }},
        {"walk", "NAME X Z", "at over speed y near", "over the ground. With no at=, straight on from the last step. near=WHO or near=X,Y,Z: nearer to them by an equal share each second, so what comes from far off seems to grow all the way", [](Words& w) { w.walk(); }},
        {"stand", "NAME X Z", "at y", "gets up; with a place, is there at once", [](Words& w) { w.stand(); }},
        {"look", "NAME us|WHO|X,Y,Z", "at", "where they look from now on: at us, at somebody, at a place. Seen from behind they have no face. Without this line everybody looks at us", [](Words& w) { w.look(); }},
        {"sit", "NAME", "at", "sits down", [](Words& w) { w.sit(); }},
        {"ride", "NAME RAFT|WHO DX DZ", "at y", "stands on a raft, or goes along with somebody, this far from their middle and y= above their feet, until the next step. So somebody carries a thing: being cup 0 0 as=flower, then ride cup wib y=3.4 is over Wib's head", [](Words& w) { w.ride(); }},
        {"leave", "NAME", "at", "is gone", [](Words& w) { w.leave(); }},
        {"say", "NAME \"words\"", "at over unseen", "the mouth moves and the words are typed below. unseen=1: said out of sight on purpose", [](Words& w) { w.speak(false); }},
        {"sing", "NAME \"words\"", "at over unseen", "the same, with a singing mouth", [](Words& w) { w.speak(true); }},
        {"voice", "NAME", "colour", "somebody who is only heard: an echo, the sea. They can say and sing", [](Words& w) { w.voice(); }},
        {"unseen", "NAME", "at over", "nobody should see them now: check says when they are in view after all", [](Words& w) { w.unseen(); }},
        {"note", "C-3", "at over tone loud", "a sound of the desk's own synth, in a window: tone= bass organ bell brass lead pluck chip air drone hum drop croak; loud= 0 to 1", [](Words& w) { w.note(); }},
        {"tune", "\"C-3 E-3:2 - G-3\"", "at beat times over tone loud", "notes one after another, in a window: :2 lasts two beats, - is a rest, beat= seconds, times= again and again. It stops while the story waits", [](Words& w) { w.tune(); }},
        {"shy", "NAME", "at over", "in a window, the story goes on only while nobody sees them. Look at them and everything they do waits; the wind and the sea do not. In a film it means nothing", [](Words& w) { w.shy(); }},
        {"meet", "NAME", "at", "in a window, the story waits at this second until somebody sees them", [](Words& w) { w.meet(); }},
        {"answer", "NAME \"words\"", "over", "what is said when somebody looks at one who is shy: the first line the first time, the next the next time", [](Words& w) { w.answer(); }},
        {"view", "NAME \"words\"", "around up within over", "a place to stand, for whoever goes round by hand: within= this many degrees of it they are drawn to it and this is said, the next line the next time. around= as in camera, up=88 is straight above. In a film it means nothing", [](Words& w) { w.view(); }},
        {"spot", "", "", "whoever turns the camera by hand stands still and turns their head, and does not go round things", [](Words& w) { w.spot(); }},
        {"captions", "off|bottom|top|clear", "", "where the words go; clear: each line at the foot, or at the top when a face would be under it", [](Words& w) { w.captions(); }},

        {"camera", "X Y Z", "look follow from away up around turn lens drift cut take at", "a shot. look=X,Y,Z or a name. follow=wib away=9 up=3 around=40 turn=2 keeps near them (around: 0 is south, 90 west; turn: degrees a second). from=wib look=0,20,50 looks out of their eyes. Shots flow into each other unless cut=1. take=1: somebody who holds the camera by hand is led here", [](Words& w) { w.camera(); }},
    };
    return t;
}
}  // namespace

const std::vector<std::string>& Place::verbs() {
    static const std::vector<std::string> v = [] { std::vector<std::string> o; for (auto& t : table()) o.push_back(t.name); return o; }();
    return v;
}

std::string Place::language() {
    Place p;
    std::ostringstream o;
    o << "One line is one thing. # begins a remark. x is east, z is north, y is up; one block is a step.\n"
         "NAME=VALUE words can be in any order: at= is when, in seconds; over= how long it takes.\n\n";
    for (auto& v : table()) {
        o << v.name << " " << v.takes;
        std::istringstream in(v.keys);
        for (std::string k; in >> k;) o << " " << k << "=";
        o << "\n    " << v.says << "\n";
    }
    auto list = [&](const char* title, const std::vector<std::string>& names) { o << "\n" << title; for (auto& n : names) o << " " << n; };
    list("stuffs:", p.stuffs.names());
    list("pieces:", p.pieces.names());
    list("cards:", p.cards.names());
    o << "\nmodes:";
    for (auto& m : modes()) o << " " << m.name << " (" << m.says << ")";
    o << "\n";
    return o.str();
}

std::string Place::line(const std::string& text) {
    given.push_back(text);
    painters.erase("ega64");                             // its colours were picked for the world as it was
    std::vector<std::string> words;
    std::vector<bool> quoted;
    for (size_t i = 0; i < text.size();) {
        if (text[i] == ' ' || text[i] == '\t' || text[i] == '\r') { ++i; continue; }
        if (text[i] == '#' && (i + 7 > text.size() || text.find_first_not_of("0123456789abcdefABCDEF", i + 1) < i + 7)) break;      // a remark, not a colour
        std::string w;
        bool q = false;
        while (i < text.size() && text[i] != ' ' && text[i] != '\t' && text[i] != '\r') {
            if (text[i] == '"' && !(words.size() && words[0] == "stuff")) {      // a mark of a material can be a "
                q = true;
                const size_t e = text.find('"', i + 1);
                if (e == std::string::npos) return "a \" is never closed";
                w += text.substr(i + 1, e - i - 1);
                i = e + 1;
            } else w += text[i++];
        }
        words.push_back(w);
        quoted.push_back(q);
    }
    if (words.empty()) return "";
    std::string name = words[0];
    size_t first = 1;
    if (name == "grow" && words.size() > 1) name += " " + words[1];
    const Verb* verb = nullptr;
    for (auto& v : table()) if (name == v.name) verb = &v;
    if (!verb && words[0] == "grow") return "grow what?" + near(name, verbs());
    if (!verb) {
        std::vector<std::string> firsts {"grow"};
        for (auto& v : verbs()) if (v.find(' ') == std::string::npos) firsts.push_back(v);
        return "no word " + words[0] + near(words[0], firsts);
    }
    Words w {*this, {}, {}, ""};
    for (; first < words.size(); ++first) {
        const size_t e = words[first].find('=');
        if (quoted[first] || e == std::string::npos || e == 0 || name == "stuff") { w.plain.push_back(words[first]); continue; }
        const std::string k = words[first].substr(0, e);
        std::vector<std::string> known;
        std::istringstream in(verb->keys);
        for (std::string s; in >> s;) known.push_back(s);
        if (std::find(known.begin(), known.end(), k) == known.end()) return name + " has no " + k + "=" + near(k, known);
        w.named[k] = words[first].substr(e + 1);
    }
    const double was = told;
    verb->run(w);
    if (was < 0 && told >= 0) told = was;               // a length that was given stays
    return w.bad.empty() ? "" : name + ": " + w.bad;
}

void Place::load(const std::string& text) {
    std::istringstream in(text);
    for (std::string l; std::getline(in, l);) {
        const std::string wrong = line(l);
        if (!wrong.empty()) moans.push_back({number(), wrong});
    }
}

}  // namespace land
