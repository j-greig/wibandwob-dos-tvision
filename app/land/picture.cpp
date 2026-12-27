// The picture of a place at a time: rays for the ground, water and sky, then whoever stands in it, then weather and words.
#include <cstring>
#include <functional>

#include "place.h"
#include "waves.h"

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
    return std::max(plain, base.inside(i, 0, k) ? floor[column(i, k)] : 0);
}
const Place::Being* Place::who(const std::string& name) const { for (auto& b : beings) if (b.name == name) return &b; return nullptr; }

float Place::Raft::deck(float dx, float dz) const {     // the first top with air over it
    const int x = (int) std::floor(dx + .5f), z = (int) std::floor(dz + .5f);
    bool in = false;
    for (int y = 0; y < piece.H; ++y) { if (piece.get(x, y, z)) in = true; else if (in) return (float) y; }
    return in ? (float) piece.H : 0;
}

// Blocks are centred on whole numbers here: a being at 3 stands in the middle of block 3, which the grid keeps from 3 to 4.
float Place::surface(float x, float z, double t) const { return sea.now(t) + waves.now(t) * swell(x, z, t); }
V Place::raftAt(const Raft& r, double t) const {
    V v = r.at.now(t);
    if (t >= r.afloat) v.y += surface(v.x, v.z, t);
    return v;
}
V Place::stand(const Being& b, double t, bool& walking, bool& sitting) const {
    walking = sitting = false;
    for (auto& s : b.sits) if (s.first <= t) sitting = s.second;
    size_t i = 0;
    while (i + 1 < b.steps.size() && b.steps[i + 1].at <= t) ++i;
    auto rides = [&](const Step& s, double when) {
        V v = s.to;
        for (auto& r : rafts) if (r.name == s.on) {
            const V a = raftAt(r, when);
            v = {a.x + s.to.x, a.y + r.deck(s.to.x, s.to.z) + r.bob * std::sin((float) when * 1.3f), a.z + s.to.z};
            return v;
        }
        if (const Being* other = who(s.on)) { bool w, sat; v = stand(*other, when, w, sat) + s.to; }      // words.cpp lets nobody ride whoever rides them
        return v;
    };
    std::function<V(size_t, double)> place = [&](size_t k, double when) -> V {
        const Step& s = b.steps[k];
        if (s.kind == 2) return rides(s, when);
        if (s.kind == 1 || k == 0) return s.to;
        const float u = clamp((float) ((when - s.at) / std::max(.05, s.over)));
        if (u >= 1) return s.to;
        const V from = place(k - 1, s.at);
        float along = mix(u, ease(u), .35f);
        if (s.even) {
            const float first = std::max(.1f, std::hypot(from.x - s.by.x, from.z - s.by.z)), share = std::max(.1f, std::hypot(s.to.x - s.by.x, s.to.z - s.by.z)) / first;
            along = std::fabs(1 - share) < .001f ? u : (1 - std::pow(share, u)) / (1 - share);
        }
        V v = mix(from, s.to, along);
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
            for (int y = f; y > plain && nowAt >= 0; --y) if (now.get(x, y - 1, z)) { f = y; break; }      // the ground may have gone
            sum += f; ++n;
        }
        v.y = sum / n;
    }
    if (t >= b.afloat && s.kind != 2) v.y = surface(v.x, v.z, t);
    v.y += b.lift;
    if (b.fall > 0) { const float u = clamp((float) ((t - b.from) / (.2 * std::sqrt(b.fall)))); v.y += b.fall * (1 - u * u); }
    return v;
}
V Place::faceOf(const std::string& name, double t) const {
    if (const Being* b = who(name)) { bool w, s; V v = stand(*b, t, w, s); return v + V {.5f, b->card->tall * (b->card->solid ? .6f : .78f), .5f}; }
    for (auto& r : rafts) if (r.name == name) return raftAt(r, t) + V {.5f, r.piece.H * .5f, .5f};
    return {};
}
bool Place::turned(const Being& b, V feet, V from, double t) const {
    const Gaze* g = nullptr;
    for (auto& q : b.gazes) if (q.at <= t) g = &q;
    if (!g || g->kind == 2) return false;
    const V to = (g->kind ? faceOf(g->who, t) : g->to + V {.5f, 0, .5f}) - feet, us = from - feet;
    return to.x * us.x + to.z * us.z < -.17f * std::hypot(to.x, to.z) * std::hypot(us.x, us.z);         // a little past sideways
}
bool Place::shy(const std::string& name, double t) const { for (auto& u : shies) if (u.who == name && t >= u.at && t < u.at + u.over) return true; return false; }
const Place::Say* Place::saying(const std::string& name, double t) const {
    for (auto& s : says) if (s.who == name && t >= s.at && t < s.at + s.over) return &s;
    return nullptr;
}

Solid Place::solidAt(double t) const {
    Solid s;
    s.ground = &now;
    s.arrive = {arriveX, arriveZ, reach.now(t)};
    for (auto& r : rafts) { V a = raftAt(r, t); a.y += r.bob * std::sin((float) t * 1.3f); s.loose.push_back({&r.piece, a, r.who}); }
    for (auto& f : falls) if (t >= f.at && t < f.at + f.over) {
        const float u = (float) ((t - f.at) / f.over);
        s.loose.push_back({&f.piece, f.to + V {0, f.from * (1 - u * u), 0}, f.who});
    }
    return s;
}
Bend Place::bendAt(double t) const {
    Bend b;
    b.curve = curve.now(t);
    b.level = ballY >= 0 ? ballY : (float) floorAt(0, 0);
    for (auto& f : folds) b.lines.push_back({f.side, f.where, f.y, f.turn.now(t)});
    return b;
}
// Where the camera is in the picture. On a ball it goes round with what it looks at; round folds it stays as it was written.
Eye Place::eyeAt(double t, int w, int h, const Shot* held, const Bend& bend) const {
    Eye e = filmed(held ? std::vector<Shot> {*held} : shots, t, w, h, [&](const std::string& n, double s) { const V v = faceOf(n, s); return bend.ball() ? v : bend.out(v); });
    if (held || !bend.ball()) return e;
    const Turn f = bend.at(e.look);
    e.at = bend.out(e.look) + f.way(e.at - e.look);
    e.look = bend.out(e.look);
    e.ahead = f.way(e.ahead); e.right = f.way(e.right); e.up = f.way(e.up);
    return e;
}

namespace {
struct Spot { V colour; Hit hit; float far {1e9f}; bool wet {false}; V at, up; float high {0}, waves {0}; };       // on a rough sea: which way it faces, -1 trough to 1 crest, how high the waves are

// A drawing leaned over so that its top points along `up` (across, down; in cells, a row counting 2), and `tall` of its height.
// Its feet stay where they are; a line is typed again with the character that leans as it does now.
Drawing leaned(const Drawing& g, int pose, V up, float tall, int& left, int& low) {
    const float a = up.x, b = up.y, half = g.cols / 2.f, high = 2 * g.rows * tall;          // the way across it is -b, a
    float x0 = 0, x1 = 0, y0 = 0, y1 = 0;
    for (float q : {-half, half}) for (float r : {0.f, high}) {
        const float x = a * r - b * q, y = (b * r + a * q) / 2;
        x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
    }
    left = (int) std::floor(x0); low = (int) std::ceil(y1);
    Drawing o;
    o.cols = (int) std::ceil(x1) - left + 1; o.rows = low - (int) std::floor(y0) + 1;
    o.head = o.rows; o.face = g.face;
    o.inside.assign((size_t) o.rows * o.cols, 0);
    o.poses[pose].assign(o.rows, std::vector<uint32_t>(o.cols, ' '));
    const int eighth = ((int) std::lround(std::atan2(a, -b) / (kPi / 4)) % 4 + 4) % 4;       // how many times 45 degrees, clockwise
    static const char kLines[] = "|/-\\";
    for (int r = 0; r < o.rows; ++r) for (int q = 0; q < o.cols; ++q) {
        const float x = (float) (left + q), y = 2.f * (low - o.rows + 1 + r) - 1;
        const float along = (x * a + y * b) / (2 * tall), across = -x * b + y * a;
        const int row = g.rows - 1 - (int) std::floor(along), col = (int) std::lround(across) + g.cols / 2;
        if (row < 0 || row >= g.rows || col < 0 || col >= g.cols) continue;
        o.inside[(size_t) r * o.cols + q] = g.inside[(size_t) row * g.cols + col];
        uint32_t ch = g.poses[pose][row][col];
        if (eighth) {
            int k = -1;
            if (ch == '|' || ch == 0x2502) k = 0; else if (ch == '/') k = 1; else if (ch == '-' || ch == '_' || ch == 0x2500) k = 2; else if (ch == '\\') k = 3;
            else if (ch >= 0x250C && ch <= 0x254B) ch = '+'; else if (ch >= 0x256D && ch <= 0x2570) ch = '+';
            if (k >= 0) ch = (unsigned char) kLines[(k + eighth) % 4];
        }
        o.poses[pose][r][q] = ch;
    }
    return o;
}
const V kOut[5] = {{}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, -1, 0}};
}  // namespace

std::string Place::shows(double t) const {
    std::string m = "ega";
    double when = -1;
    for (auto& d : displays) if (d.first <= t && d.first >= when) { m = d.second; when = d.first; }
    return m;
}
const Painter& Place::painterOf(const std::string& name) {
    auto& p = painters[name];
    if (p) return *p;
    const Mode& m = *mode(name);
    if (!m.pick) { p.reset(new Painter(m)); return *p; }
    std::vector<Cell> all;                      // a look through the film, for what its colours are
    for (int k = 0; k < 8; ++k) { const Frame f = frame(length() * (k + .5) / 8, 32, 20, nullptr, "vga"); all.insert(all.end(), f.cells.begin(), f.cells.end()); }
    return *(painters[name] = std::unique_ptr<Painter>(new Painter(picked(m, all))));
}
Eye Place::camera(double t, int w, int h) const { return eyeAt(t, w, h, nullptr, bendAt(t)); }

namespace {
// Whether a line belongs between two points of the picture. What is far off keeps only its outline.
// below: b is the one below a, not beside it.
bool apart(const Spot& a, const Spot& b, const Eye& eye, bool below) {
    if (a.wet != b.wet || !a.hit != !b.hit) return true;
    if (a.wet && a.waves > 0) return below && std::min(a.far, b.far) < 90 && std::fabs(dot(a.at - b.at, b.up)) > .55f * b.waves;        // a crest before the trough behind it
    if (a.wet || !a.hit) return false;
    const float wide = eye.fx / std::max(a.far, b.far);                     // how many cells wide a block is here
    if (a.hit.body != b.hit.body) return true;
    if (std::fabs(a.far - b.far) > 3 + .12f * std::min(a.far, b.far) && size(a.at - b.at) > 4) return true;
    if (a.hit.face == 2 && b.hit.face == 2) return wide > .9f && a.hit.y != b.hit.y;
    if (a.hit.face == 2 || b.hit.face == 2) return wide > (!below ? 2.2f : a.hit.face == 2 ? .9f : 5);         // the lip of a step before its foot
    if (wide < 3.5f) return false;
    return a.hit.face != b.hit.face || (a.hit.face == 1 ? std::fabs(a.at.x - b.at.x) > .5f : std::fabs(a.at.z - b.at.z) > .5f);
}

void inLines(Frame& f, std::vector<float>& depth, const Eye& eye, const std::function<Spot(V, V)>& look, const std::function<Cell(V)>& above, const std::function<bool(const Spot&)>& shadowed, V seaInk, const Painter& painter, const Stuffs& stuffs, double t) {
    const int w = f.w, h = f.h;
    const V black {};
    std::vector<Spot> corner((size_t) (w + 1) * (h + 1));
    for (int y = 0; y <= h; ++y) for (int x = 0; x <= w; ++x) corner[(size_t) y * (w + 1) + x] = look(eye.at, eye.way((float) x, (float) y));
    // A flat material is typed all over with its own words, so inside it only the turn of a corner counts, and that shows in the words.
    auto typed = [&](const Spot& s) { return s.hit && !s.wet && stuffs.all[s.hit.stuff].flat; };
    auto apart = [&](const Spot& a, const Spot& b, const Eye& e, bool below) { return typed(a) || typed(b) ? false : land::apart(a, b, e, below); };
    std::vector<char> way((size_t) w * h, ' ');
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const Spot *a = &corner[(size_t) y * (w + 1) + x], *b = a + 1, *c = a + w + 1, *e = c + 1;
        const bool top = apart(*a, *b, eye, false), left = apart(*a, *c, eye, true), right = apart(*b, *e, eye, true), under = apart(*c, *e, eye, false);
        const int n = top + left + right + under;
        char& ch = way[(size_t) y * w + x];
        if (n < 2) continue;
        if (n > 3) ch = '+';
        else if (left && right) ch = '-';
        else if (top && under) ch = '|';
        else ch = (top && left) || (right && under) ? '/' : '\\';
    }
    auto at = [&](int x, int y) { return x < 0 || y < 0 || x >= w || y >= h ? ' ' : way[(size_t) y * w + x]; };
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const size_t i = (size_t) y * w + x;
        const V ray = eye.way(x + .5f, y + .5f);
        const Spot mid = look(eye.at, ray);
        depth[i] = mid.far * dot(ray, eye.ahead);
        f.owners[i] = (uint16_t) mid.hit.owner;
        const Cell none {' ', painter.nearest(black), painter.nearest(black)};
        if (typed(mid)) {
            const Stuff& s = stuffs.all[mid.hit.stuff];
            const auto& words = mid.hit.face == 2 ? s.marks : mid.hit.face == 1 ? s.eastMarks : s.sideMarks;
            const float along = mid.hit.face == 1 ? mid.hit.z + mid.hit.on.z : mid.hit.x + mid.hit.on.x, up = mid.hit.face == 2 ? mid.hit.z : mid.hit.y;
            const int n = (int) words.size(), k = (int) std::floor(along * std::max(1.f, eye.fx / mid.far) + .5f) + (int) up;
            const uint32_t c = words[(size_t) ((k % n + n) % n)];
            f.cells[i] = c ? painter.mark(c, mid.colour, black) : none;
            continue;
        }
        uint32_t ch = (unsigned char) way[i];
        const Spot* from = &mid;                                            // the line is the nearest thing's
        for (int k = 0; k < 4; ++k) { const Spot& q = corner[(size_t) (y + k / 2) * (w + 1) + x + k % 2]; if (ch != ' ' && q.far < from->far) from = &q; }
        if (ch == '-') ch = apart(corner[(size_t) y * (w + 1) + x], mid, eye, true) ? '-' : '_';
        else if ((ch == '/' || ch == '\\') && at(x - 1, y) != ' ' && at(x + 1, y) != ' ' && at(x - 1, y) != '|' && at(x + 1, y) != '|') ch = '-';
        else if ((ch == '/' || ch == '\\') && at(x, y - 1) == '|' && at(x, y + 1) == '|') ch = '|';
        if (ch == ' ') {
            if (mid.wet && mid.waves > 0) {                                 // each mark leans as the water does there, thick on the crests
                const float cell = mid.far / eye.fx, step = std::exp2(std::ceil(std::log2(std::max(.1f, cell * 1.2f))));
                const float roll = chance((int) std::floor(mid.at.x / step), (int) std::floor(mid.at.z / step), 77), lean = dot(mid.up, eye.right), foam = clamp(mid.high * 2.2f - .7f);
                const float faces = clamp(-dot(mid.up, unit(V {ray.x, 0, ray.z})) * 1.7f);          // the side of a wave that looks at us
                if (roll > .04f + .55f * faces + .12f * clamp(std::fabs(lean) * 1.5f) + .9f * foam) { f.cells[i] = none; continue; }
                const uint32_t c = foam > .5f ? (roll < .25f ? '^' : '~') : lean > .16f ? '\\' : lean < -.16f ? '/' : mid.high > -.2f ? '~' : '_';
                f.cells[i] = painter.mark(c, mix(seaInk * (.7f + .5f * mid.high), V {.95f, .98f, 1}, foam * .9f) * mix(1.f, .55f, clamp(mid.far / 220)), black);
                continue;
            }
            if (mid.wet) { const float r = chance((x + (int) std::floor(t * 1.5)) / 2, y, 77); f.cells[i] = r > .9f ? painter.mark('~', mid.colour * 1.2f, black) : none; continue; }
            if (!mid.hit) { f.cells[i] = above(ray); continue; }
            const Stuff& s = stuffs.all[mid.hit.stuff];
            if (shadowed(mid)) { f.cells[i] = painter.mark(':', mix(s.top, V {.7f, .75f, .7f}, .35f), black); continue; }
            const std::vector<uint32_t>& set = mid.hit.face == 2 ? s.marks : s.sideMarks;
            const float roll = chance(mid.hit.x, mid.hit.z * 3 + mid.hit.face, mid.hit.y), wide = eye.fx / mid.far;
            const V& o = mid.hit.on;
            const bool middle = std::fabs(o.x - .5f) < .5f / wide && std::fabs(o.z - .5f) < .5f / wide;            // one mark for a block, near or far
            const bool some = mid.hit.face == 2 ? (wide < 1 || middle) && chance(mid.hit.x, mid.hit.z, 41) > .72f : wide > 3 && chance(mid.hit.x, mid.hit.y, mid.hit.z) > .8f && std::fabs(o.y - .5f) < .5f / wide;
            const uint32_t m = set.empty() ? 0 : set[(size_t) (roll * set.size())];
            f.cells[i] = s.glow ? painter.mark(':', s.top, black) : some && m && m != 0x2591 && m != 0x2592 ? painter.mark(m, mix(mid.colour, s.top, .3f), black) : none;
            continue;
        }
        const V own = from->hit ? stuffs.all[from->hit.stuff].top : from->colour;
        f.cells[i] = painter.mark(ch, mix(from->colour, own, .45f), black);
    }
}
}  // namespace

// Where each letter of a thread is, as far as it has been let out.
std::vector<std::pair<V, uint32_t>> Place::letters(const Thread& s, double t) const {
    std::vector<std::pair<V, uint32_t>> all;
    const std::vector<V>& p = s.through;
    const size_t n = p.size();
    auto along = [&](size_t i, float u) {                                   // through every place, without a corner
        const V a = i ? p[i - 1] : p[0] * 2 - p[1], b = p[i], c = p[i + 1], e = i + 2 < n ? p[i + 2] : c * 2 - b;
        return (b * 2 + (c - a) * u + (a * 2 - b * 5 + c * 4 - e) * (u * u) + (b * 3 - a - c * 3 + e) * (u * u * u)) * .5f + V {.5f, .5f, .5f};
    };
    if (s.fly) {                                                            // the whole of it is on its way, the first letter ahead
        const float u = (float) ((t - s.at) / std::max(.01, s.over));
        if (u >= 1) return all;
        std::vector<std::pair<float, V>> road {{0.f, along(0, 0)}};
        for (size_t i = 0; i + 1 < n; ++i) for (int k = 1; k <= 24; ++k) { const V to = along(i, k / 24.f); road.push_back({road.back().first + size(to - road.back().second), to}); }
        const float far = road.back().first, head = clamp(u) * (far + s.words.size() * s.apart);
        for (size_t k = 0; k < s.words.size(); ++k) {
            const float at = head - k * s.apart;
            if (at < 0 || at > far || s.words[k] == ' ') continue;
            size_t i = 1;
            while (i + 1 < road.size() && road[i].first < at) ++i;
            const V sway {0, .25f * s.tall * std::sin(at * .35f + k * .5f), 0};
            all.push_back({mix(road[i - 1].second, road[i].second, (at - road[i - 1].first) / std::max(1e-3f, road[i].first - road[i - 1].first)) + sway, s.words[k]});
        }
        return all;
    }
    float owed = 0;
    V was = along(0, 0);
    for (size_t i = 0; i + 1 < n; ++i) {
        const int bits = std::max(4, (int) (size(p[i + 1] - p[i]) / s.apart * 6));
        for (int k = 1; k <= bits; ++k) {
            const V to = along(i, k / (float) bits);
            for (owed += size(to - was); owed >= s.apart; owed -= s.apart) all.push_back({to, s.words[all.size() % s.words.size()]});
            was = to;
        }
    }
    all.resize((size_t) (all.size() * clamp((float) ((t - s.at) / std::max(.01, s.over)))));
    return all;
}

Frame Place::frame(double t, int w, int h, const Shot* held, const std::string& display, const Look* now1) {
    const double live = now1 ? now1->live : t;              // what moves by itself goes on while the story waits
    const std::string modeName = display.empty() ? shows(t) : display;
    const Painter* const painter = &painterOf(modeName);
    const bool sixteen = modeName == "ega" || modeName == "ega64";
    groundAt(t);
    const Say* const answer = now1 && now1->view >= 0 ? (now1->view < (int) views.size() && live < now1->since + views[now1->view].say.over + .5 ? &views[now1->view].say : nullptr) : now1 && now1->looks > 0 && !answers.empty() && live >= now1->since && live < now1->since + answers[(size_t) (now1->looks - 1) % answers.size()].over + .5
        ? &answers[(size_t) (now1->looks - 1) % answers.size()] : nullptr;
    const Solid solid = solidAt(t);
    const Bend bend = bendAt(t);
    const Day noon = day(hour.now(t), air.west, air.noon);        // as it is at the middle of the ground
    const float water = sea.now(t), far = fog.now(t);
    const bool wet = water > -900;
    const float rough = bend.flat() ? waves.now(t) : 0;
    const Eye eye = [&] {
        Eye e = eyeAt(t, w, h, held, bend);
        V p = bend.in(e.at);
        const float was = p.y;
        const int x = (int) std::floor(p.x), z = (int) std::floor(p.z);             // never inside the ground
        int y = (int) std::floor(p.y - .4f);
        while (y < now.H && now.get(x, y, z)) ++y;
        if (y > (int) std::floor(p.y - .4f)) p.y = y + .6f;
        if (wet) p.y = std::max(p.y, water + .5f);
        if (p.y > was) e.at = bend.ball() ? bend.out(p) : p;
        return e;
    }();
    // On a ball each place has its own hour and its own sky: this is the one over what the camera looks at.
    const Turn home = bend.ball() ? bend.at(bend.in(eye.look)) : Turn {};
    const Day d = bend.ball() ? dayWith(home.back(noon.sun)) : noon;
    auto place = [&](V p, float& x, float& y, float& far) { return eye.place(bend.out(p), x, y, far); };
    auto dayAt = [&](V p) {                     // the light at a place of the flat ground
        if (bend.flat()) return d;
        const V sun = bend.at(p).back(noon.sun);
        if (bend.ball()) return dayWith(sun);
        Day q = d;
        q.sun = sun;
        q.up = std::asin(clamp(sun.y, -1, 1)) / kTurn;
        return q;
    };

    // Lights: the ones carried and placed, and the pieces that glow.
    std::vector<Lamp> lamps;
    for (auto& f : fires) if (t >= f.from && t < f.to) lamps.push_back({f.on.empty() ? f.at + V {.5f, .5f, .5f} : faceOf(f.on, t) + V {.8f, -1, -.4f}, f.colour * (.94f + .06f * std::sin((float) live * 9 + f.line)), f.reach});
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
    for (auto& b : beings) if (b.card->glow && dusk > 0 && t >= b.from && t < b.gone) {
        bool w1, s1;
        const V v = stand(b, t, w1, s1);
        lamps.push_back({v + V {.5f, b.card->tall * .8f, -.3f}, V {1, .72f, .36f} * clamp((dusk - .75f * chance((int) v.x, (int) v.z, 61)) * 6), 12});
    }
    struct Shown { const Being* b; V feet; bool walks, sits; };
    std::vector<Shown> shown;
    std::vector<Post> posts;
    for (auto& b : beings) if (t >= b.from && t < b.gone) {
        Shown s {&b, {}, false, false};
        s.feet = stand(b, t, s.walks, s.sits) + V {.5f, 0, .5f};
        if (b.thing || size(bend.out(faceOf(b.name, t)) - eye.at) > .9f) shown.push_back(s);                          // nobody sees their own face
        posts.push_back({s.feet, b.card->tall * .9f, b.card->solid ? b.card->tall * .3f : .7f});
    }

    // The colour a ray comes back with.
    auto ground = [&](const Hit& k, V at) {
        const Stuff& s = stuffs.all[k.stuff];
        const V sign = kOut[k.face] * ((k.face == 1 && at.x < k.x + .5f + (k.body >= 0 ? solid.loose[k.body].at.x : 0)) || (k.face == 3 && at.z < k.z + .5f + (k.body >= 0 ? solid.loose[k.body].at.z : 0)) ? -1.f : 1.f);
        V c = k.face == 2 ? s.top : k.face == 1 ? s.east : s.side;
        if (s.flat) return c;
        if (s.lip && k.face != 2 && k.on.y > .68f) c = s.top * .9f;
        const float rough = s.grain * clamp(1.3f - k.far / 45);          // far off, a hill is one thing and not a thousand
        c = c * (1 + rough * (k.face == 2 ? .04f * chance(k.x, k.z, k.y) - .02f : .16f * chance(k.face == 1 ? k.z : k.x, k.y / 3, k.face) - .10f));     // a side is planks of earth, a top is one meadow
        if (s.glow) return mix(c, s.top, .5f) * mix(.9f, 1.15f, dusk);
        const V light = lit(solid, bend.flat() ? d : dayAt(at), lamps, posts, at, sign);
        const float much = std::max({light.x, light.y, light.z, .01f});
        c = times(c, light * (std::min(1.17f, std::floor(much * 6 + .5f) / 6) / much));          // in steps, so a face is one flat colour
        if (wet && at.y < water + .25f) c = mix(c, seaColour * .8f, .4f);
        return c;
    };
    auto heaven = [&](const Air& a, V way, double when, bool sun = true) { return sky(d, a, home.back(way), when, sun); };
    auto haze = [&](V c, float at, V way) {
        const float u = clamp((at - far * .35f) / (far * .65f));
        if (u <= 0) return c;
        return mix(c, heaven(Air {air.west, 0, 0, air.tint, air.squares}, home.way(unit([&] { V q = home.back(way); q.y = std::max(0.f, q.y); return q; }())), live, false), std::pow(u, .8f));
    };
    Air plainAir = air;                         // the sky without its stars, which are characters
    plainAir.stars = 0;
    float bow = 0, bowWide = 7;
    for (auto& b : bows) if (t >= b.from && t < b.to) { bow = .85f * clamp((float) ((t - b.from) / b.over)) * clamp((float) ((b.to - t) / b.over)); bowWide = b.wide; }
    const float reach = far > 1e4f ? std::max(320.f, size(eye.look - eye.at) + 200) : far;       // how far a look goes: the fog's end, or 320, or past what a camera far away looks at
    auto bare = [&](V from, V way) {
        Spot s;
        V lies;                                 // where on the flat ground it is
        s.hit = bend.flat() ? cast(solid, from, way, reach) : bend.cast(solid, from, way, reach, lies);
        if (plain && way.y < -1e-5f) {
            const float at = (plain - from.y) / way.y;
            if (at > 0 && at < s.hit.far) {
                const float under = std::asin(clamp(-way.y)) / kTurn, wave = .5f + .5f * std::sin((float) live * 1.7f + std::atan2(way.x, way.z) * 40) * std::sin((float) live * .9f + std::atan2(way.x, way.z) * 90);
                const bool sunk = wet && water > plain && from.y > water;                 // the sea lies over it
                if (!sunk && under < mirage * (.45f + .55f * wave) && d.up > 0) {                 // hot air over the sand bends the sky up from below
                    s.colour = mix(sky(d, plainAir, unit(V {way.x, -way.y * 2 + .01f, way.z}), live), d.low, .3f);
                    s.far = at;
                    return s;
                }
                const V p = from + way * at;
                s.hit = Hit {};
                s.hit.far = at; s.hit.stuff = plainStuff; s.hit.face = 2; s.hit.endless = true;
                s.hit.x = (int) std::floor(clamp(p.x, -1e6f, 1e6f)); s.hit.y = plain - 1; s.hit.z = (int) std::floor(clamp(p.z, -1e6f, 1e6f));
                s.hit.on = {p.x - std::floor(p.x), 1, p.z - std::floor(p.z)};
                s.far = at; s.at = p;
                // Long low waves of ground, wider and fainter the further off, and then only the light at the edge of it.
                const float roll = std::sin(p.z * .11f + 2.2f * std::sin(p.x * .021f)) + .6f * std::sin(p.z * .037f - p.x * .013f + 1);
                V c = ground(s.hit, p) * (1 + .05f * clamp(roll, -1, 1) * clamp(1.4f - at / 500));
                s.colour = haze(mix(c, mix(d.low, c, .35f), clamp((at - 60 - std::max(0.f, size(eye.look - eye.at) - 250)) / 900)), std::min(at, far), way);
                if (!sunk) return s;
            }
        }
        if (wet && (bend.ball() || way.y < -1e-4f || (rough > 0 && from.y < water + rough))) {
            float at = bend.ball() ? -1 : (water - from.y) / way.y;
            if (rough > 0) {                    // step along until the water is above, then halve
                at = -1;
                const float most = std::min({s.hit.far, reach, 400.f});
                float u = from.y > water + rough ? (water + rough - from.y) / way.y : .3f, was = u;
                for (int k = 0; k < 160 && u < most; ++k) {
                    const V p = from + way * u;
                    if (p.y > water + rough && way.y >= 0) break;
                    if (p.y < water + rough * swell(p.x, p.z, t)) {
                        for (int j = 0; j < 6; ++j) { const float mid = (was + u) / 2; const V q = from + way * mid; if (q.y < water + rough * swell(q.x, q.z, t)) u = mid; else was = mid; }
                        at = u;
                        break;
                    }
                    was = u; u += std::max(.3f, u * .018f);
                }
                if (at < 0 && way.y < -1e-4f && u >= 400) at = (water - from.y) / way.y;                 // too far to tell
            }
            V up {0, 1, 0};
            if (bend.ball()) {                  // the sea is a ball too
                const V v = from - bend.middle();
                const float r = 1 / bend.curve + water - bend.level, b = dot(v, way), under = b * b - dot(v, v) + r * r;
                if (r > 0 && under > 0) { at = -b - std::sqrt(under); up = unit(v + way * at); }
            }
            if (at > 0 && at < s.hit.far) {
                const V p = from + way * at;
                if (rough > 0) { up = swellUp(p.x, p.z, t, rough); s.up = up; s.high = swell(p.x, p.z, t); s.waves = rough; }
                V back = way - up * (2 * dot(way, up));
                if (!bend.ball()) back.y = std::max(back.y, .02f);
                back = unit(back);
                V there;
                const Hit r = bend.flat() ? cast(solid, p + up * .02f, back, 70) : bend.cast(solid, p + up * .02f, back, 70, there);
                V seen = r ? times(r.face == 2 ? stuffs.all[r.stuff].top : r.face == 1 ? stuffs.all[r.stuff].east : stuffs.all[r.stuff].side, d.shade + d.sunlight * .4f) : heaven(Air {air.west, air.clouds * .7f, 0, air.tint, air.squares}, back, live);
                if (r && stuffs.all[r.stuff].glow) seen = stuffs.all[r.stuff].top;
                const float skim = std::pow(1 - clamp(-dot(way, up)), 3.f);
                const V flat = bend.ball() ? bend.in(p) : p;
                const Day here = dayAt(flat);
                V deep = times(seaColour * 1.25f, here.shade + here.sunlight * .45f);
                if (s.hit) { const float down = (s.hit.far - at); deep = mix(ground(s.hit, bend.flat() ? from + way * s.hit.far : lies), deep, clamp(.35f + down * .22f)); }
                for (auto& l : lamps) { const float q = 1 - size(l.at - flat) / (l.reach * 1.2f); if (q > 0) deep = deep + l.colour * (q * q * .5f); }
                s.colour = mix(deep, seen, .12f + .6f * skim);
                if (rough > 0) s.colour = mix(s.colour, V {.92f, .96f, 1} * mix(1.f, .5f, d.dark), .75f * clamp(s.high * 2.2f - 1.25f)) * (.82f + .22f * s.high);
                s.wet = true; s.far = at; s.at = p;
                s.colour = haze(s.colour, std::min(at, far), way);
                if (far > 1e4f) s.colour = mix(s.colour, d.low, clamp((at - 90) / 400) * .8f);
                return s;
            }
        }
        if (s.hit) { s.far = s.hit.far; s.at = from + way * s.far; s.colour = haze(ground(s.hit, bend.flat() ? s.at : lies), s.far, way); }
        else s.colour = far < 1e4f ? mix(heaven(plainAir, way, live), haze({}, 1e9f, way), clamp(1 - home.back(way).y * 3) * clamp(200 / far)) : heaven(plainAir, way, live);
        return s;
    };
    auto look = [&](V from, V way) {
        Spot s = bare(from, way);
        if (bow > 0) s.colour = rainbow(d, way, s.colour, bow * clamp((s.far - 14) / 22), bowWide);             // it hangs in the rain between us and what is far
        return s;
    };
    bool lines = false;
    for (auto& q : drawn) if (t >= q.first) lines = q.second;
    const V black {};
    // One ray and one character for each cell. Marks belong to their block, so they move with it.
    Frame f;
    f.w = w; f.h = h;
    f.cells.resize((size_t) w * h);
    f.owners.resize((size_t) w * h);
    std::vector<float> depth((size_t) w * h);
    const float sunward = std::atan2(d.sun.x, d.sun.z);
    if (lines) inLines(f, depth, eye, look, [&](V way) {
        const V c = heaven(air, way, live);
        if (d.up > -6 && size(c - heaven(air, way, live, false)) > .3f) return painter->mark(size(c - V {1, .95f, .62f}) < .05f ? ':' : '.', V {1, .9f, .4f}, black);        // the sun
        const V star = c - heaven(plainAir, way, live);
        if (star.x + star.y + star.z > .12f) return painter->mark(star.x + star.y + star.z > .5f ? '*' : '.', V {.8f, .8f, .75f}, black);
        if (d.dark > .6f && c.x > .9f) return painter->mark(':', V {.93f, .93f, .86f}, black);       // the moon
        return Cell {' ', painter->nearest(black), painter->nearest(black)};
    }, [&](const Spot& s) { return s.hit.face == 2 && d.up > 0 && blocked(solid, s.at + V {0, .02f, 0}, d.sun, 90); }, seaColour * 1.5f, *painter, stuffs, t);
    else for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const size_t i = (size_t) y * w + x;
        const V way = eye.way(x + .5f, y + .5f);
        const Spot a = look(eye.at, way);
        Cell& c = f.cells[i];
        depth[i] = a.far * dot(way, eye.ahead);
        f.owners[i] = (uint16_t) a.hit.owner;
        const Cell plain = painter->flat(a.colour);         // a colour mixed from two is a character already
        const V dim = a.colour * .6f, light = mix(a.colour, V {1, 1, .92f}, .4f);
        if (a.wet) {
            const V level = home.back(way);
            const float off = std::remainder(std::atan2(level.x, level.z) - sunward, 2 * kPi);
            const int beat = (int) std::floor(live * 2);
            if (d.up > -2 && d.up < 40 && std::fabs(off) < .055f + .02f * chance(y, beat)) c = painter->mark((y + beat) % 2 ? 0x2550 : 0x2500, mix(d.low, V {1, .95f, .6f}, .7f), a.colour);      // the sun's road
            else if (a.waves > 0) { const float lean = dot(a.up, eye.right); c = plain.ch == ' ' && chance((int) std::floor(a.at.x * 2), (int) std::floor(a.at.z * 2), 77) > .7f ? painter->mark(a.high > .5f ? '^' : lean > .16f ? '\\' : lean < -.16f ? '/' : '~', light, a.colour) : plain; }
            else if (plain.ch == ' ' && chance((x + (int) std::floor(live * 1.5)) / 2, y, 77) > .86f) c = painter->mark(0x2248, light, a.colour);
            else c = plain;
            continue;
        }
        if (!a.hit) {
            const V bright = heaven(air, way, live) - heaven(plainAir, way, live);
            const float star = bright.x + bright.y + bright.z;
            c = star > .12f ? painter->mark(star > .9f ? '+' : star > .5f ? '*' : 0x00B7, a.colour + bright, a.colour) : plain;
            continue;
        }
        if (stuffs.all[a.hit.stuff].glow && eye.fx / a.far >= 4) {          // near by, a lamp is panes of light in a frame, not one flat patch
            const V& o = a.hit.on;
            const float p = a.hit.face == 1 ? o.z : o.x, q = a.hit.face == 2 ? o.z : o.y, thin = std::max(.09f, .8f * a.far / eye.fx);
            if (std::min(p, 1 - p) < thin || std::min(q, 1 - q) < thin * .5f || std::fabs(p - .5f) < thin * .5f) { c = painter->flat(times(a.colour, V {.62f, .30f, .06f})); continue; }
        }
        const Stuff& s = stuffs.all[a.hit.stuff];
        const std::vector<uint32_t>& set = a.hit.face == 2 ? s.marks : s.sideMarks;
        const float roll = chance(a.hit.x, a.hit.z * 3 + a.hit.face, a.hit.y + (s.leaf ? (int) std::floor(live * .9f) : 0));
        const uint32_t ch = set.empty() || s.glow || (a.hit.endless && eye.fx / a.far < 1.2f) ? 0 : set[(size_t) (roll * set.size())];
        c = ch && plain.ch == ' ' ? painter->mark(ch, ch == 0x2592 || ch == 0x2591 || roll < .8f ? dim : light, a.colour) : plain;
    }

    auto stamp = [&](int x, int y, float z, uint32_t ch, V ink, const V* paper) {
        if (x < 0 || y < 0 || x >= w || y >= h || depth[(size_t) y * w + x] < z) return false;
        Cell& c = f.cells[(size_t) y * w + x];
        if (paper) c = painter->mark(ch, ink, *paper); else c = painter->over(ch, ink, c);
        return true;
    };

    // The words of a road lie on their step, spread with its width. The nearest are laid first and no word is laid over another.
    std::vector<std::pair<float, const Tread*>> laid;
    for (auto& r : treads) if (t >= r.from && t < r.to) laid.push_back({dot(bend.out(r.at) - eye.at, eye.ahead), &r});
    std::sort(laid.begin(), laid.end());
    std::vector<bool> taken((size_t) w * h);
    for (auto& o : laid) {
        const Tread& r = *o.second;
        const Turn lies = bend.at(r.at);
        const V ahead = lies.back(eye.ahead), right = lies.back(eye.right), across {r.along.z, 0, -r.along.x};
        const bool side = std::fabs(dot(r.along, unit(V {ahead.x, 0, ahead.z}))) < .6f;             // seen from the side it runs along the road
        const V way = side ? r.along : across, reach = way * ((dot(way, right) < 0 ? -.5f : .5f) * (side ? r.deep : r.wide));
        float x0, y0, z0, x1, y1, z1, x, y, z;
        if (!place(r.at - reach, x0, y0, z0) || !place(r.at + reach, x1, y1, z1) || !place(r.at, x, y, z)) continue;
        const int n = (int) r.word.size(), room = (int) (x1 - x0), row = (int) std::floor(y);
        if (room < n || row < 0 || row >= h) continue;
        const int apart = clamp((room - 1.f) / n, 1, 3), from = (int) std::floor(x) - (n - 1) * apart / 2, last = (n - 1) * apart + 1;
        bool free = true;
        for (int k = -1; k <= last; ++k) if (from + k >= 0 && from + k < w) free = free && !taken[(size_t) row * w + from + k];
        if (!free) continue;
        const Being* b = r.by.empty() ? nullptr : who(r.by);
        const V ink = !b ? V {1, 1, 1} : sixteen && b->card->ega.x >= 0 ? b->card->ega : b->card->colour, board = lines ? black : times(r.colour * .3f, d.shade + d.sunlight * .5f);
        for (int k = -1; k <= last; ++k) {
            const int cx = from + k;
            if (cx < 0 || cx >= w) continue;
            taken[(size_t) row * w + cx] = true;
            stamp(cx, row, z - 1.5f - z / 8, k >= 0 && k % apart == 0 && k / apart < n ? r.word[k / apart] : ' ', ink, &board);
        }
    }

    // Words as big as a bridge, each letter typed with itself. From far off a letter is one character on a plate.
    for (auto& g : spans) if (t >= g.from && t < g.to + 1.2) {
        const float u = g.by.empty() ? 1 : clamp((float) ((t - g.from) / .45)), grown = mix(.05f, 1, u * u), down = t > g.to ? 26 * (float) ((t - g.to) * (t - g.to)) : 0;
        const V rests = (g.a + g.b) * .5f + V {0, -g.tall / 2 - down, 0}, mid = u < 1 ? mix(faceOf(g.by, g.from), rests, u) + V {0, 3 * std::sin(u * kPi), 0} : rests;
        const float far = size(g.b - g.a) * grown, tall = g.tall * grown;
        const V way = unit(g.b - g.a), face = V {way.z, 0, -way.x};
        const int cols = (int) g.whose.size();
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, z = 0;
        bool ahead = true;
        for (float i : {-.5f, .5f}) for (float j : {-.5f, .5f}) {
            float x, y;
            ahead = ahead && place(mid + way * (far * i) + V {0, tall * j, 0}, x, y, z);
            x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
        }
        if (!ahead || dot(eye.at - mid, face) <= 0) continue;
        const bool small = (x1 - x0) / cols < .77f || y1 - y0 < 3.4f;
        const V paper = lines ? black : g.colour, ink = lines ? g.colour : g.colour * .15f;
        std::vector<std::pair<int, uint32_t>> typed;                    // far off: the middle column of each letter
        for (int k = 0; small && k < cols; ++k) if (g.whose[k] && (!k || g.whose[k - 1] != g.whose[k])) {
            int n = k; while (n + 1 < cols && g.whose[n + 1]) ++n;
            typed.push_back({(k + n) / 2, g.whose[k]});
        }
        // Seen straight on, each letter gets whole cells, or its strokes come out thick and thin.
        float lx, ly, rx, ry, lz, rz;
        const bool straight = !small && place(mid - way * (far / 2), lx, ly, lz) && place(mid + way * (far / 2), rx, ry, rz) && std::fabs(ly - ry) < 1 && std::fabs(lz - rz) < .15f * lz;
        if (straight) {
            const int top = (int) std::lround(y0), high = std::max(5, (int) std::lround(y1 - y0));
            int free = -10000;                                                  // always a cell of air between two letters
            for (int k = 0; k < cols; ++k) if (g.whose[k] && (!k || !g.whose[k - 1])) {
                int n = k; while (n + 1 < cols && g.whose[n + 1]) ++n;
                const float each = (rx - lx) / cols;
                const int from = std::max(free, (int) std::lround(lx + k * each)), wide = std::max(n - k + 1, (int) std::floor((n + 1 - k) * each + .3f));
                free = from + wide + 1;
                for (int r = 0; r < high; ++r) for (int q = 0; q < wide; ++q)
                    if (g.rows[r * 5 / high][k + (int) ((q + .5f) * (n - k + 1) / wide)]) stamp(from + q, top + r, mix(lz, rz, k / (float) cols) - 2.4f, g.whose[k], ink, &paper);
            }
            continue;
        }
        const int row = (int) std::floor((y0 + y1) / 2);
        for (int cy = std::max(0, (int) std::floor(y0)); cy <= std::min(h - 1, (int) y1); ++cy) for (int cx = std::max(0, (int) std::floor(x0)); cx <= std::min(w - 1, (int) x1); ++cx) {
            const V ray = eye.way(cx + .5f, cy + .5f);
            const float under = dot(ray, face);
            if (std::fabs(under) < 1e-4f) continue;
            const float reach1 = dot(mid - eye.at, face) / under;
            const V p = eye.at + ray * reach1 - mid;
            const float i = (dot(p, way) / far + .5f) * cols, j = (.5f - p.y / tall) * 5;
            if (reach1 <= 0 || i < 0 || i >= cols || j < 0 || j >= 5) continue;
            uint32_t ch = ' ';
            if (small) { for (auto& q : typed) { float x, y, zz; if (cy == row && place(mid + way * ((q.first + .5f) / cols - .5f) * far, x, y, zz) && (int) x == cx) ch = q.second; } }
            else if (g.rows[(int) j][(int) i]) ch = g.whose[(int) i]; else continue;
            stamp(cx, cy, reach1 * dot(ray, eye.ahead) - .6f, ch, ink, &paper);
        }
    }

    // Cards, the furthest first.
    std::vector<bool> drawnOn((size_t) w * h);              // a drop of rain falls behind the characters of a drawing, or a house loses its letters
    std::vector<std::pair<float, size_t>> order;
    for (size_t i = 0; i < shown.size(); ++i) order.push_back({-dot(bend.out(shown[i].feet) - eye.at, eye.ahead), i});
    std::sort(order.begin(), order.end());
    for (auto& o : order) {
        const Shown& s = shown[o.second];
        const Card& card = *s.b->card;
        const Say* line = answer && answer->who == s.b->name ? answer : answer ? nullptr : saying(s.b->name, t);
        float x, y, z, hx, hy, hz;
        Seen seen {s.b->name, line ? line->words : "", 0, 0, 0, 0, true, s.b->thing};
        const bool ahead = place(s.feet, x, y, z) && place(s.feet + V {0, card.tall, 0}, hx, hy, hz);
        if (!ahead) { f.seen.push_back(seen); continue; }
        float rows = y - hy, stands = s.b->pop > 0 ? clamp((float) ((t - s.b->from) / s.b->pop)) : 1;
        if (stands < 1) stands = std::sin(stands * kPi / 2 * (1 + .5f * (1 - stands)));     // up a little past straight, and back
        V top {0, -1, 0};                                                       // the way its head is from its feet, across and down
        if (!bend.flat()) {
            const V to {hx - x, 2 * (hy - y), 0};
            const float long1 = size(to) / 2, whole = card.tall * eye.fy / z;   // seen from above it is short: then it stands up for us
            top = unit(unit(to) * clamp(long1 / whole * 2) + V {0, -1, 0} * (1 - clamp(long1 / whole * 2)));
            rows = std::max(long1, whole * .7f);
            stands *= bend.open(s.feet);
        }
        if (bend.flat() && !s.b->thing) rows = std::max(rows, card.tall * eye.fy / z * .7f);          // somebody seen from above looks up, and is not a dot
        if (stands < .02f) { f.seen.push_back(seen); continue; }
        if (!s.b->thing) top = {0, top.y > .3f ? 1.f : -1.f, 0};                // a face is straight or on its head, never at a slant
        const bool leans = top.y > -.8f || stands < .98f;
        if (!leans) top = {0, -1, 0};
        const float true1 = std::max(rows, .5f);
        if (!card.solid) for (auto& q : says) if (q.who == s.b->name) {            // whoever speaks is near enough to be read
            const float in = ease((float) ((t - q.at + .5) / .5)) * ease((float) ((q.at + q.over + .4 - t) / .4));
            if (in > 0) rows = std::max(rows, mix(rows, 6.2f, in));
        }
        const float before = z - .8f - (bend.lines.empty() ? 0 : card.tall * stands * rows / true1);       // a page that leans over them does not cut them off
        Pick pick = fitting(card, rows);
        pick.into = clamp((pick.into - .5f) * 8 + .5f);         // one size or the other: a shot that stops half way would leave a mixture
        // they keep their own colours, day and night: with 16 colours any light on them would make them somebody else
        const bool few = sixteen && card.ega.x >= 0;
        // and things take the light of the hour, in steps
        const Day here = dayAt(s.feet);
        const V hourly = here.shade + here.sunlight * .55f;
        auto shade = [&](V c) {
            if (!s.b->thing) return haze(c * mix(1.f, .86f, d.dark), z, eye.ahead);
            V near2 = hourly;
            for (auto& l : lamps) { const float q = 1 - size(l.at - s.feet) / l.reach; if (q > 0) near2 = near2 + l.colour * (q * .8f); }
            return haze(times(c, {std::min(1.1f, near2.x), std::min(1.1f, near2.y), std::min(1.1f, near2.z)}), z, eye.ahead);
        };
        const V dye = s.b->dye.now(t); const bool dyed = dye.x >= 0; const V hue = dyed ? dye : card.colour;
        const bool one = mode(modeName)->grey && !s.b->thing;                   // with one ink they are its brightest
        const V colour = one ? hex(mode(modeName)->palette.back()) : few && !dyed ? card.ega : shade(hue), dark = one ? hex(mode(modeName)->palette.front()) : colour * (few ? 0 : s.b->thing ? .3f : .12f);
        const int pose = s.b->thing ? kStand : s.sits ? kSit : s.walks ? ((int) std::floor(t * 3.4 + o.second * .5) % 2 ? kOther : kStep) : kStand;
        const bool back = !s.b->thing && turned(*s.b, s.feet, bend.in(eye.at), t);
        const bool blink = std::fmod(live + 1.7 * o.second, 3.9) < .13;
        // Smaller than it should be and with its feet out of the picture, it is held by the face, or it would sink as it comes nearer.
        const float held1 = clamp(.6f * (rows - card.sizes[pick.into < .5f ? pick.a : pick.b].rows), 0, std::max(0.f, y - h));
        const int bottom = (int) std::floor(y - held1 + .5f) - 1, mid = (int) std::floor(x);
        // Drawn larger than they are, to be read, they would look over a ridge that hides them: then nothing is drawn.
        bool gone = false;
        if (!s.b->thing && !leans && rows > true1 * 1.15f) {
            const int tall1 = std::max(1, (int) std::round(true1)), wide1 = tall1 / 2;
            int all = 0, behind = 0;
            for (int r = 0; r < tall1; ++r) for (int q = -wide1; q <= wide1; ++q) {
                const int cx = mid + q, cy = bottom - r;
                if (cx < 0 || cy < 0 || cx >= w || cy >= h) continue;
                ++all; behind += depth[(size_t) cy * w + cx] < before;
            }
            gone = behind > .7f * all;
        }
        // With few colours somebody can stand before a sky of their own colour: then they are drawn in it on the dark.
        bool lost = false;
        if (const auto& palette = mode(modeName)->palette; !palette.empty() && palette.size() <= 16 && !one && !s.b->thing && !lines) {
            const Drawing& g = card.sizes[pick.into < .5f ? pick.a : pick.b];
            const uint32_t own = painter->mark(' ', dark, colour).paper;
            const int left = mid - g.cols / 2, top = bottom - g.rows + 1;
            float all = 0, same = 0;
            for (int cy = top - 1; cy < top + g.head; ++cy) for (int cx = left - 2; cx < left + g.cols + 2; ++cx) {
                if (cx < 0 || cy < 0 || cx >= w || cy >= h || (cy >= top && cx >= left && cx < left + g.cols)) continue;
                const Cell& c = f.cells[(size_t) cy * w + cx];
                ++all;
                same += c.ch == ' ' ? c.paper == own : .5f * ((c.paper == own) + (c.ink == own));
            }
            lost = same > .7f * all;
        }
        for (int which = 0; which < 2; ++which) {
            int left = 0, low = 0;
            const Drawing& plain = card.sizes[which ? pick.b : pick.a];
            const Drawing g = leans ? leaned(plain, pose, top, std::max(stands, .02f), left, low) : plain;
            if (!leans) left = -(g.cols / 2);
            if (which && pick.into <= 0) continue;
            const auto& rowsOf = g.poses[pose];
            int cells = 0, hid = 0;
            for (int r = 0; r < g.rows; ++r) for (int q = 0; q < g.cols; ++q) {
                uint32_t ch = rowsOf[r][q];
                const bool in = g.inside[(size_t) r * g.cols + q];
                const int cx = mid + left + q, cy = bottom + low - g.rows + 1 + r;
                if (s.b->over > 0 && g.rows - r > g.rows * (t - s.b->from) / s.b->over + chance(q, r, 7) - .5) continue;        // drawn from the ground up
                if (in && r < g.head) { ++cells; if (!gone && cx >= 0 && cy >= 0 && cx < w && cy < h) hid += depth[(size_t) cy * w + cx] < before; else ++hid; }
                if (ch == ' ' && !in) continue;
                if (pick.a != pick.b && ((in ? .5f : chance(q - g.cols / 2, g.rows - r, 17)) < pick.into) != (which == 1)) continue;        // a face is whole; legs give way cell by cell
                if (back && (ch == '%' || ch == 0x25D5 || ch == 0x25CB || ch == 0x25AA || ch == 0xFECC || ch == 0xFF61)) ch = ' ';       // a head from behind
                if (ch == '%' && (!card.solid || g.mouths == 1)) {
                    const int beat = (int) std::floor(live * (line && line->sung ? 5 : 9));
                    const float m = chance(beat, (int) o.second, 3);
                    const bool wob = s.b->name == "wob";
                    ch = !line ? (wob ? 0x2500 : 0x25E1) : wob ? (m < .3f ? 0x2500 : m < .65f ? 'v' : 0x25BD) : (m < .3f ? 0x25E1 : m < .6f ? 'o' : 'O');
                }
                if (ch == 0x25D5 && blink) ch = 0x2500;
                if (gone) continue;
                V paper = colour, ink = in ? dark : colour;
                if (lost && in) std::swap(paper, ink);
                if (lines) ink = s.b->thing || dyed ? mix(ink, hue, .5f) : V {1, 1, 1};
                if (lines && in) { ink = s.b->thing || dyed ? mix(colour, hue, .5f) : V {1, 1, 1}; paper = black; }
                else if (card.footPart > 0 && r >= g.rows * (1 - card.footPart)) { paper = shade(card.foot); ink = in ? paper * .3f : paper; }
                if (card.flag && ch == 'W') { static const V kFlag[3] = {{1, .27f, .63f}, {1, .87f, 0}, {.33f, 1, 1}}; paper = kFlag[(q + (int) (live * 6)) % 3]; ink = V {.1f, .1f, .1f}; ch = (q + (int) (live * 5)) % 4 ? 'W' : 'w'; stamp(cx, cy, before, ch, ink, &paper); continue; }
                if (card.glow && (ch == 'o' || ch == 'O')) { if (lines) ink = mix(ink, V {1, .9f, .4f}, dusk); else { paper = mix(paper, V {1, .9f, .5f}, dusk); ink = dusk > .2f ? paper : ink; } }
                if (stamp(cx, cy, before, ch, ink, in ? &paper : nullptr)) drawnOn[(size_t) cy * w + cx] = ch != ' ';
            }
            if ((pick.into < .5f) == (which == 0)) seen = {s.b->name, seen.saying, mid + left + g.cols * .5f, bottom + low - g.rows + 1 + g.head * .5f, g.face, cells ? hid / (float) cells : 0, mid + left + g.cols / 2 - g.face / 2 < 0 || mid + left + g.cols / 2 + g.face / 2 >= w || bottom + low - g.rows + 1 < 0 || bottom + low - g.rows + g.head >= h, s.b->thing};
        }
        for (auto& l : fires) if (l.on == s.b->name && t >= l.from && t < l.to) { const Drawing& g = card.sizes[pick.a]; stamp(mid + g.cols / 2 + 1, bottom - g.rows / 3, z - 1, rows > 5 ? 0x25D8 : 0x25AA, V {1, .95f, .5f}, nullptr); }
        f.seen.push_back(seen);
    }
    for (auto& s : threads) if (t >= s.at) for (auto& l : letters(s, t)) {
        float x, y, z;
        if (!place(l.first, x, y, z)) continue;
        const int big = (int) (s.tall * eye.fy / z / 2.5f + .3f);           // half rows to a dot of the letter
        if (big > 0 && big < 24 && l.second < 128) {
            const Grid g = Pieces::word(std::string(1, (char) l.second), 1, 1);
            const int left = (int) std::floor(x) - g.W * big / 2, top = (int) std::floor(y) - 5 * big / 4, off = std::max(1, big / 2);
            const V ink = mix(s.colour, black, .25f * clamp(z / 200));
            const V dark = ink.x + ink.y + ink.z < .9f ? V{.93f, .93f, .93f} : ink * .25f;                 // dark letters have a light edge instead
            auto dot = [&](int c, int r) { return c >= 0 && r >= 0 && r < 5 * big && c < g.W * big && g.get(c / big - g.W / 2, 4 - r / big, 0); };
            auto kind = [&](int c, int r) { return dot(c, r) ? 1 : dot(c - off, r - off) ? 2 : 0; };             // 2 is its shadow, so it reads on any sky
            for (int r = 0; r <= 5 * big / 2 + off; ++r) for (int c = 0; c < g.W * big + off; ++c) {
                const int u = kind(c, 2 * r), v = kind(c, 2 * r + 1);
                const V &cu = u == 1 ? ink : dark, &cv = v == 1 ? ink : dark;
                if (u && v) stamp(left + c, top + r, z - .3f, u == v ? ' ' : 0x2580, cu, &cv);
                else if (u || v) stamp(left + c, top + r, z - .3f, u ? 0x2580 : 0x2584, u ? cu : cv, nullptr);
            }
        } else stamp((int) std::floor(x), (int) std::floor(y), z - .3f, l.second, mix(s.colour, black, .45f * clamp(z / 90)), lines ? &black : nullptr);
    }
    for (auto& e : eyes) {
        float x, y, z, near1 = 1e9f;
        if (!place(e.at + V {.5f, .5f, .5f}, x, y, z)) continue;
        for (auto& s : shown) near1 = std::min(near1, size(s.feet - e.at));
        const float wide = eye.fx / z;
        const uint32_t ch = near1 < 5 && std::fmod(live + e.line, 3.3) > .13 ? 0x25D5 : 0x2500;
        if (wide > 2.5f) { const int apart = std::max(1, (int) (wide * .28f)); for (int k : {-apart, apart}) stamp((int) x + k, (int) y, z - 1.2f, ch, V {1, 1, .95f}, nullptr); }
    }
    for (auto& s : signs) {
        float x, y, z;
        if (!place(s.at + V {.5f, .5f, .5f}, x, y, z) || eye.fx / z < 2.2f) continue;
        const int n = (int) s.words.size();
        const V board = times(V {.80f, .60f, .36f}, mix(d.shade + d.sunlight * .5f, V {1, 1, 1}, .4f)), ink = board * .2f;
        for (int k = -1; k <= n; ++k) stamp((int) x - n / 2 + k, (int) y, z - 1, k < 0 || k == n ? ' ' : s.words[k], ink, &board);
        for (int k = 1; k < 1 + (int) (eye.fy / z * 2); ++k) stamp((int) x, (int) y + k, z - .5f, 0x2502, board * .7f, nullptr);
    }
    for (auto& b : flocks) for (int k = 0; k < b.many; ++k) {
        const float a = (float) live * (.35f + .1f * chance(k, b.line)) + k * 2.4f, r = b.wide * (.6f + .5f * chance(k, 3));
        float x, y, z;
        if (place(b.at + V {std::cos(a) * r, 1.5f * std::sin(a * 1.7f + k), std::sin(a) * r}, x, y, z))
            stamp((int) x, (int) y, z, std::fmod(live * 2.2 + k * .37, 1) < .5 ? 'v' : '^', mix(V {.1f, .1f, .15f}, V {.9f, .9f, .9f}, d.dark), nullptr);
    }
    for (auto& q : weathers) if (t >= q.from && t < q.to) {
        const float room = 26, in = clamp((float) (t - q.from) / 3) * clamp((float) (q.to - t) / 3);
        const int n = (int) (q.many * in * (q.kind == 'r' ? 700 : 480));
        for (int k = 0; k < n; ++k) {
            V v = q.kind == 'r' ? V {-1.5f, -17, 0} : q.kind == 'k' ? V {.3f, 1.4f, .2f} : V {.8f, q.kind == 'p' ? -1.1f : -2.2f, .3f};
            V p = V {chance(k, 1), chance(k, 2), chance(k, 3)} * room + v * (float) live;
            if (q.kind != 'r') p = p + V {std::sin((float) live * .9f + k), 0, std::cos((float) live * .7f + k)} * .5f;
            auto wrap = [&](float a, float about) { a -= about - room / 2; return about - room / 2 + a - std::floor(a / room) * room; };
            const V mid = eye.at + eye.ahead * (room * .42f);
            p = {wrap(p.x, mid.x), wrap(p.y, mid.y), wrap(p.z, mid.z)};
            float x, y, z;
            if (!eye.place(p, x, y, z) || z < 1 || (x >= 0 && y >= 0 && x < w && y < h && drawnOn[(size_t) y * w + (size_t) x])) continue;
            static const char* const kDots = "*+.";
            if (q.kind == 'r') { const V c = mix(V {.6f, .75f, .95f}, d.shade, .3f); stamp((int) x, (int) y, z, z < 9 ? 0x2502 : '\'', c, nullptr); }
            else if (q.kind == 'k') stamp((int) x, (int) y, z, z < 8 ? '*' : 0x00B7, V {1, .75f, .25f}, nullptr);
            else stamp((int) x, (int) y, z, q.kind == 'p' ? (z < 9 ? '%' : ',') : kDots[z < 6 ? 0 : z < 12 ? 1 : 2], q.kind == 'p' ? V {1, .65f, .78f} : V {1, 1, 1}, nullptr);
        }
    }

    // The words, typed as they are said.
    if (captions) {
        std::vector<const Say*> on;
        if (answer) on.push_back(answer);
        else for (auto& s : says) if (t >= s.at && t < s.at + s.over + .5 && !(now1 && now1->held)) on.push_back(&s);
        struct Row { std::vector<uint32_t> text; size_t typed; const Say* say; };
        std::vector<Row> rows;
        for (auto* s : on) {
            const std::vector<uint32_t> all = glyphs(s->words);
            const size_t shown1 = (size_t) (all.size() * clamp((float) (((s == answer ? live - now1->since : t - s->at)) / (s->over * .8))) + .999f), most = (size_t) std::max(12, w - 14);
            const size_t wide = all.size() <= most ? most : std::min(most, all.size() / ((all.size() + most - 1) / most) + 6);      // rows about as long as each other
            size_t from = 0;
            while (from < all.size()) {
                size_t to = std::min(all.size(), from + wide);
                if (to < all.size()) { size_t cut = to; while (cut > from && all[cut] != ' ') --cut; if (cut > from) to = cut; }
                rows.push_back({{all.begin() + from, all.begin() + to}, shown1 > from ? shown1 - from : 0, s});
                from = to + (to < all.size() && all[to] == ' ');
            }
        }
        const auto up = [&](const Row& r) { return captions == 2 || (captions == 3 && high(*r.say, w, h)); };
        std::stable_partition(rows.begin(), rows.end(), up);
        const int above = (int) std::count_if(rows.begin(), rows.end(), up), low = h - 3 - (int) rows.size();
        for (size_t r = 0; r < rows.size(); ++r) {
            const int first = (int) r < above ? 2 : low;
            const Being* b = who(rows[r].say->who);
            const auto voice = voices.find(rows[r].say->who);
            const V colour = voice != voices.end() ? voice->second : !b ? V {1, 1, 1} : sixteen && b->card->ega.x >= 0 ? b->card->ega : b->card->colour, black {};
            const int n = (int) rows[r].text.size(), x0 = (w - n) / 2, y = first + (int) r;
            if (y < 0 || y >= h || !rows[r].typed) continue;
            for (int k = -1; k <= n; ++k) if (x0 + k >= 0 && x0 + k < w)
                f.cells[(size_t) y * w + x0 + k] = k < 0 || k == n || (size_t) k >= rows[r].typed ? Cell {' ', painter->nearest(black), painter->nearest(black)} : painter->mark(rows[r].text[k], colour, black);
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
    if (modeName == "vga") atMost(f.cells, kVga);
    return f;
}

double Place::meets(double from, double to) const { for (auto& u : meetings) if (u.at >= from && u.at < to) return u.at; return -1; }
bool Place::met(double at, const Frame& f) const {
    for (auto& u : meetings) if (u.at == at) for (auto& s : f.seen) if (s.name == u.who && !s.out && s.hidden < .7f) return true;
    return false;
}
double Place::takes(double t) const { double at = -1; for (auto& s : shots) if (s.take && s.at <= t) at = s.at; return at; }
std::vector<Heard> Place::heard(double from, double to) const {
    std::vector<Heard> out;
    for (auto& n : notes) if (n.at >= from && n.at < to) out.push_back(n);
    for (auto& s : says) if (s.at >= from && s.at < to) out.push_back({s.at, s.over, .6, s.words, "", s.who});
    return out;
}
Heard Place::answered(int looks) const {
    if (answers.empty() || looks < 1) return {};
    const Say& s = answers[(size_t) (looks - 1) % answers.size()];
    return {0, s.over, .6, s.words, "", s.who};
}

int Place::standing(float around, float up) const {
    auto way = [](float a, float u) { return V {std::sin(a * kTurn) * std::cos(u * kTurn), std::sin(u * kTurn), std::cos(a * kTurn) * std::cos(u * kTurn)}; };
    int best = -1;
    float least = 1e9f;
    for (size_t i = 0; i < views.size(); ++i) {
        const float off = std::acos(clamp(dot(way(views[i].around, views[i].up), way(around, up)), -1, 1)) / kTurn;
        if (off <= views[i].within && off < least - 1e-3f) { best = (int) i; least = off; }
    }
    return best;
}
int Place::lineAt(int view, int visit) const {
    std::vector<int> same;
    for (size_t i = 0; i < views.size(); ++i) if (views[i].around == views[view].around && views[i].up == views[view].up) same.push_back((int) i);
    return same[(size_t) std::max(0, visit - 1) % same.size()];
}
int Place::viewsToFind() const {
    int n = 0;
    for (size_t i = 0; i < views.size(); ++i) n += lineAt((int) i, 1) == (int) i;
    return n;
}

std::string Place::lines() const {
    std::string o;
    for (auto& s : says) { char n[64]; std::snprintf(n, sizeof n, "%.2f %.2f ", s.at, s.over); o += n + s.who + (s.sung ? " sing " : " say ") + s.words + "\n"; }
    return o;
}

bool Place::covers(const Say& s, const Seen& on, bool top, int w, int h) {
    if (on.thing || on.out || on.face < 1) return false;
    const int n = (int) glyphs(s.words).size(), wide = std::max(12, w - 14), rows = (n + wide - 1) / wide;
    const float a = top ? 2.f : h - 3.f - rows, tall = std::max(.5f, on.face * .3f);
    return on.y + tall > a && on.y - tall < a + rows && std::abs(on.x - w * .5f) < std::min(n, wide) * .5f + 1 + on.face * .5f;
}

bool Place::high(const Say& s, int w, int h) {
    const auto key = std::make_tuple(s.at, s.who, w, h);
    if (const auto known = ups.find(key); known != ups.end()) return known->second;
    const int held = captions;
    const double when = nowAt;
    captions = 0;
    bool foot = false, top = false;
    for (double u : {.1, .5, .9}) for (auto& on : frame(s.at + s.over * u, w, h).seen) { foot |= covers(s, on, false, w, h); top |= covers(s, on, true, w, h); }
    captions = held;
    groundAt(when);
    return ups[key] = foot && !top;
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
    std::map<int, std::string> on;              // whose face the words of a line lie on
    V was {};
    double before = -1;
    int behind = 0;
    for (double t : when) {
        const Frame f = frame(t, w, h);
        if (held == 1 || held == 2) for (auto& s : says) if (t > s.at && t < s.at + s.over) for (auto& q : f.seen) if (covers(s, q, held == 2, w, h)) on.emplace(s.line, q.name);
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
            for (int y = floorAt(p.x, p.z); y > 0 && !ground; --y) ground = y == plain || now.get(x, y - 1, z) != 0;
            size_t k = 0;
            while (k + 1 < b.steps.size() && b.steps[k + 1].at <= t) ++k;
            if (b.steps[k].kind != 2 && b.steps[k].to.y < 0 && !ground && !lost.count(b.name)) lost[b.name] = t;
            else if (p.y + 1 < sea.now(t) && !wet.count(b.name)) wet[b.name] = t;
        }
        if (!shots.empty() && !shots[shot].from.empty()) if (const Being* b = who(shots[shot].from)) ++looks[b->line];         // whose eyes these are
        const Eye e = camera(t, w, h);
        const V flat = bendAt(t).in(e.at);
        if (now.get((int) std::floor(flat.x), (int) std::floor(flat.y), (int) std::floor(flat.z)))
            if (out.empty() || out.back().what.find("camera is in the ground") == std::string::npos) out.push_back({0, "the camera is in the ground at " + secs(t) + " (it was lifted out)"});
        bool cut = false;
        for (size_t i = 0; i < shots.size(); ++i) {
            const Shot& s = shots[i];
            cut |= s.cut && s.at > before && s.at <= t;
            cut |= s.take && i && t > shots[i - 1].at && t <= s.at;           // a head is led there from wherever it is looking
        }
        if (before >= 0 && !cut && size(e.ahead - was) / (t - before) > 1.2f) out.push_back({0, "the camera turns very fast at " + secs(t)});
        was = e.ahead; before = t;
    }
    captions = held;
    for (auto& u : unseens) if (u.first) { out.push_back({u.line, u.who + " is in view from " + secs(u.first) + " to " + secs(u.last)}); u.first = u.last = 0; }
    for (auto& s : says) {
        const std::string words = s.who + "'s \"" + s.words.substr(0, 24) + "\" at " + secs(s.at);
        if (on.count(s.line)) out.push_back({s.line, words + ": the words lie on " + on[s.line] + "'s face (captions clear)"});
        if (away[s.line]) out.push_back({s.line, words + ": the face is not in the picture"});
        if (hidden[s.line]) out.push_back({s.line, words + ": something stands in front of the face"});
        if (unread[s.line]) out.push_back({s.line, words + ": the face is less than 7 cells wide"});
        if (glyphs(s.words).size() / s.over > 22) out.push_back({s.line, words + ": too fast to read"});
        for (auto& q : says) if (&q > &s && q.who == s.who && q.at < s.at + s.over && s.at < q.at + q.over) out.push_back({q.line, q.who + " says two things at once at " + secs(q.at)});
    }
    std::vector<const Card*> told1;
    for (auto& b : beings) if (!b.card->solid && std::find(told1.begin(), told1.end(), b.card) == told1.end()) {
        told1.push_back(b.card);
        for (auto& g : b.card->sizes) {
            if (g.mouths > 1) { out.push_back({b.line, "card " + b.card->name + " has " + std::to_string(g.mouths) + " mouths in its size of " + std::to_string(g.rows) + " rows: % is where the mouth goes, so draw the rest with another sign"}); break; }
        }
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
