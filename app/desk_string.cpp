// String between two windows (docs/string.md).
//
//   string_tie from= to= [length= slack= still= sound= litter= colour=]   ties two windows, edge to edge
//   string_set id= [length= ms= ...]                                      pays it out or reels it in
//   string_say from= text= [id=]                                          words go along it, if it is tight
//   string_hang id= on=|under=                                            something hangs on it, and that makes it tight
//   string_pluck, string_cut, string_state
//
// Lengths are in columns; a row counts as two, so a string is as long as it looks. The string runs behind every window.
// A window that is moved takes the tied one with it when the string runs out (haul). What is typed in a text editor goes
// along its string a word at a time. When the string is slack, words fall off it and lie where they land.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TEvent
#define Uses_TKeys
#define Uses_TText
#include "app_api.h"
#include "command_params.h"
#include "core/json_utils.h"
#include "desk_arrange.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "desk_sprites.h"
#include "sound/soft.h"
#include "sound/sound_host.h"
#include "text_editor_view.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <list>
#include <set>
#include <sstream>

namespace {

using KV = std::map<std::string, std::string>;
using ww::Clock;

const double kTight = 1.0;          // columns short of its length at which a string counts as tight
const int kTypingPauseMs = 700;     // a word typed without a space after it goes when the hands rest this long
const int kLitterMs = 4000;
const size_t kMostLitter = 1500, kMostWords = 60;

struct P { double x = 0, y = 0; };  // columns, and half rows down
P operator+(P a, P b) { return {a.x + b.x, a.y + b.y}; }
P operator-(P a, P b) { return {a.x - b.x, a.y - b.y}; }
P operator*(P a, double k) { return {a.x * k, a.y * k}; }
double len(P a) { return std::hypot(a.x, a.y); }

struct Words { std::vector<std::string> ch; bool forth = true; double at = 0; };   // at: cells of string behind its first cell
struct Cell { int x, y; const char* ch; };
struct String {
    std::string id;
    TWindow *a = nullptr, *b = nullptr;
    double length = 40, lengthFrom = 40, lengthTo = 40, lengthMs = 0;
    Clock::time_point lengthStart;
    TWindow* still = nullptr;                   // this one is not hauled: the other comes no further
    bool sound = true;
    int litter = kLitterMs, ink = 7;
    double speed = 60;
    std::string on, under;                      // a sprite or a window that hangs on it
    double sag = 0, sagV = 0;                   // half rows, on a spring
    double ring = 0;                            // how far it swings after a pluck, half rows
    double phase = 0;
    bool tight = false, fresh = true;
    std::list<Words> words;
    std::deque<std::pair<std::string, std::string>> heard;   // window id, text
    std::string lost;                           // what last fell off it
    bool hung() const { return !on.empty() || !under.empty(); }
};
std::list<String> g_strings;
int g_next = 1;

struct Litter { std::string ch; int x; double y, v; Clock::time_point down; bool landed; int ms, ink; };   // y in rows
std::vector<Litter> g_litter;

struct Known { TPoint at; double x, y; };       // x, y: where a hauled window is between cells
std::map<TWindow*, Known> g_known;

struct Typed { std::string text; Clock::time_point last; };
std::map<TWindow*, Typed> g_typed;

TWwdosApp* g_app = nullptr;
sound::SoftVoice g_voice;
Clock::time_point g_last;

// ---------------------------------------------------------------- the shape of a string

// Where the line between the two middles leaves a window.
P edge(const TWindow* w, P toward) {
    const P half = {w->size.x / 2.0, (double)w->size.y}, mid = {w->origin.x + half.x, w->origin.y * 2 + half.y}, d = toward - mid;
    const double k = std::max(std::fabs(d.x) / half.x, std::fabs(d.y) / half.y);
    return k <= 1 ? mid : mid + d * (1 / k);
}
P middle(const TWindow* w) { return {w->origin.x + w->size.x / 2.0, w->origin.y * 2.0 + w->size.y}; }
struct Ends { P a, b; double apart; };
Ends ends(const String& s) {
    const Ends e = {edge(s.a, middle(s.b)), edge(s.b, middle(s.a)), 0};
    return {e.a, e.b, len(e.b - e.a)};
}

// The sag at which a hanging string is as long as it is: a parabola, near enough.
double sagFor(double x, double y, double length) {
    auto along = [&](double h) {
        double sum = 0;
        P was;
        for (int i = 1; i <= 24; ++i) {
            const double u = i / 24.0;
            const P p = {x * u, y * u + 4 * h * u * (1 - u)};
            sum += len(p - was);
            was = p;
        }
        return sum;
    };
    double lo = 0, hi = length;
    for (int i = 0; i < 24; ++i) { const double m = (lo + hi) / 2; (along(m) < length ? lo : hi) = m; }
    return lo;
}
// Where a weight that slides freely comes to rest: both halves slope alike.
P restFor(const Ends& e, double length) {
    const P d = e.b - e.a;
    const double x = std::fabs(d.x), deep = std::sqrt(std::max(0.0, length * length - x * x));
    const double drop = (deep + d.y) / 2, k = deep > 0 ? std::min(1.0, std::max(0.0, drop / deep)) : 0.5;
    return {e.a.x + d.x * k, e.a.y + drop};
}
double straightAt(const Ends& e, double x) { return std::fabs(e.b.x - e.a.x) < .01 ? e.a.y : e.a.y + (e.b.y - e.a.y) * (x - e.a.x) / (e.b.x - e.a.x); }
double wantedSag(const String& s, const Ends& e) {
    if (e.apart >= s.length) return 0;
    if (!s.hung()) return sagFor(e.b.x - e.a.x, e.b.y - e.a.y, s.length);
    const P r = restFor(e, s.length);
    return r.y - straightAt(e, r.x);
}
P weightAt(const String& s, const Ends& e) {
    P r = restFor(e, std::max(s.length, e.apart));
    r.y = straightAt(e, r.x) + s.sag;
    return r;
}

// Its cells in order from a to b. Flat stretches use the five heights of a line in a cell, steep ones slashes and bars.
std::vector<Cell> cellsOf(const String& s) {
    const Ends e = ends(s);
    const P d = e.b - e.a, r = weightAt(s, e);
    const int n = (int)std::min(4000.0, 12 + 4 * std::max(s.length, e.apart));
    auto at = [&](double u) {
        P p;
        if (s.hung()) {
            const double half = len(r - e.a) / std::max(.01, len(r - e.a) + len(e.b - r));
            p = u < half ? e.a + (r - e.a) * (u / std::max(.001, half)) : r + (e.b - r) * ((u - half) / std::max(.001, 1 - half));
            p.y += s.ring * std::sin(s.phase) * std::fabs(std::sin(3.14159265 * (u < half ? u / std::max(.001, half) : (u - half) / std::max(.001, 1 - half))));
        } else {
            p = e.a + d * u;
            p.y += 4 * s.sag * u * (1 - u);
            const double swing = s.ring * std::sin(s.phase) * std::sin(3.14159265 * u);
            if (std::fabs(d.x) * 2 >= std::fabs(d.y)) p.y += swing; else p.x += swing / 2;
        }
        return p;
    };
    static const char* const kLine[5] = {"\u23BA", "\u23BB", "\u2500", "\u23BC", "\u23BD"};
    std::vector<Cell> out;
    auto put = [&](int x, int y, const char* ch) {
        if (!out.empty() && out.back().x == x && out.back().y == y) return;
        out.push_back({x, y, ch});
    };
    P p = at(0);
    for (int i = 1; i <= n; ++i) {
        const P q = at((double)i / n), v = q - p;
        const double steep = std::fabs(v.y) / std::max(1e-6, std::fabs(v.x));
        if (steep <= 1) {
            for (int x = (int)std::ceil(std::min(p.x, q.x) - .5); x + .5 < std::max(p.x, q.x); ++x) {
                const double y = (p.y + v.y * (x + .5 - p.x) / v.x) / 2;
                const int row = (int)std::floor(y);
                put(x, row, kLine[std::min(4, std::max(0, (int)((y - row) * 5)))]);
            }
        } else {
            const double top = std::min(p.y, q.y) / 2, foot = std::max(p.y, q.y) / 2;
            for (int row = (int)std::ceil(top - .5); row + .5 < foot; ++row)
                put((int)std::floor(p.x + v.x * ((row + .5) * 2 - p.y) / v.y), row, steep > 6 ? "\u2502" : v.x * v.y > 0 ? "\\" : "/");
        }
        p = q;
    }
    return out;
}

TWindow* over(int x, int y) {
    TPoint p; p.x = x; p.y = y;
    TDeskTop* desk = TProgram::deskTop;
    TView* v = desk ? desk->first() : nullptr;
    if (v) do {
        if (auto* w = dynamic_cast<TWindow*>(v)) if ((w->state & sfVisible) && w->getBounds().contains(p)) return w;
        v = v->next;
    } while (v != desk->first());
    return nullptr;
}

// Which cell of the string each letter is on; the text reads the right way whichever way it travels.
template <class F> void eachLetter(const Words& w, const std::vector<Cell>& path, F f) {
    const int n = (int)w.ch.size(), cells = (int)path.size();
    if (!cells) return;
    const Cell &a = w.forth ? path.front() : path.back(), &b = w.forth ? path.back() : path.front();
    const bool backwards = std::abs(b.x - a.x) >= std::abs(b.y - a.y) ? b.x > a.x : b.y > a.y;    // the last letter leads
    for (int i = 0; i < n; ++i) {
        const int k = (int)std::floor(w.at) - (backwards ? n - 1 - i : i);
        if (k >= 0 && k < cells) f(i, path[(size_t)(w.forth ? k : cells - 1 - k)]);
    }
}

void draw(std::vector<sprites::LayerCell>& out) {
    for (const auto& l : g_litter) {
        const int y = (int)std::floor(l.y);
        if (!over(l.x, y)) out.push_back({l.x, y, l.ch, l.ink, -1, ""});
    }
    for (const auto& s : g_strings) {
        if (arrange::isZoomed(s.a) || arrange::isZoomed(s.b)) continue;
        const auto path = cellsOf(s);
        for (const auto& c : path) if (!over(c.x, c.y)) out.push_back({c.x, c.y, c.ch, s.ink, -1, ""});
        for (const auto& w : s.words)
            eachLetter(w, path, [&](int i, const Cell& c) { if (w.ch[(size_t)i] != " " && !over(c.x, c.y)) out.push_back({c.x, c.y, w.ch[(size_t)i], 15, -1, ""}); });
    }
}

// ---------------------------------------------------------------- letters that fell

void drop(const std::string& ch, int x, int y, int ms, int ink) {
    if (ch == " " || ms <= 0) return;
    if (g_litter.size() >= kMostLitter) g_litter.erase(g_litter.begin());
    g_litter.push_back({ch, x, y + .5, 0, {}, false, ms, ink});
}
void fallOff(String& s, const Words& w, const std::vector<Cell>& path) {
    s.lost.clear();
    for (const auto& c : w.ch) s.lost += c;
    const Cell& start = w.forth ? path.front() : path.back();
    // Letters that were still to come leave the window's edge one by one and go straight down.
    int k = 0;
    std::set<int> seen;
    eachLetter(w, path, [&](int i, const Cell& c) { seen.insert(i); drop(w.ch[(size_t)i], c.x, c.y, s.litter, 15); });
    const int way = (w.forth ? path.back().x - path.front().x : path.front().x - path.back().x) >= 0 ? 1 : -1;
    for (int i = 0; i < (int)w.ch.size(); ++i) if (!seen.count(i)) drop(w.ch[(size_t)i], start.x + way * (1 + k++), start.y, s.litter, 15);
}
void fall(double dt) {
    TDeskTop* desk = TProgram::deskTop;
    const auto now = Clock::now();
    std::set<std::pair<int, int>> lying;
    for (const auto& l : g_litter) if (l.landed) lying.insert({l.x, (int)std::floor(l.y)});
    auto rests = [&](int x, int y) {                    // on the desk's last row, on a window's top edge, or on another letter
        if (y >= desk->size.y - 1 || lying.count({x, y + 1})) return true;
        TWindow *here = over(x, y), *below = over(x, y + 1);
        return below && below != here && below->origin.y == y + 1;
    };
    for (auto& l : g_litter) {
        int row = (int)std::floor(l.y);
        if (l.landed) {
            if (rests(l.x, row)) continue;
            lying.erase({l.x, row});                    // what it lay on has gone
            l.landed = false;
            l.v = 0;
        }
        l.v = std::min(26.0, l.v + 60 * dt);
        const double to = l.y + l.v * dt;
        for (; row <= (int)std::floor(to); ++row) if (rests(l.x, row)) { l.landed = true; break; }
        l.y = l.landed ? row + .5 : to;
        if (l.landed) { l.down = now; lying.insert({l.x, row}); }
    }
    g_litter.erase(std::remove_if(g_litter.begin(), g_litter.end(), [&](const Litter& l) {
        return l.landed && now - l.down > std::chrono::milliseconds(l.ms); }), g_litter.end());
}

// ---------------------------------------------------------------- hauling

void moveBy(TWindow* w, P by) {
    Known& k = g_known[w];
    k.x += by.x;
    k.y += by.y / 2;
    const int x = (int)std::lround(k.x), y = (int)std::lround(k.y);
    if (x != w->origin.x || y != w->origin.y) arrange::put(w, TRect(x, y, x + w->size.x, y + w->size.y));
    k.at = w->origin;
}

void haul() {
    std::set<TWindow*> led;                             // they lead: somebody moved them, or a string did
    for (const auto& s : g_strings) for (TWindow* w : {s.a, s.b}) {
        auto k = g_known.find(w);
        if (k == g_known.end()) { g_known[w] = {w->origin, (double)w->origin.x, (double)w->origin.y}; led.insert(w); }
        else if (k->second.at != w->origin) { k->second = {w->origin, (double)w->origin.x, (double)w->origin.y}; led.insert(w); }
    }
    for (size_t round = 0; round < g_strings.size() + 3; ++round) {
        bool any = false;
        for (auto& s : g_strings) {
            if (arrange::isZoomed(s.a) || arrange::isZoomed(s.b)) continue;
            for (int i = 0; i < 4; ++i) {               // the edge it is tied to shifts as a window comes nearer
                const Ends e = ends(s);
                const double much = e.apart - s.length;
                if (much <= .75 || e.apart < .01) break;
                const P way = (e.b - e.a) * (much / e.apart);
                const bool la = s.still == s.a || (s.still != s.b && led.count(s.a)), lb = s.still == s.b || (s.still != s.a && led.count(s.b));
                if (la && !lb) { moveBy(s.b, P() - way); led.insert(s.b); }
                else if (lb && !la) { moveBy(s.a, way); led.insert(s.a); }
                else { moveBy(s.a, way * .5); moveBy(s.b, way * -.5); }
                any = true;
            }
        }
        if (!any) break;
    }
}

// ---------------------------------------------------------------- sound, words

void pluck(String& s, double hard) {
    s.ring = std::min(3.0, std::max(s.ring, 2.4 * hard));
    s.phase = 0;
    if (!s.sound) return;
    sound::Note n;
    n.midi = (int)std::lround(std::min(96.0, std::max(33.0, 45 + 12 * std::log2(96 / std::max(4.0, s.length)))));   // half as long, an octave up
    n.vel = (int)std::min(110.0, 40 + 60 * hard);
    n.durMs = 500;
    sound::softPatch("pluck", n.patch);
    g_voice.window = ww::deskIdOf(*g_app, s.a);
    g_voice.at(sound::clockMs(), n, s.id, "pluck");
}

std::vector<std::string> characters(const std::string& s) {
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size() && out.size() < 400;) {
        size_t n = 1;
        while (i + n < s.size() && ((unsigned char)s[i + n] & 0xC0) == 0x80) ++n;
        std::string c = s.substr(i, n);
        i += n;
        if (c == "\n" || (unsigned char)c[0] >= 32) out.push_back(c);
    }
    return out;
}

void send(String& s, TWindow* from, const std::string& text) {
    Words w;
    w.ch = characters(text);
    w.forth = from == s.a;
    if (w.ch.empty() || s.words.size() >= kMostWords) return;
    for (const auto& o : s.words) if (o.forth == w.forth) w.at = std::min(w.at, o.at - (double)o.ch.size());   // after the one before it
    s.words.push_back(w);
}

void arrive(String& s, const Words& w) {
    TWindow* to = w.forth ? s.b : s.a;
    std::string text;
    for (const auto& c : w.ch) text += c;
    s.heard.push_back({ww::deskIdOf(*g_app, to), text});
    if (s.heard.size() > 12) s.heard.pop_front();
    if (auto* ed = dynamic_cast<TTextEditorWindow*>(to)) if (ed->getEditorView()) ed->getEditorView()->sendText(text);
}

void typedTo(TWindow* w) {
    auto t = g_typed.find(w);
    if (t == g_typed.end()) return;
    const std::string text = t->second.text;
    g_typed.erase(t);
    for (auto& s : g_strings) if (s.a == w || s.b == w) send(s, w, text);
}

void place(String& s) {                                 // what hangs on it goes where it hangs
    if (!s.hung()) return;
    const P p = weightAt(s, ends(s));
    const int x = (int)std::floor(p.x), row = (int)std::floor(p.y / 2);
    const std::string& what = s.on.empty() ? s.under : s.on;
    int w, h;
    if (sprites::size(what, w, h))
        sprites::command("sprite", {{"name", what}, {"win", ""}, {"x", std::to_string(x - w / 2 + api_pan_x())}, {"y", std::to_string((s.on.empty() ? row + 1 : row - h) + api_pan_y())}});
    else if (TWindow* win = ww::deskFind(*g_app, what)) {
        const TRect r(x - win->size.x / 2, s.on.empty() ? row + 1 : row - win->size.y, 0, 0);
        if (r.a != win->origin) arrange::put(win, TRect(r.a.x, r.a.y, r.a.x + win->size.x, r.a.y + win->size.y));
    } else s.on.clear(), s.under.clear();               // it has gone
}

void untie(String& s) {
    const auto path = cellsOf(s);
    for (const auto& w : s.words) fallOff(s, w, path);
    for (const auto& c : path) if (!over(c.x, c.y)) drop(c.ch, c.x, c.y, std::min(s.litter, 1200), s.ink);
}

void live(String& s, double dt) {
    if (s.lengthMs > 0) {
        double t = std::min(1.0, std::chrono::duration<double, std::milli>(Clock::now() - s.lengthStart).count() / s.lengthMs);
        s.length = s.lengthFrom + (s.lengthTo - s.lengthFrom) * t * t * (3 - 2 * t);
        if (t >= 1) s.lengthMs = 0;
    }
    const Ends e = ends(s);
    const double want = wantedSag(s, e);
    const bool tight = s.hung() || e.apart >= s.length - kTight;
    if (s.fresh) { s.sag = want; s.tight = tight; s.fresh = false; }
    const double was = s.sag;
    s.sagV += ((want - s.sag) * 260 - s.sagV * 14) * dt;
    s.sag += s.sagV * dt;
    if (e.apart >= s.length && s.sag < 0) s.sag = s.sagV = 0;
    if (tight && !s.hung()) { s.sag = want; s.sagV = 0; }
    if (tight && !s.tight) pluck(s, std::min(1.0, .35 + was / 12));
    s.tight = tight;
    s.phase += dt * 2 * 3.14159265 * std::min(9.0, 260 / std::max(20.0, s.length));
    s.ring *= std::exp(-dt * 3.2);
    if (s.ring < .05) s.ring = 0;
}

void tick(TWwdosApp& app) {
    g_app = &app;
    const auto now = Clock::now();
    double dt = std::chrono::duration<double>(now - g_last).count();
    g_last = now;
    if (g_strings.empty() && g_litter.empty()) return;
    std::set<TWindow*> open;
    for (TWindow* w : arrange::windows()) open.insert(w);
    for (auto s = g_strings.begin(); s != g_strings.end();) s = open.count(s->a) && open.count(s->b) ? std::next(s) : g_strings.erase(s);
    for (auto k = g_known.begin(); k != g_known.end();) k = open.count(k->first) ? std::next(k) : g_known.erase(k);
    for (auto k = g_typed.begin(); k != g_typed.end();) k = open.count(k->first) ? std::next(k) : g_typed.erase(k);
    std::vector<TWindow*> rested;
    for (const auto& t : g_typed) if (now - t.second.last > std::chrono::milliseconds(kTypingPauseMs)) rested.push_back(t.first);
    for (TWindow* w : rested) typedTo(w);
    haul();
    dt = std::min(dt, 1.0);
    for (double left = dt; left > 0; left -= .01) {
        const double d = std::min(left, .01);
        for (auto& s : g_strings) live(s, d);
        if (!g_litter.empty()) fall(d);
    }
    for (auto& s : g_strings) {
        place(s);
        if (s.words.empty()) continue;
        const auto path = cellsOf(s);
        for (auto w = s.words.begin(); w != s.words.end();) {
            w->at += s.speed * dt;
            if (w->at < 0) { ++w; continue; }           // still behind the one before it
            if (!s.tight && !path.empty()) { fallOff(s, *w, path); w = s.words.erase(w); }
            else if (w->at >= (double)path.size() + (double)w->ch.size()) { arrive(s, *w); w = s.words.erase(w); }
            else ++w;
        }
    }
    g_voice.tick(sound::clockMs());
    if (g_strings.empty() && g_litter.empty()) { sprites::layerOff("string"); g_known.clear(); g_voice.stop(); }
}

void afterEvent(TWwdosApp& app, TEvent& ev) {
    if (g_strings.empty()) return;
    g_app = &app;
    TDeskTop* desk = TProgram::deskTop;
    if (ev.what == evMouseDown && desk) {               // a click on the string plucks it
        const TPoint m = desk->makeLocal(ev.mouse.where);
        if (!over(m.x, m.y)) for (auto& s : g_strings) for (const auto& c : cellsOf(s)) if (c.y == m.y && std::abs(c.x - m.x) <= 1) { pluck(s, 1); return; }
        return;
    }
    if (ev.what != evKeyDown || !desk || TProgram::application->current != desk) return;
    auto* w = dynamic_cast<TTextEditorWindow*>(desk->current);
    if (!w || std::none_of(g_strings.begin(), g_strings.end(), [&](const String& s) { return s.a == w || s.b == w; })) return;
    std::string put(ev.keyDown.text, ev.keyDown.textLength);
    const unsigned char c = ev.keyDown.charScan.charCode;
    if (ev.keyDown.keyCode == kbEnter) put = "\n";
    else if (put.empty() && c >= 32 && c < 127) put = std::string(1, (char)c);
    if (ev.keyDown.keyCode == kbBack) {                 // only what has not gone yet can be taken back
        auto t = g_typed.find(w);
        if (t == g_typed.end()) return;
        std::string& s = t->second.text;
        while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back();
        if (!s.empty()) s.pop_back();
        if (s.empty()) g_typed.erase(t);
        return;
    }
    if (put.empty() || (put != "\n" && (unsigned char)put[0] < 32)) return;
    Typed& t = g_typed[w];
    t.text += put;
    t.last = Clock::now();
    if (put.back() == ' ' || put == "\n") typedTo(w);
}

// ---------------------------------------------------------------- commands

double number(const KV& kv, const char* k, double otherwise) { auto i = kv.find(k); return i == kv.end() || i->second.empty() ? otherwise : std::atof(i->second.c_str()); }

std::string stateJson(TWwdosApp& app) {
    std::ostringstream o;
    o << "{\"strings\":[";
    bool first = true;
    for (const auto& s : g_strings) {
        const Ends e = ends(s);
        const P p = weightAt(s, e);
        o << (first ? "" : ",") << "{\"id\":" << json_quote(s.id) << ",\"from\":" << json_quote(ww::deskIdOf(app, s.a)) << ",\"to\":" << json_quote(ww::deskIdOf(app, s.b))
          << ",\"length\":" << std::round(s.length * 10) / 10 << ",\"apart\":" << std::round(e.apart * 10) / 10 << ",\"tight\":" << (s.tight ? "true" : "false")
          << ",\"hangs\":" << json_quote(s.on.empty() ? s.under : s.on) << ",\"low\":[" << (int)std::floor(p.x) << "," << (int)std::floor(p.y / 2) << "],\"on_the_way\":[";
        first = false;
        bool one = true;
        for (const auto& w : s.words) { std::string t; for (const auto& c : w.ch) t += c; o << (one ? "" : ",") << json_quote(t); one = false; }
        o << "],\"heard\":[";
        one = true;
        for (const auto& h : s.heard) { o << (one ? "" : ",") << "{\"by\":" << json_quote(h.first) << ",\"text\":" << json_quote(h.second) << "}"; one = false; }
        o << "],\"lost\":" << json_quote(s.lost) << "}";
    }
    o << "],\"lying\":" << g_litter.size() << "}";
    return o.str();
}

std::string change(TWwdosApp& app, String& s, const KV& kv) {
    if (kv.count("length") || kv.count("slack")) {
        const double to = kv.count("length") ? number(kv, "length", 0) : ends(s).apart + number(kv, "slack", 0), ms = number(kv, "ms", 0);
        if (to < 2 || to > 2000) return "err a string is 2 to 2000 columns long";
        s.lengthFrom = s.length;
        s.lengthTo = to;
        s.lengthMs = ms;
        s.lengthStart = Clock::now();
        if (ms <= 0) s.length = to;
    }
    if (kv.count("still")) {
        const std::string& id = kv.at("still");
        TWindow* w = id.empty() ? nullptr : ww::deskFind(app, id);
        if (!id.empty() && w != s.a && w != s.b) return "err still= is the id of one of its two windows, or nothing";
        s.still = w;
    }
    const Params p(kv);
    s.sound = p.on("sound", s.sound);
    s.litter = std::max(0, p.num("litter", s.litter));
    s.ink = p.num("colour", s.ink) & 15;
    s.speed = std::min(2000.0, std::max(1.0, number(kv, "speed", s.speed)));
    return "ok";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    if (name.compare(0, 7, "string_") != 0) return "";
    *handled = true;
    g_app = &app;
    const Params p(kv);
    if (name == "string_state") return stateJson(app);
    if (name == "string_tie") {
        const auto wins = arrange::windows();
        auto end = [&](const char* k, size_t front) { return p.str(k).empty() ? (front < wins.size() ? wins[front] : nullptr) : arrange::find(p.str(k)); };
        const bool one = p.str("from").empty() != p.str("to").empty();
        if (one) return "err from= and to= are two windows; without either, the two in front are tied";
        String s;
        s.a = end("from", 1);
        s.b = end("to", 0);
        if (!s.a || !s.b || s.a == s.b) return "err a string needs two windows";
        s.length = std::max(4.0, ends(s).apart + 8);
        KV first = kv;
        const std::string said = change(app, s, first);
        if (said != "ok") return said;
        s.id = "s" + std::to_string(g_next++);
        g_strings.push_back(s);
        sprites::layerOn("string", draw);
        g_last = Clock::now();
        return "{\"ok\":true,\"id\":" + json_quote(s.id) + "}";
    }
    if (name == "string_cut" && p.str("id") == "all") {
        for (auto& s : g_strings) untie(s);
        g_strings.clear();
        return "ok";
    }
    // Which: id=, the one that from= is tied by, or the only one.
    TWindow* from = p.str("from").empty() ? nullptr : ww::deskFind(app, p.str("from"));
    String* s = nullptr;
    for (auto& k : g_strings) if (p.str("id").empty() ? (from ? k.a == from || k.b == from : g_strings.size() == 1) : k.id == p.str("id")) { s = &k; break; }
    if (!s) return g_strings.empty() ? "err no string (string_tie from= to=)" : "err which string? id= (string_state lists them)";
    if (name == "string_set") return change(app, *s, kv);
    if (name == "string_pluck") { pluck(*s, std::min(1.0, std::max(.1, number(kv, "hard", 1)))); return "ok"; }
    if (name == "string_say") {
        if (p.str("text").empty()) return "err missing text";
        if (!from) from = p.str("from").empty() ? s->a : nullptr;
        if (from != s->a && from != s->b) return "err from= is one of its two windows";
        send(*s, from, p.str("text"));
        return "ok";
    }
    if (name == "string_hang") {
        const std::string on = p.str("on"), under = p.str("under"), what = on.empty() ? under : on;
        int w, h;
        TWindow* win = what.empty() ? nullptr : ww::deskFind(app, what);
        if (!what.empty() && !win && !sprites::size(what, w, h)) return "err no sprite or window " + what;
        if (win && (win == s->a || win == s->b)) return "err it is tied to that window already";
        const bool had = s->hung();
        s->on = on;
        s->under = on.empty() ? under : "";
        if (!had && s->hung()) s->sagV += 20;
        return "ok";
    }
    if (name == "string_cut") {
        untie(*s);
        g_strings.remove_if([&](const String& k) { return &k == s; });
        return "ok";
    }
    *handled = false;
    return "";
}

}  // namespace

WW_DESK_FEATURE(desk_string) {
    f.commands = {
        {"string_tie", "Tie a string between two windows (docs/string.md): from= to= (without them the two in front), length= in columns or slack= more than they are apart, still= the id of the one that is not hauled, colour=, sound=0, speed= of words, litter= ms that fallen letters lie. Moving one window past the length hauls the other. What is typed in a text editor goes along it to the other window while it is tight", false},
        {"string_set", "Change a string: id=, length= (over ms=) pays it out or reels it in, and still=, colour=, sound=, speed=, litter= as for string_tie", false},
        {"string_say", "Send words along a string: from= a window, text=. They arrive if it is tight and fall off if it is slack", false},
        {"string_hang", "Something hangs on a string and makes it tight: on= a sprite or window that sits on it, or under= one that hangs below it; neither takes it off. id=", false},
        {"string_pluck", "Pluck a string, as a click on it does: id=, hard=0.1 to 1. Half as long sounds an octave higher", false},
        {"string_cut", "Cut a string: id=, or id=all", false},
        {"string_state", "Every string: its windows, length, how far apart they are, tight or not, its lowest point when something hangs on it, words on the way, heard and lost", false},
    };
    f.exec = exec;
    f.says = [](const std::string& name, const KV& kv) {
        if (name == "string_state") return std::string();
        if (name == "string_tie") return std::string("tied two windows together");
        const Params p(kv);
        return name == "string_say" ? "sent words along a string" : name + (p.str("id").empty() ? "" : " " + p.str("id"));
    };
    f.menu = {{"~S~tring between two windows", "string_tie"}, {"C~u~t every string", "string_cut id=all"}};
    f.tick = tick;
    f.afterEvent = afterEvent;
    f.stop = [](TWwdosApp&) { g_strings.clear(); g_litter.clear(); };
}
