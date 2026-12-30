// The maps of a desk app (docs/desk-apps.md): a place seen from above, a letter a cell. `tile` lines say what each letter
// looks like and does; @ is the player. Also the colours an app can name.
#include "desk_app.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <queue>
#include <random>
#include <sstream>

#include "core/words.h"
#include "desk_clock.h"

namespace deskapp {
namespace {

const char* const kNames[16] = {"black", "blue", "green", "cyan", "red", "magenta", "brown", "grey",
                                "darkgrey", "brightblue", "brightgreen", "brightcyan", "brightred", "brightmagenta", "yellow", "white"};

int colour(const std::vector<std::string>& w, size_t& i) {    // one colour, one or two words of it
    if (i >= w.size()) return -1;
    std::string a = core::lower(w[i]);
    int add = 0;
    if ((a == "bright" || a == "light" || a == "dark") && i + 1 < w.size()) {
        const bool dark = a == "dark";
        a = core::lower(w[++i]);
        if (a == "gray" || a == "grey") { ++i; return dark ? 8 : 7; }
        add = dark ? 0 : 8;
    }
    for (const char* p : {"bright", "light"}) if (!add && a.size() > 6 && a.rfind(p, 0) == 0) { a = a.substr(std::string(p).size()); add = 8; if (a == "grey" || a == "gray") { ++i; return 7; } }
    if (a == "gray") a = "grey";
    if (a == "darkgray") a = "darkgrey";
    if (a == "phosphor") a = "green";
    if (a == "pink") { a = "magenta"; add = 8; }
    if (a == "purple") a = "magenta";
    if (a == "orange" || a == "amber") a = "brown";
    for (int c = 0; c < 16; ++c) if (a == kNames[c]) { ++i; return c < 7 ? c + add : c; }
    return -1;
}
bool dark(int c) { return c == 0 || c == 1 || c == 4 || c == 5 || c == 6 || c == 8 || c == 2; }

std::vector<std::string> words(const std::string& s) {
    std::vector<std::string> out;
    std::istringstream in(s);
    for (std::string w; in >> w;) out.push_back(w);
    return out;
}
int pick(int n) {
    if (reading) return 0;
    static ww::Dice r;
    return (int)(r()() % (unsigned)std::max(1, n));
}
std::vector<std::string> letters(const std::string& s) {      // UTF-8 letters
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size();) {
        size_t n = 1;
        while (i + n < s.size() && ((unsigned char)s[i + n] & 0xC0) == 0x80) ++n;
        out.push_back(s.substr(i, n));
        i += n;
    }
    return out;
}

}  // namespace

// Parted by commas; or by blanks, where a sum such as  y(sky) - 1  stays whole.
std::vector<std::string> argsOf(const std::string& s) {
    std::vector<std::string> out;
    int deep = 0;
    bool quoted = false, open = false, commas = false, after = false;
    for (char c : s) { if (c == '"') quoted = !quoted; if (!quoted && c == '(') ++deep; if (!quoted && c == ')') --deep; if (!quoted && !deep && c == ',') commas = true; }
    quoted = false;
    deep = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '"') quoted = !quoted;
        if (!quoted && c == '(') ++deep;
        if (!quoted && c == ')') --deep;
        if (!quoted && deep <= 0 && (c == ',' || (c == ' ' && !commas))) { open = open && commas && c != ','; continue; }
        const bool sum = !quoted && deep <= 0 && !commas && i + 1 < s.size() && s[i + 1] == ' ' && std::string("+-*/%").find(c) != std::string::npos;
        if (!out.empty() && (sum || after)) { out.back() += std::string(" ") + c; open = true; after = sum; continue; }
        if (!open) { out.emplace_back(); open = true; }
        out.back() += c;
    }
    return out;
}

bool inkOf(const std::string& text, Ink& out) {
    const auto w = words(text);
    size_t i = 0;
    out = Ink();
    if (w.empty()) return true;
    if (w[0] != "on") { if ((out.ink = colour(w, i)) < 0) return false; }
    if (i < w.size()) {
        if (w[i] != "on") return false;
        ++i;
        if ((out.paper = colour(w, i)) < 0) return false;
    }
    return i == w.size();
}

namespace {
// Two colours of nearly one brightness look well as grounds and cannot be read as words: there the letters are lighter
// or darker, and the colours stay as the bars and buttons.
void clear(Scheme& s) {
    static const double of[] = {0, .018, .29, .31, .072, .09, .15, .40, .09, .12, .75, .80, .26, .34, .93, 1};
    for (Ink* i : {&s.page, &s.lit, &s.dim, &s.bar, &s.button, &s.field, &s.pick, &s.pop}) {
        const double x = of[i->ink & 15] + .05, y = of[i->paper & 15] + .05;
        if (std::max(x, y) / std::min(x, y) < 1.7) i->ink = y > .3 ? 0 : i == &s.dim ? 7 : 14;
    }
}
}  // namespace

bool schemeOf(const std::string& text, Scheme& s) {
    // page, lit, dim, bar, button, field, pick (the chosen line), pop (a box over the rest)
    static const std::map<std::string, Scheme> named = {
        {"green",    {{0, 2}, {15, 2}, {10, 2}, {15, 4}, {0, 14}, {14, 0}, {15, 1}, {15, 1}}},
        {"cyan",     {{0, 3}, {15, 3}, {11, 3}, {15, 4}, {15, 1}, {14, 1}, {14, 4}, {15, 4}}},
        {"magenta",  {{15, 5}, {14, 5}, {13, 5}, {0, 11}, {0, 10}, {0, 14}, {0, 11}, {0, 11}}},
        {"red",      {{14, 4}, {15, 4}, {12, 4}, {0, 6}, {0, 7}, {15, 0}, {4, 14}, {14, 0}}},
        {"yellow",   {{1, 14}, {4, 14}, {6, 14}, {15, 1}, {15, 2}, {15, 0}, {14, 1}, {15, 2}}},
        {"brown",    {{14, 6}, {15, 6}, {0, 6}, {14, 2}, {0, 3}, {11, 0}, {6, 14}, {15, 2}}},
        {"blue",     {{7, 1}, {15, 1}, {9, 1}, {0, 7}, {0, 2}, {14, 3}, {0, 3}, {0, 7}}},
        {"blues",    {{11, 1}, {15, 1}, {9, 1}, {1, 11}, {15, 9}, {11, 0}, {1, 11}, {15, 9}}},
        {"grey",     {{0, 7}, {4, 7}, {8, 7}, {15, 4}, {0, 2}, {15, 1}, {15, 1}, {15, 1}}},
        {"phosphor", {{2, 0}, {10, 0}, {8, 0}, {0, 2}, {0, 2}, {10, 8}, {0, 10}, {0, 2}}},
        {"amber",    {{6, 0}, {14, 0}, {8, 0}, {0, 6}, {0, 6}, {14, 8}, {0, 14}, {0, 6}}},
        {"night",    {{7, 0}, {15, 0}, {8, 0}, {15, 5}, {0, 11}, {14, 8}, {0, 11}, {15, 5}}},
    };
    const auto w = words(core::lower(text));
    if (w.size() == 1) { const auto n = named.find(w[0] == "gray" ? "grey" : w[0]); if (n != named.end()) { s = n->second; return true; } }
    if (w.size() > 1 && named.count(w[0]) && named.count(w[1])) { s = named.at(w[0]); return true; }      // two of them: the first
    Ink p;
    if (!inkOf(text, p) || p.ink < 0 || p.paper < 0) return false;
    const bool d = dark(p.paper);
    const int lit = p.ink == 15 ? 14 : d ? 15 : p.paper == 7 || p.paper == 14 || p.paper == 15 ? 4 : 15;
    const int faint = p.paper == 0 ? 8 : p.paper < 7 ? p.paper + 8 : d ? 7 : 8;
    s = {p, {lit, p.paper}, {faint == p.ink ? 0 : faint, p.paper}, {p.paper, p.ink}, {p.paper, p.ink}, {p.paper == 0 ? 15 : p.ink == 0 ? 15 : p.ink, p.paper == 0 ? 8 : 0}, {p.paper, lit}, {p.paper, p.ink}, true};
    clear(s);
    return true;
}

// ---------------------------------------------------------------- what a map says

const Tile& App::tile(const std::string& t) const {
    static const Tile plain;
    static const Tile wall = [] { Tile w; w.solid = true; w.glyph = "\xE2\x96\x88"; return w; }();
    static const Tile player = [] { Tile p; p.glyph = "\xE2\x98\xBB"; p.colour = {15, -1}; return p; }();
    const auto i = tiles.find(t);
    return i != tiles.end() ? i->second : t == "#" ? wall : t == "@" ? player : plain;
}

// What something that moves stands on: what most of the cells beside it are.
std::string App::floorAt(const Map& m, int x, int y) const {
    std::map<std::string, int> near;
    std::string best = m.floor;
    int most = 0;
    for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
        if ((!dx && !dy) || !m.in(x + dx, y + dy)) continue;
        const std::string& c = m.at(x + dx, y + dy);
        const Tile& t = tile(c);
        if (c == "@" || t.solid || t.take || t.push || t.way != Tile::Still || !t.act.empty()) continue;
        const int n = near[c] += dx && dy ? 1 : 3;
        if (n > most) { most = n; best = c; }
    }
    return best;
}

std::string App::parseMap(const std::string& name, const std::vector<std::string>& rows, int line) {
    Map& m = maps[name];
    std::vector<std::vector<std::string>> all;
    for (const auto& r : rows) { all.push_back(letters(r)); m.w = std::max(m.w, (int)all.back().size()); }
    m.h = (int)all.size();
    if (!m.w || m.w > 120 || m.h > 48) return "line " + std::to_string(line) + ": a map is 1 to 120 letters wide and 1 to 48 rows";
    int dots = 0, blanks = 0;
    for (const auto& r : all) for (const auto& c : r) { dots += c == "."; blanks += c == " "; }
    m.floor = dots > blanks ? "." : " ";
    for (auto& r : all) { r.resize((size_t)m.w, " "); for (auto& c : r) m.base.push_back(c); }
    return "";
}

// ---------------------------------------------------------------- walking

void App::touch(const std::string& name, int i, const std::string& who) {
    Map& m = maps[name];
    const Tile t = tile(m.things[(size_t)i].tile);
    if (at - m.things[(size_t)i].spoke < 1 && m.things[(size_t)i].spoke > 0) return;     // it says so once, not at every step
    m.things[(size_t)i].spoke = std::max(at, 0.001);
    values["by"] = Value(who);
    meant(name, t.take ? "" : m.things[(size_t)i].tile, m.things[(size_t)i].x, m.things[(size_t)i].y);
    if (t.take) m.things.erase(m.things.begin() + i);
    if (!t.act.empty()) act(t.act); else settle();
}

bool App::walk(const std::string& name, int dx, int dy) {
    const auto here = [&] { const Map& m = maps[name]; const int i = m.thing("@"); return i < 0 ? std::pair<int, int>(-1, -1) : std::make_pair(m.things[(size_t)i].x, m.things[(size_t)i].y); };
    bool did = false;
    for (int i = 0; i < 120; ++i) {
        const auto was = here();
        did = step(name, dx, dy);
        const auto now = here();
        if (now.first != was.first + dx || now.second != was.second + dy || !tile(maps[name].at(now.first, now.second)).slide) break;
    }
    return did;
}

bool App::step(const std::string& name, int dx, int dy) {
    Map& m = maps[name];
    const int me = m.thing("@");
    if (me < 0) return false;
    if (dy && tile("@").sideways) return true;
    const int x = m.things[(size_t)me].x + dx, y = m.things[(size_t)me].y + dy;
    if (!m.in(x, y)) return true;
    const auto go = [&] { m.things[(size_t)me].x = x; m.things[(size_t)me].y = y; };
    for (size_t i = 0; i < m.things.size(); ++i) {
        const Thing& t = m.things[i];
        if ((int)i == me || t.x != x || t.y != y) continue;
        const Tile& k = tile(t.tile);
        if (k.course != Tile::Fly && k.way >= Tile::Left && k.act.empty() && !k.take && !k.push && !k.solid) continue;      // water that rolls by
        if (k.push) {
            const int nx = x + dx, ny = y + dy;
            if (!m.in(nx, ny) || tile(m.at(nx, ny)).solid) return true;
            for (const auto& o : m.things) if (o.x == nx && o.y == ny) return true;
            m.things[i].x = nx; m.things[i].y = ny;
            go();
            const std::string a = k.act;
            meant(name, m.things[i].tile, nx, ny);
            if (!a.empty()) act(a); else settle();
            return true;
        }
        m.things[i].spoke = 0;                                // bumped into on purpose, so it always answers
        touch(name, (int)i, "@");
        return true;
    }
    const Tile k = tile(m.at(x, y));
    values["by"] = Value(std::string("@"));
    meant(name, "", x, y);
    if (!k.solid) {
        if (k.take) m.at(x, y) = floorAt(m, x, y);
        go();
    }
    if (!k.act.empty()) act(k.act); else settle();
    return true;
}

// Something that rolls comes in again at the other side; something that paces turns round.
bool App::roll(const std::string& name, size_t i) {
    Map& m = maps[name];
    Thing& t = m.things[i];
    const Tile& k = tile(t.tile);
    const int dx = (k.way == Tile::Left ? -1 : k.way == Tile::Right ? 1 : 0) * t.turn, dy = (k.way == Tile::Up ? -1 : k.way == Tile::Down ? 1 : 0) * t.turn;
    const auto shut = [&](int x, int y) { return !m.in(x, y) || tile(m.at(x, y)).solid; };
    const auto held = [&](int x, int y) { for (const auto& o : m.things) if (o.x == x && o.y == y && o.tile != "@") return true; return false; };
    int x = t.x + dx, y = t.y + dy;
    if (k.course == Tile::Pace) {
        if (shut(x, y) || held(x, y)) { t.turn = -t.turn; return true; }
    } else if (shut(x, y)) {
        while (!shut(x - dx, y - dy)) { x -= dx; y -= dy; }
    }
    if (held(x, y)) return true;
    const int me = m.thing("@");
    const bool met = me >= 0 && m.things[(size_t)me].x == x && m.things[(size_t)me].y == y;
    t.x = x;
    t.y = y;
    if (!met) return true;
    t.spoke = 0;
    touch(name, (int)i, std::string(t.tile));
    return false;                                             // what it did may have changed the map
}

// Something that flies comes to a cell: what is there answers, `by` is the flyer's letter. True when it stops there.
bool App::fly(const std::string& name, size_t i, double now) {
    Map& m = maps[name];
    const Tile& k = tile(m.things[i].tile);
    const std::string me = m.things[i].tile;
    const int x = m.things[i].x + (k.way == Tile::Left ? -1 : k.way == Tile::Right ? 1 : 0), y = m.things[i].y + (k.way == Tile::Up ? -1 : k.way == Tile::Down ? 1 : 0);
    m.things[i].next = now + k.seconds;
    if (k.course != Tile::Fly) return roll(name, i);
    const auto gone = [&] { m.things.erase(m.things.begin() + (long)i); return false; };
    if (!m.in(x, y)) return gone();
    for (size_t n = 0; n < m.things.size(); ++n) {
        if (n == i || m.things[n].x != x || m.things[n].y != y) continue;
        if (m.things[n].tile == me) return true;              // behind another of its kind: it waits
        const bool player = m.things[n].tile == "@";
        const Tile hit = player ? k : tile(m.things[n].tile);
        if (hit.take && !player) { m.things.erase(m.things.begin() + (long)n); if (n < i) --i; }
        const std::string own = player ? tile("@").act : "";
        meant(name, hit.take && !player ? "" : player ? me : m.things[n].tile, x, y);
        gone();
        values["by"] = Value(player ? std::string("@") : me);
        if (!hit.act.empty()) act(hit.act); else settle();
        if (!own.empty()) { values["by"] = Value(me); act(own); }      // the player answers too: a bucket and a drop
        return false;
    }
    const Tile hit = tile(m.at(x, y));
    if (hit.solid || hit.take) {
        if (hit.take) m.at(x, y) = floorAt(m, x, y);
        meant(name, "", x, y);
        gone();
        values["by"] = Value(me);
        if (!hit.act.empty()) act(hit.act); else settle();
        return false;
    }
    m.things[i].x = x;
    m.things[i].y = y;
    return true;
}

// How many steps each cell is from the player, round the walls; -1 where nobody can come from.
static std::vector<int> stepsFrom(const Map& m, int x, int y, const std::function<bool(int, int)>& shut) {
    std::vector<int> far((size_t)(m.w * m.h), -1), next{y * m.w + x};
    far[(size_t)next[0]] = 0;
    for (size_t k = 0; k < next.size(); ++k) {
        const int cx = next[k] % m.w, cy = next[k] / m.w;
        for (int d = 0; d < 4; ++d) {
            const int nx = cx + (d == 0) - (d == 1), ny = cy + (d == 2) - (d == 3);
            if (!m.in(nx, ny) || far[(size_t)(ny * m.w + nx)] >= 0 || shut(nx, ny)) continue;
            far[(size_t)(ny * m.w + nx)] = far[(size_t)next[k]] + 1;
            next.push_back(ny * m.w + nx);
        }
    }
    return far;
}

// How hard it is to come from each cell to the nearest one with that letter, slantwise too; -1 where there is no way. A
// letter is twice as tall as it is wide, so a step up or down is as long as two along.
static const struct { int x, y; double far; } kSteps[8] = {{1, 0, 1}, {-1, 0, 1}, {0, 1, 2}, {0, -1, 2}, {1, 1, 2.24}, {-1, 1, 2.24}, {1, -1, 2.24}, {-1, -1, 2.24}};
std::vector<double> App::wayTo(const Map& m, const std::string& goal) const {
    std::vector<double> far((size_t)(m.w * m.h), -1), hard(far.size());
    using At = std::pair<double, int>;
    std::priority_queue<At, std::vector<At>, std::greater<At>> next;
    for (int i = 0; i < m.w * m.h; ++i) {
        const Tile& t = tile(m.base[(size_t)i]);
        hard[(size_t)i] = t.solid ? -1 : t.slow;
        if (m.base[(size_t)i] == goal) { hard[(size_t)i] = 1; next.push({0, i}); }
    }
    for (const Thing& t : m.things) if (t.tile == goal) next.push({0, t.y * m.w + t.x});
    while (!next.empty()) {
        const At a = next.top();
        next.pop();
        const int x = a.second % m.w, y = a.second / m.w;
        if (far[(size_t)a.second] >= 0) continue;
        far[(size_t)a.second] = a.first;
        for (const auto& s : kSteps) {
            if (!m.in(x + s.x, y + s.y)) continue;
            const int i = (y + s.y) * m.w + x + s.x;
            if (far[(size_t)i] >= 0 || hard[(size_t)i] < 0) continue;
            if (s.x && s.y && (hard[(size_t)(y * m.w + x + s.x)] < 0 || hard[(size_t)((y + s.y) * m.w + x)] < 0)) continue;     // not through the corner of a wall
            next.push({a.first + s.far * (hard[(size_t)i] + hard[(size_t)a.second]) / 2, i});
        }
    }
    return far;
}

// One step of something that seeks. The ground it comes to, or the goal, does its ACTIONS.
bool App::seek(const std::string& name, size_t i, const std::vector<double>& far, double now) {
    Map& m = maps[name];
    Thing& t = m.things[i];
    const Tile& k = tile(t.tile);
    int to = -1;
    double best = 1e18;
    for (int d = 0; d < 8; ++d) {
        const int x = t.x + kSteps[d].x, y = t.y + kSteps[d].y;
        if (!m.in(x, y) || far[(size_t)(y * m.w + x)] < 0) continue;
        if (kSteps[d].x && kSteps[d].y && (tile(m.at(x, t.y)).solid || tile(m.at(t.x, y)).solid)) continue;
        const Tile& g = tile(m.at(x, y));
        const bool there = far[(size_t)(y * m.w + x)] == 0;
        bool held = false;
        if (!there) for (const auto& o : m.things) held = held || (o.x == x && o.y == y);
        if (held) continue;                                   // somebody is in the way: round them
        const double f = far[(size_t)(y * m.w + x)] + kSteps[d].far * (there ? 1 : g.slow) + pick(100) * .008;     // nobody walks quite straight
        if (f < best) { best = f; to = d; }
    }
    if (to < 0) return false;
    const int x = t.x + kSteps[to].x, y = t.y + kSteps[to].y;
    t.next = now + k.seconds * kSteps[to].far;
    const bool there = far[(size_t)(y * m.w + x)] == 0;
    const int other = [&] { for (size_t n = 0; n < m.things.size(); ++n) if (n != i && m.things[n].x == x && m.things[n].y == y) return (int)n; return -1; }();
    const Tile hit = tile(other >= 0 ? m.things[(size_t)other].tile : m.at(x, y));
    if (!(there && (hit.solid || other >= 0))) { t.x = x; t.y = y; }
    if (!there && !hit.any) return true;
    const std::string who = t.tile;
    values["by"] = Value(who);
    meant(name, who, t.x, t.y);
    if (!hit.act.empty()) act(hit.act);
    return true;
}

bool App::creep(double now) {
    bool any = false;
    for (size_t n = 0; n < items.size(); ++n) {               // only in a map that is to be seen
        if (items[n].kind != Item::Place || !shown((int)n)) continue;
        const std::string name = items[n].name;
        Map& m = maps[name];
        std::map<std::string, std::vector<double>> ways;      // to each goal, worked out once for all who go there
        for (size_t i = 0; i < m.things.size(); ++i) {
            const Tile& k = tile(m.things[i].tile);
            if (k.way == Tile::Still || now < m.things[i].next) continue;
            const bool first = m.things[i].next == 0;
            m.things[i].next = now + k.seconds;
            if (first) continue;
            if (k.way == Tile::Seek) {
                auto way = ways.find(k.goal);
                if (way == ways.end()) way = ways.emplace(k.goal, wayTo(m, k.goal)).first;
                if (way->second.size() == m.base.size() && seek(name, i, way->second, now)) any = true;
                continue;
            }
            if (k.way >= Tile::Left) { any = true; if (!fly(name, i, now)) break; continue; }
            const int me = m.thing("@");
            int dx = 0, dy = 0;
            if (k.way != Tile::Wander && me >= 0) {
                const auto far = stepsFrom(m, m.things[(size_t)me].x, m.things[(size_t)me].y, [&](int x, int y) { return tile(m.at(x, y)).solid; });
                int best = k.way == Tile::Flee ? -1 : 1 << 30;
                const int from = pick(4);
                for (int n = 0; n < 4; ++n) {
                    const int d = (n + from) % 4, ex = (d == 0) - (d == 1), ey = (d == 2) - (d == 3), x = m.things[i].x + ex, y = m.things[i].y + ey;
                    if (!m.in(x, y) || far[(size_t)(y * m.w + x)] < 0) continue;
                    const int f = far[(size_t)(y * m.w + x)];
                    if (k.way == Tile::Flee ? f > best : f < best) { best = f; dx = ex; dy = ey; }
                }
            }
            if ((!dx && !dy) || pick(6) == 0) { dx = dy = 0; const int d = pick(4); (d < 2 ? dx : dy) = d % 2 ? 1 : -1; }
            const int x = m.things[i].x + dx, y = m.things[i].y + dy;
            if (!m.in(x, y) || tile(m.at(x, y)).solid) continue;
            if (me >= 0 && m.things[(size_t)me].x == x && m.things[(size_t)me].y == y) { touch(name, (int)i, std::string(m.things[i].tile)); any = true; break; }
            bool free = true;
            for (const auto& o : m.things) free = free && !(o.x == x && o.y == y);
            if (!free) continue;
            m.things[i].x = x; m.things[i].y = y;
            any = true;
            const Tile under = tile(m.at(x, y));
            if (!under.any) continue;                         // it came to a place that minds who comes
            const std::string who = m.things[i].tile;
            values["by"] = Value(who);
            meant(name, who, x, y);
            if (!under.act.empty()) act(under.act);
            break;
        }
    }
    if (any) settle();
    return any;
}

// make MAP "b" X Y     one more b there       reset MAP     as it was written
// swap MAP "D" "."     every D of the map becomes a .
// place MAP "C" X Y    the C goes there; the first cell is 1 1
std::string App::mapAct(const std::string& what, const std::string& rest, bool* handled) {
    if (what == "become") {                                   // the one that came, or the cell itself
        *handled = true;
        std::string err;
        const std::string to = eval(rest, &err).text();
        if (!err.empty() || to.empty()) return err.empty() ? "become \"P\", in the ACTIONS of a tile" : err;
        if (!maps.count(about_.map)) return "";
        Map& m = maps[about_.map];
        const Tile& k = tile(to);
        const bool moves = k.push || k.way != Tile::Still;
        for (size_t i = 0; i < m.things.size(); ++i) {
            if (m.things[i].tile != about_.tile || m.things[i].x != about_.x || m.things[i].y != about_.y) continue;
            if (moves) m.things[i].tile = to; else { m.at(about_.x, about_.y) = to; m.things.erase(m.things.begin() + (long)i); }
            return "";
        }
        if (!about_.tile.empty() || !m.in(about_.x, about_.y)) return "";      // it is gone
        if (moves) { m.at(about_.x, about_.y) = floorAt(m, about_.x, about_.y); m.things.push_back({to, about_.x, about_.y, 0, 0, 1}); } else m.at(about_.x, about_.y) = to;
        return "";
    }
    if (what == "leave") {                                    // the ground under whoever came
        *handled = true;
        std::string err;
        const std::string to = eval(rest, &err).text();
        if (!err.empty() || to.empty()) return err.empty() ? "leave \",\", in the ACTIONS of a tile" : err;
        const auto it = maps.find(about_.map);
        if (it != maps.end() && it->second.in(about_.x, about_.y)) it->second.at(about_.x, about_.y) = to;
        return "";
    }
    *handled = what == "swap" || what == "place" || what == "make" || what == "reset";
    if (!*handled) return "";
    std::istringstream in(rest);
    std::string name;
    in >> name;
    if (!maps.count(name)) return "there is no map " + name;
    Map& m = maps[name];
    if (what == "reset") { m = firstMaps.at(name); return ""; }
    std::string tail;
    std::getline(in, tail);
    const std::vector<std::string> args = argsOf(tail);
    std::vector<Value> v;
    for (const auto& a : args) { std::string err; v.push_back(eval(a, &err)); if (!err.empty()) return err; }
    if (what == "swap") {
        if (v.size() != 2 && v.size() != 3) return "swap MAP \"D\" \".\", and a number at the end for that many of them";
        const std::string from = v[0].text(), to = v[1].text().empty() ? m.floor : v[1].text();
        if (v.size() == 3) {                                  // some of them, by chance: grass comes back here and there
            std::vector<size_t> all;
            for (size_t i = 0; i < m.base.size(); ++i) if (m.base[i] == from) all.push_back(i);
            for (int n = (int)v[2].number(); n > 0 && !all.empty(); --n) {
                const size_t i = (size_t)pick((int)all.size());
                m.base[all[i]] = to;
                all[i] = all.back();
                all.pop_back();
            }
            return "";
        }
        for (auto& c : m.base) if (c == from) c = to;
        const Tile& k = tile(to);
        for (size_t i = m.things.size(); i-- > 0;) {
            if (m.things[i].tile != from) continue;
            if (k.push || k.way != Tile::Still) { m.things[i].tile = to; continue; }
            if (to != m.floor) m.at(m.things[i].x, m.things[i].y) = to;
            m.things.erase(m.things.begin() + (long)i);
        }
        return "";
    }
    if (v.size() != 3) return what + " MAP \"C\" X Y";
    const std::string t = v[0].text();
    const int x = (int)v[1].number() - 1, y = (int)v[2].number() - 1;
    if (!m.in(x, y)) return "";
    if (what == "make") {                                     // one more of them
        const Tile& k = tile(t);
        if (!k.push && k.way == Tile::Still) { m.at(x, y) = t; return ""; }
        if (tile(m.at(x, y)).solid || m.things.size() > 400) return "";
        m.things.push_back({t, x, y, 0, 0, 1});
        return "";
    }
    const int i = m.thing(t);
    if (i >= 0) { m.things[(size_t)i].x = x; m.things[(size_t)i].y = y; return ""; }
    for (int cy = 0; cy < m.h; ++cy) for (int cx = 0; cx < m.w; ++cx) if (m.at(cx, cy) == t) { m.at(cx, cy) = m.floor; cx = m.w; cy = m.h; }
    m.things.push_back({t, x, y, 0, 0, 1});
    return "";
}

}  // namespace deskapp
