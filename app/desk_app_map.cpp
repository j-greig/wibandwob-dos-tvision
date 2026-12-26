// The maps of a desk app (docs/desk-apps.md): a place seen from above, a letter a cell. `tile` lines say what each letter
// looks like and does; @ is the player. Also the colours an app can name.
#include "desk_app.h"

#include <algorithm>
#include <cstdlib>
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
    if (a == "pink") { a = "magenta"; add = 8; }
    if (a == "purple") a = "magenta";
    if (a == "orange") a = "brown";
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
    static std::mt19937 r{ww::dice()};
    return (int)(r() % (unsigned)std::max(1, n));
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
    Ink p;
    if (!inkOf(text, p) || p.ink < 0 || p.paper < 0) return false;
    const bool d = dark(p.paper);
    const int lit = p.ink == 15 ? 14 : d ? 15 : p.paper == 7 || p.paper == 14 || p.paper == 15 ? 4 : 15;
    const int faint = p.paper == 0 ? 8 : p.paper < 7 ? p.paper + 8 : d ? 7 : 8;
    s = {p, {lit, p.paper}, {faint == p.ink ? 0 : faint, p.paper}, {p.paper, p.ink}, {p.paper, p.ink}, {p.paper == 0 ? 15 : p.ink == 0 ? 15 : p.ink, p.paper == 0 ? 8 : 0}, {p.paper, lit}, {p.paper, p.ink}};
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

void App::touch(const std::string& name, int i) {
    Map& m = maps[name];
    const Tile t = tile(m.things[(size_t)i].tile);
    if (at - m.things[(size_t)i].spoke < 1 && m.things[(size_t)i].spoke > 0) return;     // it says so once, not at every step
    m.things[(size_t)i].spoke = std::max(at, 0.001);
    if (t.take) m.things.erase(m.things.begin() + i);
    if (!t.act.empty()) act(t.act); else settle();
}

bool App::walk(const std::string& name, int dx, int dy) {
    Map& m = maps[name];
    const int me = m.thing("@");
    if (me < 0) return false;
    const int x = m.things[(size_t)me].x + dx, y = m.things[(size_t)me].y + dy;
    if (!m.in(x, y)) return true;
    const auto go = [&] { m.things[(size_t)me].x = x; m.things[(size_t)me].y = y; };
    for (size_t i = 0; i < m.things.size(); ++i) {
        const Thing& t = m.things[i];
        if ((int)i == me || t.x != x || t.y != y) continue;
        const Tile& k = tile(t.tile);
        if (k.push) {
            const int nx = x + dx, ny = y + dy;
            if (!m.in(nx, ny) || tile(m.at(nx, ny)).solid) return true;
            for (const auto& o : m.things) if (o.x == nx && o.y == ny) return true;
            m.things[i].x = nx; m.things[i].y = ny;
            go();
            const std::string a = k.act;
            if (!a.empty()) act(a); else settle();
            return true;
        }
        m.things[i].spoke = 0;                                // bumped into on purpose, so it always answers
        touch(name, (int)i);
        return true;
    }
    const Tile k = tile(m.at(x, y));
    if (!k.solid) {
        if (k.take) m.at(x, y) = m.floor;
        go();
    }
    if (!k.act.empty()) act(k.act); else settle();
    return true;
}

bool App::creep(double now) {
    bool any = false;
    for (size_t n = 0; n < items.size(); ++n) {               // only in a map that is to be seen
        if (items[n].kind != Item::Place || !shown((int)n)) continue;
        const std::string name = items[n].name;
        Map& m = maps[name];
        for (size_t i = 0; i < m.things.size(); ++i) {
            const Tile& k = tile(m.things[i].tile);
            if (k.way == Tile::Still || now < m.things[i].next) continue;
            const bool first = m.things[i].next == 0;
            m.things[i].next = now + k.seconds;
            if (first) continue;
            const int me = m.thing("@");
            int dx = 0, dy = 0;
            if (k.way != Tile::Wander && me >= 0) {
                const int ax = m.things[(size_t)me].x - m.things[i].x, ay = m.things[(size_t)me].y - m.things[i].y;
                if (std::abs(ax) >= std::abs(ay)) dx = ax > 0 ? 1 : ax < 0 ? -1 : 0; else dy = ay > 0 ? 1 : -1;
                if (k.way == Tile::Flee) { dx = -dx; dy = -dy; }
            }
            if ((!dx && !dy) || pick(6) == 0) { dx = dy = 0; const int d = pick(4); (d < 2 ? dx : dy) = d % 2 ? 1 : -1; }
            const int x = m.things[i].x + dx, y = m.things[i].y + dy;
            if (!m.in(x, y) || tile(m.at(x, y)).solid) continue;
            if (me >= 0 && m.things[(size_t)me].x == x && m.things[(size_t)me].y == y) { touch(name, (int)i); any = true; break; }
            bool free = true;
            for (const auto& o : m.things) free = free && !(o.x == x && o.y == y);
            if (!free) continue;
            m.things[i].x = x; m.things[i].y = y;
            any = true;
        }
    }
    return any;
}

// swap MAP "D" "."     every D of the map becomes a .
// place MAP "C" X Y    the C goes there; the first cell is 1 1
std::string App::mapAct(const std::string& what, const std::string& rest, bool* handled) {
    *handled = what == "swap" || what == "place";
    if (!*handled) return "";
    std::istringstream in(rest);
    std::string name;
    in >> name;
    if (!maps.count(name)) return "there is no map " + name;
    Map& m = maps[name];
    std::string tail;
    std::getline(in, tail);
    // "a" "b", or "a" X Y with expressions that hold no blanks or are parted by commas
    std::vector<std::string> args;
    int deep = 0;
    bool quoted = false, open = false;
    for (char c : tail + " ") {
        if (c == '"') quoted = !quoted;
        if (!quoted && c == '(') ++deep;
        if (!quoted && c == ')') --deep;
        if (!quoted && deep <= 0 && (c == ' ' || c == ',')) { open = false; continue; }
        if (!open) { args.emplace_back(); open = true; }
        args.back() += c;
    }
    std::vector<Value> v;
    for (const auto& a : args) { std::string err; v.push_back(eval(a, &err)); if (!err.empty()) return err; }
    if (what == "swap") {
        if (v.size() != 2) return "swap MAP \"D\" \".\"";
        const std::string from = v[0].text(), to = v[1].text().empty() ? m.floor : v[1].text();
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
    if (v.size() != 3) return "place MAP \"C\" X Y";
    const std::string t = v[0].text();
    const int x = (int)v[1].number() - 1, y = (int)v[2].number() - 1;
    if (!m.in(x, y)) return "";
    const int i = m.thing(t);
    if (i >= 0) { m.things[(size_t)i].x = x; m.things[(size_t)i].y = y; return ""; }
    for (int cy = 0; cy < m.h; ++cy) for (int cx = 0; cx < m.w; ++cx) if (m.at(cx, cy) == t) { m.at(cx, cy) = m.floor; cx = m.w; cy = m.h; }
    m.things.push_back({t, x, y, 0, 0});
    return "";
}

}  // namespace deskapp
