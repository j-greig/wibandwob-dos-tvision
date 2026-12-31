// Yarn between windows (docs/yarn.md). A string is a real one: it has a length, it hangs, it swings, and when it is
// pulled tight it pulls the window at the other end. What is written in the window at one end goes along it word by
// word. A tight string carries. On a slack one the words slide down to the lowest place and hang there until somebody
// takes the slack in, so where the windows stand is the switch.
//
// Lengths are in columns; a row counts for two, so a string is as long as it looks. Nodes are kept in the world's
// cells (pan_mode.h): a pan moves nothing here. Everything runs on the desk's clock.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TEvent
#define Uses_TKeys
#define Uses_TText
#include "command_params.h"
#include "core/json_utils.h"
#include "describe.h"
#include "desk_arrange.h"
#include "desk_back.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "desk_sprites.h"
#include "desk_windows.h"
#include "ega_theme.h"
#include "pan_mode.h"
#include "sound/ears.h"
#include "sound/soft.h"
#include "sound/sound_host.h"
#include "sound/stream.h"
#include "tvterm_view.h"
#include "wibwob_background.h"
#include "yarn.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <list>
#include <memory>
#include <sstream>

extern TView* TheTopView;

namespace {

using KV = std::map<std::string, std::string>;
using ww::Clock;

const int kNodes = 28;
const double kStep = 1 / 60.0;         // seconds in one step of the physics
const double kGravity = 150;           // columns a second, each second
const double kPace = 26;               // columns a word goes in a second
const double kQuick = 85;               // the same for a beat or a note from a machine
const double kLoose = 24;               // columns to spare that turn a knob all the way down
const size_t kMostBeats = 12;          // of those, waiting at one end or hanging
const double kFallSeconds = 1.3;       // how long what has been cut or let go is still seen
const size_t kMostWords = 4000;        // waiting at one end; more are let go and counted
const int kLookMs = 100;               // between looks at what a window says
const int kQuietMs = 600;              // a line changed in place is sent when its window has been still for so long

double sinceMs(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }

struct P { double x = 0, y = 0; };
double apart(P a, P b) { return std::hypot(a.x - b.x, a.y - b.y); }
struct Node : P { double wasX = 0, wasY = 0; };

// A line on its way: its words share it, and the window at the end gets it when the last of them is there. On a string that
// runs to the right or down the last word goes first, so what is on the string can be read.
struct Line { std::string said; std::vector<std::string> words, path; int left = 0; bool beat = false; };      // words: those that have come, in their places
struct Word { std::string text; std::shared_ptr<Line> line; size_t place = 0; double s = 0; size_t knot = 0; };
struct Fall { std::string text; P at; double vx, vy; int ink; Clock::time_point since; };

enum Side { kLeft, kRight, kTop, kBottom, kFree };
struct End { std::string id; Side side = kFree; P at, front; TRect box; bool seen = false; };

struct Yarn {
    std::string id;
    End a, b;
    std::vector<Node> n;
    double length = 0;
    bool reel = false, run = false;
    int ink = 14;
    std::string deed;                  // a command line with {words} in it
    std::string turn;                  // a knob of the machine it is tied to: tight is all the way up
    int turned = -1;
    std::vector<std::string> knots;
    std::deque<Word> waiting;
    std::deque<Word> on;               // the first of them is the furthest along
    long carried = 0, lost = 0;
    std::map<int, double> feet;        // who stands on it: by node, how heavy
    double sleepy = 0;                 // seconds without a movement worth drawing
    int cut = -1;                      // it is parted after this node, and falling
    bool heldA = true, heldB = true;
    Clock::time_point cutAt;

    double total() const { double t = 0; for (int i = 1; i < kNodes; ++i) t += apart(n[i - 1], n[i]); return t; }
    double span() const { return apart(a.at, b.at); }
    double slack() const { return length - span(); }
    bool taut() const { return slack() < std::max(3.5, span() * .22); }
    int width(const std::string& w) const { return (int)strwidth(w.c_str()); }

    static P into(Side s) { return s == kLeft ? P{1, 0} : s == kRight ? P{-1, 0} : s == kTop ? P{0, 1} : s == kBottom ? P{0, -1} : P{}; }
    // The place s columns along. Before its start and past its end it goes on under the window.
    P at(double s) const {
        if (s <= 0) { const P d = into(a.side); return {n[0].x - d.x * s, n[0].y - d.y * s}; }
        for (int i = 1; i < kNodes; ++i) {
            const double l = apart(n[i - 1], n[i]);
            if (s <= l && l > 0) return {n[i - 1].x + (n[i].x - n[i - 1].x) * s / l, n[i - 1].y + (n[i].y - n[i - 1].y) * s / l};
            s -= l;
        }
        const P d = into(b.side);
        return {n.back().x + d.x * s, n.back().y + d.y * s};
    }
    double lowest() const {
        double s = 0, best = 0, y = n[0].y;
        for (int i = 1; i < kNodes; ++i) { s += apart(n[i - 1], n[i]); if (n[i].y >= y) { y = n[i].y; best = s; } }
        return best;
    }
    void straight() {
        n.resize(kNodes);
        for (int i = 0; i < kNodes; ++i) {
            const double t = i / (kNodes - 1.0);
            n[i].x = n[i].wasX = a.at.x + (b.at.x - a.at.x) * t;
            n[i].y = n[i].wasY = a.at.y + (b.at.y - a.at.y) * t;
        }
        sleepy = 0;
    }
};

// What a window said when it was last looked at. A machine is not looked at but heard, up to then.
struct Ear { std::vector<std::string> seen, still; Clock::time_point changed; std::deque<std::string> ours; bool begun = false; double heard = 0; };

struct Ride { std::string yarn; bool toB = true; P from; Clock::time_point since; double ms = 0; };

struct State {
    std::list<Yarn> yarns;
    std::list<Fall> falls;
    std::map<std::string, Ear> ears;
    std::unique_ptr<Yarn> loose;       // tied at one end, the other is at the pointer
    std::unique_ptr<Ride> ride;
    int made = 0, inks = 0;
    double due = 0;
    Clock::time_point last, looked;
    struct { std::string window; P from; TPoint was; } drag;      // a back that is being moved
    P mouse;                           // in the world, as the nodes are
    bool dirty = false;
    sound::SoftVoice voice;
} g;

struct Mark { std::string ch; int ink; };
std::map<int, std::map<int, Mark>> g_marks;       // desk row, column: what is drawn over the floor
bool g_drawn = false;
bool g_backs = false;                 // they are drawn over the backs, where a shade is light and not a floor

TWwdosApp* g_app = nullptr;
std::string typeOf(const std::string& id) { TWindow* w = arrange::find(id); return w ? arrange::placeOf(w).type : ""; }
Yarn* find(const std::string& id) { for (auto& y : g.yarns) if (y.id == id && y.cut < 0) return &y; return nullptr; }

// ---------------------------------------------------------------- where it is tied

// Which sides look at each other, from the gaps between the two boxes.
void sides(const TRect& a, const TRect& b, Side& sa, Side& sb) {
    const int right = b.a.x - a.b.x, left = a.a.x - b.b.x, down = (b.a.y - a.b.y) * 2, up = (a.a.y - b.b.y) * 2;
    const int across = std::max(right, left), along = std::max(down, up);
    if (along >= across) { sa = down >= up ? kBottom : kTop; sb = down >= up ? kTop : kBottom; }
    else { sa = right >= left ? kRight : kLeft; sb = right >= left ? kLeft : kRight; }
}
bool upright(Side s) { return s == kLeft || s == kRight; }
// How far along a side the string wants to be: half way from the middle to what it goes to, away from the corners.
double wants(const TRect& r, Side s, P to) {
    const double from = upright(s) ? r.a.y + 1 : r.a.x + 3, end = upright(s) ? r.b.y - 2 : r.b.x - 4, at = upright(s) ? to.y / 2 : to.x;
    const double mid = (from + end) / 2;
    return end < from ? mid : (std::max(from, std::min(end, at)) + mid) / 2;
}
P spot(const TRect& r, Side s, double at) {
    const double cell = std::floor(at);
    return upright(s) ? P{(double)(s == kLeft ? r.a.x : r.b.x), cell * 2 + 1} : P{cell + .5, (s == kTop ? r.a.y : r.b.y) * 2.0};
}
P middle(const TRect& r) { return {(r.a.x + r.b.x) / 2.0, r.a.y + r.b.y + 0.0}; }

void wake(Yarn& y) { y.sleepy = 0; }

void part(Yarn& y, int where, bool a, bool b) {      // it falls from there, and its words with it
    if (y.cut >= 0) return;
    for (auto& w : y.on) g.falls.push_back({w.text, y.at(std::max(0.0, w.s)), 0, -6, y.ink, Clock::now()});
    y.on.clear();
    y.waiting.clear();
    y.cut = where;
    y.heldA = a; y.heldB = b;
    y.cutAt = Clock::now();
    wake(y);
}

// An end is somewhere else. A new side, or another place on it, is no pull: the slack stays what it was. moved is what
// tieUp has seen of its two windows.
void place(Yarn& y, End& e, P at, int moved) {
    if (at.x == e.at.x && at.y == e.at.y) return;
    const double was = y.length > 0 ? y.span() : 0;
    e.at = at;
    wake(y);
    if (y.length > 0 && (!(moved & 7) || moved & 8)) y.length += y.span() - was;
}

// Behind the desk a string goes into a socket. On the way round its end is between the two places.
void plugIn(const std::vector<Yarn*>& live, std::map<Yarn*, int>& moved) {
    std::map<std::string, int> outs, ins, out, in;
    for (Yarn* y : live) { ++outs[y->a.id]; ++ins[y->b.id]; }
    for (Yarn* y : live) for (End* e : {&y->a, &y->b}) {
        const bool leaves = e == &y->a;
        P to;
        back::socket(e->id, e->box, leaves, leaves ? out[e->id]++ : in[e->id]++, leaves ? outs[e->id] : ins[e->id], to.x, to.y);
        const double t = smooth(back::turned(e->id));
        place(*y, *e, {e->front.x + (to.x - e->front.x) * t, e->front.y + (to.y - e->front.y) * t}, moved[y] | (t > 0 && t < 1 ? 8 : 0));
    }
}

// Reads where the windows are, spreads the strings along the sides they leave from, and lets a tight one pull.
void tieUp() {
    struct Hold { Yarn* y; End* e; P to; double at; };
    std::map<std::pair<std::string, int>, std::vector<Hold>> along;
    std::vector<Yarn*> live;
    std::map<Yarn*, int> moved;         // 1 and 2: the ends whose window was moved, 4: a size changed
    for (auto& y : g.yarns) {
        if (y.cut >= 0) continue;
        bool there = true;
        for (End* e : {&y.a, &y.b}) {
            TWindow* w = ww::deskFind(*g_app, e->id);
            if (!w || !w->owner) { there = false; continue; }
            const TRect r = arrange::placeOf(w).normal;
            if (e->seen && !(r == e->box)) moved[&y] |= (r.b - r.a == e->box.b - e->box.a) ? (e == &y.a ? 1 : 2) : 4;
            e->box = r;
            e->seen = true;
        }
        if (!there) {
            const bool a = ww::deskFind(*g_app, y.a.id), b = ww::deskFind(*g_app, y.b.id);
            part(y, a ? kNodes - 1 : 0, a, b);
            continue;
        }
        live.push_back(&y);
    }
    for (Yarn* y : live) {
        Side sa, sb;
        sides(y->a.box, y->b.box, sa, sb);
        const bool turned = y->a.side != sa || y->b.side != sb;
        if (turned && y->length > 0) moved[y] |= 8;
        y->a.side = sa; y->b.side = sb;
        along[{y->a.id, sa}].push_back({y, &y->a, middle(y->b.box), wants(y->a.box, sa, middle(y->b.box))});
        along[{y->b.id, sb}].push_back({y, &y->b, middle(y->a.box), wants(y->b.box, sb, middle(y->a.box))});
    }
    for (auto& s : along) {
        auto& v = s.second;
        const bool down = upright((Side)s.first.second);
        std::stable_sort(v.begin(), v.end(), [&](const Hold& p, const Hold& q) { return down ? p.to.y < q.to.y : p.to.x < q.to.x; });
        if (v.size() > 1) {                                            // room for each, from one corner to the other
            const TRect& r = v[0].e->box;
            const double from = down ? r.a.y : r.a.x, size = down ? r.b.y - r.a.y : r.b.x - r.a.x, room = std::min(down ? 2.0 : 6.0, size / (v.size() + 1.0));
            for (size_t i = 0; i < v.size(); ++i) v[i].at = std::max(v[i].at, std::max(from + room * (i + 1), i ? v[i - 1].at + room : 0));
            for (size_t i = v.size(); i-- > 0;) v[i].at = std::min(v[i].at, std::min(from + size - room * (v.size() - i), i + 1 < v.size() ? v[i + 1].at - room : 1e9));
        }
        if (!back::any()) for (auto& h : v) place(*h.y, *h.e, spot(h.e->box, h.e->side, h.at), moved[h.y]);
        else for (auto& h : v) h.e->front = spot(h.e->box, h.e->side, h.at);
    }
    if (back::any()) plugIn(live, moved);
    for (Yarn* y : live) {
        if (y->length <= 0) continue;
        const int m = moved[y];
        const double fit = y->span() + std::max(2.0, y->span() * .05);
        if (y->reel || (m & 7) == 3) y->length = fit;                 // both were moved: a tile, a cascade. It is tied again
        else if (y->slack() < 0 && (m & 4 || !(m & 3))) y->length = fit;
        else if (y->slack() < -.75) {                                 // pulled
            End& still = m & 1 ? y->b : y->a;
            const End& pulls = m & 1 ? y->a : y->b;
            TWindow* w = ww::deskFind(*g_app, still.id);
            if (arrange::isZoomed(w) || w->state & sfDragging) { y->length = fit; continue; }
            const double k = -y->slack() / y->span();
            const int dx = (int)std::lround((pulls.at.x - still.at.x) * k), dy = (int)std::lround((pulls.at.y - still.at.y) * k / 2);
            if (!dx && !dy) continue;
            TRect r = still.box;
            r.move(dx - pan::offset().x, dy - pan::offset().y);
            arrange::put(w, r);                                       // the next look finds it moved, so it pulls the one after it
            wake(*y);
        }
    }
}

// ---------------------------------------------------------------- how it hangs

void swing(Yarn& y) {
    const double behind = back::any() ? (back::turned(y.a.id) + back::turned(y.b.id)) / 2 : 0;
    const double seg = (y.length + behind * (3 + y.span() * .1)) / (kNodes - 1);          // a plug has a little to spare
    std::vector<double> light(kNodes, 1);                             // a node with a word on it is heavier
    for (auto& w : y.on) if (w.s > 0) {
        const int i = std::min(kNodes - 1, (int)std::lround(w.s / std::max(.1, seg)));
        light[i] = 1 / (1 / light[i] + y.width(w.text) * .12);
    }
    for (auto& f : y.feet) light[f.first] = 1 / (1 / light[f.first] + f.second);
    y.feet.clear();
    auto held = [&](int i) { return (i == 0 && y.heldA) || (i == kNodes - 1 && y.heldB); };
    double most = 0;
    for (int i = 0; i < kNodes; ++i) {
        Node& p = y.n[i];
        if (held(i)) {
            const P at = i ? y.b.at : y.a.at;
            p.x = p.wasX = at.x; p.y = p.wasY = at.y;
            continue;
        }
        double vx = (p.x - p.wasX) * .975, vy = (p.y - p.wasY) * .975;
        const double v = std::hypot(vx, vy);
        if (v > 5) { vx *= 5 / v; vy *= 5 / v; }
        p.wasX = p.x; p.wasY = p.y;
        p.x += vx; p.y += vy + kGravity * kStep * kStep;
    }
    for (int k = 0; k < 40; ++k) for (int j = 1; j < kNodes; ++j) {
        const int i = k % 2 ? kNodes - j : j;
        if (y.cut >= 0 && i == y.cut + 1) continue;
        Node &p = y.n[i - 1], &q = y.n[i];
        const double l = apart(p, q), wp = held(i - 1) ? 0 : light[i - 1], wq = held(i) ? 0 : light[i];
        if (l <= seg || wp + wq == 0) continue;                       // a string pulls, it does not push
        const double f = (l - seg) / l / (wp + wq);
        p.x += (q.x - p.x) * f * wp; p.y += (q.y - p.y) * f * wp;
        q.x -= (q.x - p.x) * f * wq; q.y -= (q.y - p.y) * f * wq;
    }
    for (auto& p : y.n) most = std::max(most, std::hypot(p.x - p.wasX, p.y - p.wasY));
    y.sleepy = most < .012 ? y.sleepy + kStep : 0;
}

// ---------------------------------------------------------------- what goes along it

std::vector<std::string> letters(const std::string& s) {
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size();) {
        size_t n = 1;
        while (i + n < s.size() && ((unsigned char)s[i + n] & 0xC0) == 0x80) ++n;
        out.push_back(s.substr(i, n));
        i += n;
    }
    return out;
}
std::string turned(std::string s, bool up) {
    for (char& c : s) if (up ? c >= 'a' && c <= 'z' : c >= 'A' && c <= 'Z') c ^= 32;
    return s;
}

bool knotNamed(const std::string& k) {
    return k == "shout" || k == "quiet" || k == "backwards" || k == "first" || k == "long" || (k.size() > 5 && k.compare(0, 5, "only:") == 0) ||
           (k.size() > 4 && k.compare(0, 4, "not:") == 0);
}
// False when the word does not get past the knot.
bool past(const std::string& knot, Word& w) {
    const auto has = [&](const std::string& part) { return turned(w.line->said, false).find(turned(part, false)) != std::string::npos; };
    if (knot == "shout") w.text = turned(w.text, true);
    else if (knot == "quiet") w.text = turned(w.text, false);
    else if (knot == "backwards") { auto l = letters(w.text); std::reverse(l.begin(), l.end()); w.text.clear(); for (auto& c : l) w.text += c; }
    else if (knot == "long") return strwidth(w.text.c_str()) > 4;
    else if (knot == "first") return w.place == 0;
    else if (knot.compare(0, 5, "only:") == 0) return has(knot.substr(5));
    else if (knot.compare(0, 4, "not:") == 0) return !has(knot.substr(4));
    return true;
}

void send(Yarn& y, const std::string& said, const std::vector<std::string>& path, bool beat = false) {
    if (beat && y.waiting.size() + (y.taut() ? 0 : y.on.size()) >= kMostBeats) { ++y.lost; return; }
    auto line = std::make_shared<Line>();
    line->beat = beat;
    line->said = said;
    line->path = path;
    std::vector<Word> words;
    std::istringstream in(said);
    for (Word w; in >> w.text; ++w.place) { w.line = line; words.push_back(w); }
    if (y.waiting.size() + words.size() > kMostWords) { y.lost += (long)words.size(); return; }
    line->left = (int)words.size();
    line->words.resize(words.size());
    if (y.b.side == kLeft || y.b.side == kTop) std::reverse(words.begin(), words.end());
    y.waiting.insert(y.waiting.end(), words.begin(), words.end());
    wake(y);
}
// Everything that window said, on to every string that leaves it, except to a window the line has been in.
void tell(const std::string& id, const std::string& said, std::vector<std::string> path, bool beat = false) {
    if (said.find_first_not_of(" \t") == std::string::npos) return;
    path.push_back(id);
    for (auto& y : g.yarns) if (y.cut < 0 && y.a.id == id && std::find(path.begin(), path.end(), y.b.id) == path.end()) send(y, said, path, beat);
}

bool machine(const std::string& type) { return type == "tr808" || type == "tracker" || type == "synth" || type == "tb303" || type == "ms20"; }
bool knobbed(const std::string& type) { return type == "tb303" || type == "ms20"; }
bool chat(const std::string& type) { return type == "wibwob" || type == "scramble" || type == "room_chat"; }

std::vector<std::string> textOf(const std::string& id) {
    TWindow* w = ww::deskFind(*g_app, id);
    std::string state, cls;
    std::vector<std::string> lines;
    bool model = false;
    if (!w || !ww::describeWindow(w, state, lines, model, cls) || !model) return {};
    return lines;
}

void arrive(Yarn& y, const Line& line) {
    std::string text;
    for (auto& w : line.words) if (!w.empty()) text += (text.empty() ? "" : " ") + w;
    if (text.empty()) return;                                         // a knot kept all of it
    const std::string id = y.b.id, type = typeOf(id);
    const auto run = [&](const char* name, const KV& kv) { ww::deskRun(*g_app, name, kv); };
    if (!y.deed.empty()) {
        std::string name;
        KV kv = ww::commandWords(y.deed, name);
        for (auto& p : kv) { const size_t i = p.second.find("{words}"); if (i != std::string::npos) p.second.replace(i, 7, text); }
        ww::deskRun(*g_app, name, kv);
        return;
    }
    Ear& ear = g.ears[id];
    ear.ours.push_back(text);
    if (ear.ours.size() > 200) ear.ours.pop_front();
    if (type == "text_editor" || type == "pour") {
        const auto there = textOf(id);
        const std::string put = (there.empty() || there.back().empty() ? "" : "\n") + text;      // on a line of its own
        if (type == "pour") run("pour_edit", {{"id", id}, {"put", put}});
        else run("send_text", {{"id", id}, {"content", put}, {"mode", "append"}});
    } else if (type == "terminal") run("terminal_write", {{"window_id", id}, {"text", text + (y.run ? "\n" : " ")}});
    else if (type == "figlet_text") run("figlet_set_text", {{"id", id}, {"text", text}});
    else if (type == "synth") {
        for (auto& w : line.words) if (sound::parseNote(w) >= 0) run("synth", {{"action", "note"}, {"id", id}, {"note", w}});
    } else if (knobbed(type)) {
        for (auto& w : line.words) { const int m = sound::parseNote(w); if (m >= 0) run(type.c_str(), {{"action", "note"}, {"id", id}, {"note", std::to_string(m)}, {"ms", "180"}}); }
    } else if (type == "wibwob") run("wibwob_ask", {{"text", text}});
    else if (type == "scramble") run("scramble_say", {{"text", text}});
    else run("window_title", {{"id", id}, {"title", text}});          // it holds no words, so it wears them
    if (type != "terminal" && type != "synth" && !knobbed(type) && !chat(type)) tell(id, text, line.path, line.beat); // those answer in their own words
}

// Which of the sockets at that end it is in.
int plugOf(const Yarn& y, bool out) {
    int i = 0;
    for (auto& o : g.yarns) { if (&o == &y) break; if (o.cut < 0 && (out ? o.a.id == y.a.id : o.b.id == y.b.id)) ++i; }
    return i;
}

// A word is at the end, or a knot has kept it (then came is false).
void done(Yarn& y, Word& w, bool came) {
    if (came) { w.line->words[w.place] = w.text; ++y.carried; back::lit(y.b.id, false, plugOf(y, false)); }
    else g.falls.push_back({w.text, y.at(w.s), 3, -14, y.ink, Clock::now()});
    if (--w.line->left <= 0) arrive(y, *w.line);
}

void along(Yarn& y, double dt) {
    const double total = y.total(), low = y.lowest();
    const bool runs = y.taut() || low > total - 3;
    const double hurry = std::min(8.0, 1 + y.waiting.size() / 20.0);
    const bool acrossA = y.a.side == kLeft || y.a.side == kRight, acrossB = y.b.side == kLeft || y.b.side == kRight;
    const auto fits = [&](P p, const std::string& w, P q, const std::string& v) {
        return std::floor(p.y / 2) != std::floor(q.y / 2) || std::fabs(p.x - q.x) >= (y.width(w) + y.width(v)) / 2.0 + 1;
    };
    for (size_t i = 0; i < y.on.size(); ++i) {
        Word& w = y.on[i];
        double to = w.s + (w.line->beat ? kQuick : kPace) * hurry * dt;
        const double hang = std::max(total * .25, std::min(total * .75, low));       // it may still be falling into place
        if (!runs && w.s <= hang + 8) to = w.s < hang ? std::min(to, hang) : w.s;   // one that is well past it goes on
        const auto free = [&](double s) {                             // not only of the one before it: a string that hangs has two sides
            const P p = y.at(s);
            for (size_t j = i; j-- > 0 && i - j <= 16;) if (!fits(p, w.text, y.at(y.on[j].s), y.on[j].text)) return false;
            return true;
        };
        if (!free(to)) to = free(w.s) ? w.s : w.s - 2 * kPace * dt;    // a string pulled straight has less room than it had: back a little
        if (to != w.s) y.sleepy = 0;
        w.s = to;
        while (w.knot < y.knots.size() && w.s >= total * (w.knot + 1) / (y.knots.size() + 1)) {
            if (past(y.knots[w.knot++], w)) continue;
            Word gone = w;
            y.on.erase(y.on.begin() + (long)i);
            done(y, gone, false);
            return;
        }
    }
    if (!y.on.empty()) {
        Word w = y.on.front();
        if (w.s >= total + (acrossB ? y.width(w.text) / 2.0 : 1)) { y.on.pop_front(); done(y, w, true); }
    }
    if (!y.waiting.empty()) {
        Word w = y.waiting.front();
        w.s = acrossA ? -y.width(w.text) / 2.0 - .5 : -1.5;
        if (y.on.empty() || (fits(y.at(w.s + .5), w.text, y.at(y.on.back().s), y.on.back().text) && y.on.back().s > w.s)) {
            y.on.push_back(w);
            y.waiting.pop_front();
            y.sleepy = 0;
        }
    }
}

// ---------------------------------------------------------------- what a window has said since

void jolt(Yarn& y, double where, double hard) {                       // where: 0 to 1 along it
    for (int i = 1; i < kNodes - 1; ++i) {
        const double t = i / (kNodes - 1.0), near = t < where ? t / std::max(.05, where) : (1 - t) / std::max(.05, 1 - where);
        y.n[i].wasY += near * hard;
    }
    wake(y);
}

void hearNew(const std::string& id, const std::string& line, Ear& ear, const std::string& type) {
    for (auto i = ear.ours.begin(); i != ear.ours.end(); ++i)
        if (*i == line || (chat(type) && line.find(*i) != std::string::npos)) { ear.ours.erase(i); return; }
    tell(id, line, {});
}

// What a machine has played since: the drum by its two letters, a note as C-4. The strings that leave it jump.
void hearBeats(const std::string& id) {
    Ear& ear = g.ears[id];
    const double now = sound::clockMs() + sound::leadMs();
    if (!ear.begun) { ear.begun = true; ear.heard = now; return; }
    for (auto& h : sound::ears().since(now, now - ear.heard)) {
        if (h.window != id || h.startMs <= ear.heard) continue;
        tell(id, h.midi >= 0 ? sound::noteName(h.midi) : h.voice, {}, true);
        for (auto& y : g.yarns) if (y.cut < 0 && y.a.id == id) {
            jolt(y, .15, h.midi >= 0 ? .2 : h.voice == "bd" ? .9 : h.voice == "sd" || h.voice == "cp" ? .6 : .1);
            back::lit(id, true, plugOf(y, true));
        }
    }
    ear.heard = now;
}

void listen(const std::string& id) {
    Ear& ear = g.ears[id];
    const std::string type = typeOf(id);
    std::vector<std::string> now = textOf(id);
    // The line somebody is still writing is not finished.
    if (auto* t = dynamic_cast<TWibWobTerminalWindow*>(ww::deskFind(*g_app, id))) now.resize((size_t)std::max(0, t->cursorRow()));
    else if ((type == "text_editor" || type == "pour") && !now.empty()) now.pop_back();
    if (!ear.begun) { ear.begun = true; ear.seen = ear.still = now; return; }
    if (now == ear.seen) { ear.still = now; return; }
    if (now != ear.still) { ear.still = now; ear.changed = Clock::now(); }
    const std::vector<std::string> was = ear.seen;
    const bool quiet = sinceMs(ear.changed) >= kQuietMs;
    size_t from = 0, to = now.size();
    const auto starts = [&](size_t k) { return was.size() - k <= now.size() && std::equal(was.begin() + (long)k, was.end(), now.begin()); };
    if (starts(0) && !chat(type)) from = was.size();                   // more, after what was there
    else if (type == "terminal") {                                     // it has scrolled
        size_t k = 1;
        while (k < was.size() && !starts(k)) ++k;
        from = was.size() - k;
        if (k == was.size()) from = 0;
    } else {                                                           // changed somewhere inside
        if (!quiet) return;
        size_t tail = 0;
        while (from < was.size() && from < now.size() && was[from] == now[from]) ++from;
        while (tail < was.size() - from && tail < now.size() - from && was[was.size() - 1 - tail] == now[now.size() - 1 - tail]) ++tail;
        to = now.size() - tail;
    }
    ear.seen = now;
    for (size_t i = from; i < to; ++i) hearNew(id, now[i], ear, type);
}

// ---------------------------------------------------------------- drawing

bool overBright(const TColorAttr& a) {
    TScreenCell c;
    TText::drawStr(TSpan<TScreenCell>(&c, 1), 0, " ", 0, a);
    TColorRGB rgb;
    if (!sprites::backgroundUnder(c, rgb)) return false;
    const uint32_t v = uint32_t(rgb);
    return (v >> 16 & 255) * 3 + (v >> 8 & 255) * 6 + (v & 255) > 1300;
}

void ink(int x, int y, const std::string& ch, int colour) { g_marks[y][x] = {ch, colour}; }

void drawString(const Yarn& y, int px, int py, int W, int H) {
    std::map<std::pair<int, int>, int> dots;
    static const int bit[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
    for (int i = 1; i < kNodes; ++i) {
        if (y.cut >= 0 && i == y.cut + 1) continue;
        const P a = y.n[i - 1], b = y.n[i];
        const int k = std::max(1, (int)std::ceil(apart(a, b) * 4));
        for (int j = 0; j <= k; ++j) {
            const double x = a.x + (b.x - a.x) * j / k - px, r = (a.y + (b.y - a.y) * j / k) / 2 - py;
            const int cx = (int)std::floor(x), cy = (int)std::floor(r);
            if (cx < 0 || cy < 0 || cx >= W || cy >= H) continue;
            dots[{cy, cx}] |= bit[std::min(3, (int)((r - cy) * 4))][std::min(1, (int)((x - cx) * 2))];
        }
    }
    for (auto& d : dots) {
        const int c = 0x2800 + d.second;
        const char u[4] = {(char)(0xE0 | c >> 12), (char)(0x80 | (c >> 6 & 63)), (char)(0x80 | (c & 63)), 0};
        ink(d.first.second, d.first.first, u, y.ink);
    }
}
// The arrow stands where the string goes in under its window, which on a slack one is not where it is tied.
void drawHead(const Yarn& y, int px, int py) {
    const TRect& r = y.b.box;
    const auto outside = [&](P p) { return p.x < r.a.x || p.x >= r.b.x || p.y < r.a.y * 2 || p.y >= r.b.y * 2; };
    P out = y.b.at;
    for (int i = kNodes - 1; i > 0 && !outside(out); --i)
        for (int k = 1; k <= 8 && !outside(out); ++k) out = {y.n[i].x + (y.n[i - 1].x - y.n[i].x) * k / 8, y.n[i].y + (y.n[i - 1].y - y.n[i].y) * k / 8};
    if (!outside(out)) return;
    int cx = (int)std::floor(out.x), cy = (int)std::floor(out.y / 2);
    const char* head = "▼";
    if (cy < r.a.y) head = "▼"; else if (cy >= r.b.y) head = "▲"; else if (cx < r.a.x) { head = "►"; cx = r.a.x - 1; } else { head = "◄"; cx = r.b.x; }
    ink(cx - px, cy - py, head, y.ink);
}
void drawWord(const std::string& text, P at, int colour, int px, int py) {
    int x = (int)std::lround(at.x - strwidth(text.c_str()) / 2.0) - px;
    const int row = (int)std::floor(at.y / 2) - py;
    const auto gap = [&](int cx) { auto m = g_marks[row].find(cx); if (m != g_marks[row].end() && (unsigned char)m->second.ch[0] == 0xE2) m->second.ch = " "; };
    gap(x - 1);
    for (auto& ch : letters(text)) {
        const int w = std::max(1, (int)strwidth(ch.c_str()));
        ink(x, row, ch, colour);
        for (int i = 1; i < w; ++i) ink(x + i, row, "", colour);
        x += w;
    }
    gap(x);
}

void over(int y, TScreenCell* row, int width) {
    const auto r = g_marks.find(y);
    if (r == g_marks.end()) return;
    for (auto& m : r->second) {
        const int x = m.first;
        if (x < 0 || x >= width || m.second.ch.empty()) continue;
        const int w = std::max(1, (int)strwidth(m.second.ch.c_str()));
        if (x + w > width) continue;
        TColorRGB paper;
        const TColorAttr was = row[x].attribute;
        TColor ground = !g_backs && sprites::backgroundUnder(row[x], paper) ? TColor(paper) : was.getBackground();
        int fg = m.second.ink;
        if (overBright(TColorAttr(TColor(ww::egaRGB(fg)), ground))) fg = fg >= 9 && fg < 15 ? fg - 8 : 0;
        TText::drawStr(TSpan<TScreenCell>(&row[x], w), 0, m.second.ch.c_str(), 0, TColorAttr(TColor(ww::egaRGB(fg)), ground));
    }
}

void draw() {
    TDeskTop* desk = TProgram::deskTop;
    if (!desk || !desk->background) return;
    const int px = pan::offset().x, py = pan::offset().y;
    g_marks.clear();
    const auto one = [&](const Yarn& y) { if (!y.n.empty()) drawString(y, px, py, desk->size.x, desk->size.y); };
    for (auto& y : g.yarns) one(y);
    for (auto& y : g.yarns) {
        if (y.cut >= 0) continue;
        const double total = y.total();
        for (size_t k = 0; k < y.knots.size(); ++k) {
            const P p = y.at(total * (k + 1) / (y.knots.size() + 1));
            ink((int)std::floor(p.x) - px, (int)std::floor(p.y / 2) - py, "◆", y.ink);
        }
        if (!back::any()) drawHead(y, px, py);
        for (auto& w : y.on) drawWord(w.text, y.at(w.s), 15, px, py);
    }
    for (auto& f : g.falls) drawWord(f.text, f.at, f.ink, px, py);
    if (g.loose) { one(*g.loose); ink((int)std::floor(g.loose->b.at.x) - px, (int)std::floor(g.loose->b.at.y / 2) - py, "○", 15); }
    g_drawn = !g_marks.empty();
    if (back::any()) return back::redraw();                           // it draws them itself, over the backs
    TWibWobBackground::over = g_drawn ? over : nullptr;
    desk->background->drawView();
    sprites::again();
}

// ---------------------------------------------------------------- hands on it

void pluck(Yarn& y, double where) {
    jolt(y, where, 1.6);
    sound::Note n;
    if (!sound::softPatch("drop", n.patch)) return;
    n.midi = std::max(36, std::min(96, (int)std::lround(118 - 12 * std::log2(std::max(4.0, y.length)) - (y.taut() ? 0 : 7))));
    n.vel = 80;
    n.durMs = y.taut() ? 260 : 90;                                    // a slack one is dull
    if (g.voice.window != y.a.id) g.voice.begin(y.a.id);
    g.voice.at(sound::clockMs(), n, "yarn", "pluck");
}

Yarn* under(P p, double& where) {                                     // the string at that place of the bare desk
    Yarn* best = nullptr;
    double near = 1.9;
    for (auto& y : g.yarns) {
        if (y.cut >= 0) continue;
        for (int i = 1; i < kNodes; ++i) for (int k = 0; k < 8; ++k) {
            const P q {y.n[i - 1].x + (y.n[i].x - y.n[i - 1].x) * k / 8, y.n[i - 1].y + (y.n[i].y - y.n[i - 1].y) * k / 8};
            const double d = apart(p, q);
            if (d < near) { near = d; best = &y; where = (i - 1 + k / 8.0) / (kNodes - 1); }
        }
    }
    return best;
}
TWindow* windowAt(TPoint desk) {
    for (TWindow* w : ww::deskWindows()) if ((w->state & sfVisible) && w->getBounds().contains(desk)) return w;
    return nullptr;
}

std::string follow(Yarn& y, bool toB) {
    const End& to = toB ? y.b : y.a;
    TWindow* w = ww::deskFind(*g_app, to.id);
    TRect r = to.box;
    r.move(-pan::offset().x, -pan::offset().y);
    pluck(y, toB ? .1 : .9);
    const TPoint desk = TProgram::deskTop->size;
    if (r.a.x < 0 || r.a.y < 0 || r.b.x > desk.x || r.b.y > desk.y) {
        g.ride.reset(new Ride);
        g.ride->yarn = y.id;
        g.ride->toB = toB;
        g.ride->from = {(double)pan::offset().x, (double)pan::offset().y};
        g.ride->since = Clock::now();
        g.ride->ms = std::min(2600.0, 500 + y.length * 7);
    } else if (w) w->select();
    return "ok " + to.id;
}
void rideOn() {
    if (!g.ride) return;
    Yarn* y = find(g.ride->yarn);
    if (!y) { g.ride.reset(); return; }
    const double t = std::min(1.0, sinceMs(g.ride->since) / g.ride->ms), e = smooth(t), total = y->total();
    const End& end = g.ride->toB ? y->b : y->a;
    P look = y->at(g.ride->toB ? total * e : total * (1 - e));
    const P home = middle(end.box);
    const double in = smooth((t - .6) / .4), out = smooth(t / .4);
    look = {look.x + (home.x - look.x) * in, look.y + (home.y - look.y) * in};
    const TPoint desk = TProgram::deskTop->size;
    const double x = look.x - desk.x / 2.0, r = look.y / 2 - desk.y / 2.0;
    pan::panTo((int)std::lround(g.ride->from.x + (x - g.ride->from.x) * out), (int)std::lround(g.ride->from.y + (r - g.ride->from.y) * out));
    g.dirty = true;
    if (t < 1) return;
    if (TWindow* w = ww::deskFind(*g_app, end.id)) w->select();
    g.ride.reset();
}

// ---------------------------------------------------------------- tying

Yarn* knot(const std::string& from, const std::string& to, std::string& err) {
    if (from == to) { err = "err a string has two ends: from= and to= are the same window"; return nullptr; }
    for (auto& id : {from, to}) if (!ww::deskFind(*g_app, id)) { err = "err no window " + id; return nullptr; }
    for (auto& y : g.yarns) if (y.cut < 0 && y.a.id == from && y.b.id == to)  return &y;
    static const int inks[] = {14, 11, 13, 10};
    g.yarns.emplace_back();
    Yarn& y = g.yarns.back();
    y.id = "y" + std::to_string(++g.made);
    y.a.id = from; y.b.id = to;
    y.ink = inks[g.inks++ % 4];
    tieUp();
    y.length = y.span() + std::max(2.0, y.span() * .05);
    y.straight();
    listen(from);                                                     // what it says already is not news
    return &y;
}

std::string knotsOf(const Yarn& y) { std::string s; for (auto& k : y.knots) s += (s.empty() ? "" : ",") + k; return s; }

// How tight it is as a knob goes, 0 to 100: a string with kLoose columns to spare is all the way down.
int tightness(const Yarn& y) { return (int)std::lround(100 * std::max(0.0, std::min(1.0, 1 - y.slack() / kLoose))); }
std::string turnKnob(const std::string& id, const std::string& knob, int value) {
    return ww::deskRun(*g_app, typeOf(id), {{"action", "set"}, {"id", id}, {knob, std::to_string(value)}});
}
void turnKnobs() {
    for (auto& y : g.yarns) {
        if (y.cut >= 0 || y.turn.empty()) continue;
        const int value = tightness(y);
        if (value == y.turned) continue;
        y.turned = value;
        turnKnob(knobbed(typeOf(y.a.id)) ? y.a.id : y.b.id, y.turn, value);
    }
}

std::string change(Yarn& y, const KV& kv) {
    const Params p(kv);
    if (p.has("knots")) {
        std::vector<std::string> knots;
        std::istringstream in(p.str("knots"));
        for (std::string k; std::getline(in, k, ',');) {
            if (k.empty()) continue;
            if (!knotNamed(k)) return "err a knot is shout, quiet, backwards, long, first, only:<words> or not:<words>, and not " + k;
            knots.push_back(k);
        }
        if (knots.size() > 6) return "err six knots at most";
        y.knots = knots;
        for (auto& w : y.on) w.knot = std::min(w.knot, knots.size());
    }
    if (p.has("colour")) {
        const int c = p.num("colour", -1);
        if (c < 0 || c > 15) return "err colour= is 0 to 15";
        y.ink = c;
    }
    if (p.has("len") && p.num("len") < 1) return "err len= is a number of columns, 1 or more";
    if (p.has("len")) y.length = std::max(y.span(), (double)p.num("len"));
    if (p.has("slack")) y.length = y.span() + std::max(0, p.num("slack"));
    if (p.has("by")) y.length = std::max(y.span() + 1, y.length + p.num("by"));
    if (p.has("reel")) y.reel = p.on("reel");
    if (p.has("run")) y.run = p.on("run");
    if (p.has("do")) y.deed = p.str("do");
    if (p.has("turn")) {
        const std::string knob = p.str("turn"), at = knobbed(typeOf(y.a.id)) ? y.a.id : knobbed(typeOf(y.b.id)) ? y.b.id : "";
        if (!knob.empty() && at.empty()) return "err turn= is a knob of a TB-303 or an MS-20, and this string is tied to neither";
        if (!knob.empty()) {
            const std::string said = turnKnob(at, knob, tightness(y));
            if (said.rfind("err", 0) == 0) return said;
        }
        y.turn = knob;
        y.turned = -1;
    }
    if (p.on("all")) for (auto& l : textOf(y.a.id)) if (l.find_first_not_of(" \t") != std::string::npos) send(y, l, {y.a.id});
    wake(y);
    return "";
}

std::string stateOf(const Yarn& y) {
    int hanging = 0;
    const double low = y.lowest();
    const bool runs = y.taut() || low > y.total() - 3;
    std::string words;
    for (auto& w : y.on) { ++hanging; words += (words.empty() ? "" : " ") + w.text; }
    std::ostringstream o;
    o << "{\"id\":\"" << y.id << "\",\"from\":\"" << y.a.id << "\",\"to\":\"" << y.b.id << "\",\"length\":" << std::lround(y.length) << ",\"apart\":" << std::lround(y.span())
      << ",\"slack\":" << std::lround(y.slack()) << ",\"carries\":" << (runs ? "true" : "false") << ",\"on_it\":" << hanging << ",\"words\":" << json_quote(ww::clipText(words, 200))
      << ",\"waiting\":" << y.waiting.size() << ",\"carried\":" << y.carried << ",\"lost\":" << y.lost << ",\"knots\":" << json_quote(knotsOf(y)) << ",\"colour\":" << y.ink
      << ",\"reel\":" << (y.reel ? "true" : "false") << ",\"run\":" << (y.run ? "true" : "false") << ",\"do\":" << json_quote(y.deed) << ",\"turn\":" << json_quote(y.turn) << "}";
    return o.str();
}

TWindow* front() { const auto w = arrange::windows(); return w.empty() ? nullptr : w.front(); }

void loosen(const std::string& id) {                                 // a string from there to the pointer
    g.loose.reset(new Yarn);
    Yarn& y = *g.loose;
    y.a.id = id;
    y.ink = 15;
    y.a.box = arrange::placeOf(ww::deskFind(*g_app, id)).normal;
    y.a.side = kBottom;
    y.a.at = spot(y.a.box, kBottom, middle(y.a.box).x);
    y.b.at = {y.a.at.x + 12, y.a.at.y + 6};
    y.length = 20;
    y.straight();
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    if (name.compare(0, 4, "yarn") != 0) return "";
    *handled = true;
    g_app = &app;
    const Params p(kv);
    if (name == "yarn_state") {
        std::string out = "{\"yarns\":[";
        bool first = true;
        for (auto& y : g.yarns) if (y.cut < 0) { out += (first ? "" : ",") + stateOf(y); first = false; }
        return out + "],\"loose\":" + (g.loose ? json_quote(g.loose->a.id) : "null") + "}";
    }
    if (name == "yarn_start") {
        TWindow* w = p.has("from") ? ww::deskFind(app, p.str("from")) : front();
        if (!w) return "err no window to tie it to";
        loosen(ww::deskIdOf(app, w));
        return "ok click the window it goes to";
    }
    if (name == "yarn_cut" && p.on("all")) {
        g.loose.reset();
        for (auto& y : g.yarns) part(y, kNodes / 2, true, true);
        return "ok";
    }
    Yarn* y = nullptr;
    if (p.has("id")) y = find(p.str("id"));
    else if (p.has("from") && p.has("to")) { for (auto& s : g.yarns) if (s.cut < 0 && s.a.id == p.str("from") && s.b.id == p.str("to")) y = &s; }
    else if (name == "yarn_follow") {
        const std::string id = p.has("from") ? p.str("from") : front() ? ww::deskIdOf(app, front()) : "";
        for (auto& s : g.yarns) if (!y && s.cut < 0 && s.a.id == id) y = &s;
        for (auto& s : g.yarns) if (!y && s.cut < 0 && s.b.id == id) y = &s;      // the end of the row: back the way it came
        if (y) return follow(*y, y->a.id == id);
        return "err no string at that window";
    }
    if (name == "yarn") {
        std::string err;
        const bool made = !y;
        if (!y && !p.has("id")) {
            if (!p.has("from") || !p.has("to")) return "err missing from/to (or id= of a string to change)";
            y = knot(p.str("from"), p.str("to"), err);
        }
        if (!y) return err.empty() ? "err no string " + p.str("id") : err;
        err = change(*y, kv);
        if (!err.empty()) { if (made) g.yarns.pop_back(); return err; }
        return stateOf(*y);
    }
    if (!y) return "err no such string: id=, or from= and to=";
    if (name == "yarn_cut") part(*y, kNodes / 2, true, true);
    else if (name == "yarn_send") {
        if (p.str("text").empty()) return "err missing text";
        for (auto& l : ww::splitText(p.str("text"))) send(*y, l, {y->a.id});
    } else if (name == "yarn_pluck") pluck(*y, .4);
    else if (name == "yarn_follow") return follow(*y, p.str("end", "to") != "from");
    else { *handled = false; return ""; }
    return "ok";
}

int freeSocket(const std::string& id) { return (int)std::count_if(g.yarns.begin(), g.yarns.end(), [&](const Yarn& y) { return y.cut < 0 && y.a.id == id; }); }

void tick(TWwdosApp& app) {
    g_app = &app;
    if (g.yarns.empty() && !g.loose && g.falls.empty() && !g_drawn) { g.last = Clock::now(); return; }
    const auto now = Clock::now();
    const double dt = std::min(.25, std::chrono::duration<double>(now - g.last).count());
    g.last = now;
    g.voice.tick(sound::clockMs());
    tieUp();
    rideOn();
    for (auto& y : g.yarns) if (y.cut < 0 && machine(typeOf(y.a.id))) hearBeats(y.a.id);
    if (sinceMs(g.looked) >= kLookMs) {
        g.looked = now;
        std::vector<std::string> from;
        for (auto& y : g.yarns) if (y.cut < 0 && std::find(from.begin(), from.end(), y.a.id) == from.end()) from.push_back(y.a.id);
        for (auto& id : from) if (!machine(typeOf(id))) listen(id);
        for (auto i = g.ears.begin(); i != g.ears.end();) i = std::find(from.begin(), from.end(), i->first) == from.end() ? g.ears.erase(i) : std::next(i);
    }
    bool move = g.dirty || !g.falls.empty() || g.loose;
    g.dirty = false;
    static TPoint pan {0, 0}, size {0, 0};
    const TPoint at = pan::offset(), desk = TProgram::deskTop->size;
    if (pan != at || size != desk) { pan = at; size = desk; move = true; }
    turnKnobs();
    g.due += dt;
    if (g.due < kStep) { g.dirty = move; return; }
    for (; g.due >= kStep; g.due -= kStep) {
        for (auto& y : g.yarns) {
            if (y.sleepy > .5 && y.on.empty() && y.waiting.empty()) continue;
            const bool asleep = y.sleepy > .5;
            if (y.cut < 0) along(y, kStep);
            if (asleep && y.sleepy > .5) continue;                    // words hang on it, and nothing stirs
            swing(y);
            move = true;
        }
        for (auto& f : g.falls) { f.vy += kGravity * kStep; f.at.x += f.vx * kStep; f.at.y += f.vy * kStep; }
        if (g.loose) {
            Yarn& y = *g.loose;
            y.b.at = g.mouse.x || g.mouse.y ? g.mouse : y.b.at;
            TRect box((int)y.b.at.x, (int)(y.b.at.y / 2), (int)y.b.at.x + 1, (int)(y.b.at.y / 2) + 1);
            Side none;
            if (TWindow* w = ww::deskFind(app, y.a.id)) y.a.box = arrange::placeOf(w).normal; else { g.loose.reset(); continue; }
            sides(y.a.box, box, y.a.side, none);
            y.a.at = spot(y.a.box, y.a.side, wants(y.a.box, y.a.side, y.b.at));
            if (back::any()) { const int n = freeSocket(y.a.id); back::socket(y.a.id, y.a.box, true, n, n, y.a.at.x, y.a.at.y); }
            y.length = std::max(8.0, y.span() * 1.12);
            swing(y);
        }
    }
    g.falls.remove_if([](const Fall& f) { return sinceMs(f.since) > kFallSeconds * 1000; });
    g.yarns.remove_if([](const Yarn& y) { return y.cut >= 0 && sinceMs(y.cutAt) > kFallSeconds * 1000; });
    if (move || (g_drawn && g.yarns.empty())) draw();
}

void letGo(const std::string& window) {                              // the loose end is let go over a window, or over none
    Yarn y = *g.loose;
    g.loose.reset();
    g.dirty = true;
    std::string err;
    Yarn* made = window.empty() ? nullptr : knot(y.a.id, window, err);
    if (!made) return;
    made->knots = y.knots;                                            // one that was unplugged is the same string still
    made->deed = y.deed;
    made->run = y.run;
    if (knobbed(typeOf(made->a.id)) || knobbed(typeOf(made->b.id))) made->turn = y.turn;
    if (y.ink != 15) made->ink = y.ink;
}

// The mouse behind the desk: a string is pulled out of a socket and put in another, and a back is moved. True when it was that.
bool behind(TEvent& e, TPoint where) {
    if (g.loose && e.what == evMouseUp) {
        if (apart(g.mouse, g.drag.from) > 3) letGo(back::socketAt(g.mouse.x, g.mouse.y).window);      // else a click, and it hangs on
        return true;
    }
    if (!g.drag.window.empty() && e.what & (evMouseUp | evMouseMove | evMouseAuto)) {
        TWindow* w = ww::deskFind(*g_app, g.drag.window);
        if (e.what == evMouseUp || !w) { g.drag.window.clear(); return true; }
        w->moveTo((short)(g.drag.was.x + std::lround(g.mouse.x - g.drag.from.x)), (short)(g.drag.was.y + std::lround((g.mouse.y - g.drag.from.y) / 2)));
        return true;
    }
    if (e.what != evMouseDown || !(e.mouse.buttons & mbLeftButton) || !TProgram::deskTop->getExtent().contains(where)) return false;
    const back::Hit h = back::socketAt(g.mouse.x, g.mouse.y);
    if (h.i < 0) return false;
    Yarn* in = nullptr;
    int i = 0;
    for (auto& y : g.yarns) if (y.cut < 0 && (h.out ? y.a.id : y.b.id) == h.window && i++ == h.i) in = &y;
    if (h.out ? in != nullptr : !in) return false;                    // the near end of a string stays where it is
    std::string id = h.window;
    Yarn was;
    if (in) { was = *in; id = was.a.id; g.yarns.remove_if([&](const Yarn& y) { return &y == in; }); }
    loosen(id);
    g.drag.from = g.mouse;
    if (in) { g.loose->knots = was.knots; g.loose->deed = was.deed; g.loose->run = was.run; g.loose->ink = was.ink; }
    return true;
}

void afterEvent(TWwdosApp& app, TEvent& e) {
    if (g.yarns.empty() && !g.loose && !back::any()) return;
    if (TheTopView && TheTopView != TProgram::application) return;    // a menu or a dialog has the desk
    TDeskTop* desk = TProgram::deskTop;
    if (g.loose && e.what == evKeyDown && e.keyDown.keyCode == kbEsc) { g.loose.reset(); g.dirty = true; e.what = evNothing; return; }
    if (!(e.what & (evMouse | evMouseWheel))) return;
    const TPoint where = desk->makeLocal(e.mouse.where);
    g.mouse = {where.x + pan::offset().x + .5, (where.y + pan::offset().y) * 2 + 1.0};
    if (g.loose && e.what == evMouseDown) {
        TWindow* w = windowAt(where);
        letGo(w ? ww::deskIdOf(app, w) : "");
        e.what = evNothing;
        return;
    }
    if (back::any() && behind(e, where)) { e.what = evNothing; return; }
    if (!(e.what & (evMouseDown | evMouseWheel)) || e.mouse.controlKeyState & (kbAltShift | kbCtrlShift) || !desk->getExtent().contains(where) ||
        (!back::any() && windowAt(where))) return;
    double at = 0;
    Yarn* y = under(g.mouse, at);
    if (!y) {
        TWindow* w = back::any() && e.what == evMouseDown ? windowAt(where) : nullptr;
        if (!w) return;
        w->select();                                                  // a back is taken anywhere to move it
        g.drag.window = ww::deskIdOf(app, w);
        g.drag.from = g.mouse;
        g.drag.was = w->origin;
        e.what = evNothing;
        return;
    }
    if (e.what == evMouseWheel) {
        const int by = e.mouse.wheel == mwUp || e.mouse.wheel == mwLeft ? -3 : 3;       // up takes it in, down lets it out
        y->length = std::max(y->span() + 1, y->length + by);
        wake(*y);
    } else if (e.mouse.buttons & mbRightButton) part(*y, std::max(1, std::min(kNodes - 2, (int)(at * (kNodes - 1)))), true, true);
    else if (e.mouse.eventFlags & meDoubleClick) {                    // to whichever end is further from here
        const P mid {pan::offset().x + desk->size.x / 2.0, pan::offset().y * 2.0 + desk->size.y};
        follow(*y, apart(middle(y->b.box), mid) >= apart(middle(y->a.box), mid));
    } else pluck(*y, at);
    e.what = evNothing;
}

// A saved desk: one yarn command a line. What a string runs is not saved: a file that somebody
// else made ties windows together and runs nothing.
std::string keepDesk() {
    std::ostringstream o;
    for (auto& y : g.yarns) if (y.cut < 0)
        o << ww::commandLine("yarn", {{"from", y.a.id}, {"to", y.b.id}, {"slack", std::to_string(std::lround(y.slack()))}, {"colour", std::to_string(y.ink)},
                                      {"reel", y.reel ? "1" : "0"}, {"knots", knotsOf(y)}, {"turn", y.turn}}) << "\n";
    return o.str();
}
void openDesk(TWwdosApp& app, const std::string& kept, const std::map<std::string, std::string>& ids) {
    g_app = &app;
    g.yarns.clear();
    g.ears.clear();
    g.loose.reset();
    std::istringstream in(kept);
    for (std::string l; std::getline(in, l);) {
        std::string name, err;
        KV kv = ww::commandWords(l, name);
        const auto a = ids.find(kv["from"]), b = ids.find(kv["to"]);
        if (name != "yarn" || a == ids.end() || b == ids.end()) continue;
        kv.erase("do"); kv.erase("run"); kv.erase("all");
        if (Yarn* y = knot(a->second, b->second, err)) {
            change(*y, kv);
            for (int i = 0; i < 400; ++i) swing(*y);
        }
    }
    g.dirty = true;
}

}  // namespace

namespace yarn {

std::vector<Plug> plugs(const std::string& window) {
    std::vector<Plug> out;
    for (auto& y : g.yarns) if (y.cut < 0 && y.a.id == window) out.push_back({y.id, y.b.id, true, y.ink});
    for (auto& y : g.yarns) if (y.cut < 0 && y.b.id == window) out.push_back({y.id, y.a.id, false, y.ink});
    return out;
}
double total(const std::string& id) { const Yarn* y = find(id); return y ? y->total() : 0; }
void at(const std::string& id, double s, double& x, double& y) { if (const Yarn* f = find(id)) { const P p = f->at(s); x = p.x; y = p.y; } }
void weigh(const std::string& id, double s, double kilos) {
    Yarn* y = find(id);
    if (!y) return;
    y->feet[std::max(1, std::min(kNodes - 2, (int)std::lround(s / std::max(1.0, y->total()) * (kNodes - 1))))] += kilos;
    wake(*y);
}
void row(int y, TScreenCell* cells, int width) { g_backs = true; over(y, cells, width); g_backs = false; }
void again() { for (auto& y : g.yarns) wake(y); g.dirty = true; }

}  // namespace yarn

WW_DESK_FEATURE(yarn) {
    f.commands = {
        {"yarn", "Tie a string from= one window to= another (docs/yarn.md): each line written in the first goes along it word by word into the second. It carries while it is tight; on a slack one the words hang in the middle. Optional len= or slack= columns, by= longer or shorter, reel=1 keeps it tight, knots=shout|quiet|backwards|long|first|only:<words>|not:<words> (a comma between), colour=0-15, all=1 sends what is there already, run=1 presses Enter in a terminal, do='<command with {words}>' instead of writing, turn=<knob> of the TB-303 or MS-20 at one end: tight is all the way up, 24 columns to spare all the way down. id= changes one", false},
        {"yarn_state", "Every string: its ends, length, slack, whether it carries, the words on it and waiting, and how many it has carried", false},
        {"yarn_cut", "Cut a string: id=, or from= and to=, or all=1. The words on it fall", false},
        {"yarn_send", "Put words on a string by hand: id= text=", false},
        {"yarn_pluck", "Pluck a string: id=. A long one is low, a slack one is dull", false},
        {"yarn_follow", "Go along a string to the window at its other end, over the desk if it is far: id= (end=from goes back), or from the window in front", false},
        {"yarn_start", "A loose string from the front window (or from=) that hangs from the pointer until a window is clicked", false},
    };
    f.exec = exec;
    f.says = [](const std::string& name, const KV& kv) -> std::string {
        if (name == "yarn_state") return "";
        const Params p(kv);
        return name + (p.has("from") ? " from=" + p.str("from") : "") + (p.has("to") ? " to=" + p.str("to") : "") + (p.has("id") ? " id=" + p.str("id") : "");
    };
    f.menu = {{"Tie a strin~g~ from here", "yarn_start"}, {"F~o~llow the string", "yarn_follow"}};
    f.start = [](TWwdosApp& app) { g_app = &app; };
    f.tick = tick;
    f.afterEvent = afterEvent;
    f.keepDesk = keepDesk;
    f.openDesk = openDesk;
}
