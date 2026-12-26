// Solid windows (docs/solid.md): a window that is moved, stretched or opened pushes the others along. They push the next
// ones, get narrower when the last one meets the edge of the desk, and grow back when there is room. One can be told to stay.
//
//   solid on=1|0                               for the whole desk
//   solid id=<w1,w2|all> stay=1|0 least=6      one that will not be pushed; how small it can be squeezed (0: not at all)
//   solid_state                                who is squeezed, who stays, who touches whom
//
// A push goes one way (right, left, down or up). For all four the sums are done as if it went right: Side turns a
// rectangle so that the push goes towards larger numbers.
#define Uses_TWindow
#define Uses_TDeskTop
#define Uses_TProgram
#include "solid.h"

#include "command_params.h"
#include "core/json_utils.h"
#include "desk_arrange.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "desk_mosh.h"
#include "desk_undo.h"

#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <vector>

namespace {

using KV = std::map<std::string, std::string>;
using Clock = ww::Clock;
const int kLeastWide = 12, kLeastHigh = 3;    // how small a window is squeezed unless told
const int kRestMs = 160, kGrowMs = 25;        // a squeezed window waits, then grows a cell each so many ms

struct Body {
    TRect seen;                 // where it was when everything was last settled
    int wide = 0, high = 0;     // its size before it was squeezed; 0 when it is not
    bool stay = false, gaveWay = false;
    int least = -1;             // -1: kLeastWide, kLeastHigh
    Clock::time_point pressed, grown;
    std::chrono::steady_clock::time_point pushed;
};
std::map<TWindow*, Body> g_bodies;
bool g_on = false;

int wideOf(const TRect& r) { return r.b.x - r.a.x; }
int highOf(const TRect& r) { return r.b.y - r.a.y; }
bool over(const TRect& p, const TRect& q) { return p.a.x < q.b.x && q.a.x < p.b.x && p.a.y < q.b.y && q.a.y < p.b.y; }

enum Way { Right, Left, Down, Up };
struct Side { int lo, hi, s0, s1; };           // along the push, and across it
Side turn(Way d, const TRect& r) {
    if (d == Right) return {r.a.x, r.b.x, r.a.y, r.b.y};
    if (d == Left) return {-r.b.x, -r.a.x, r.a.y, r.b.y};
    if (d == Down) return {r.a.y, r.b.y, r.a.x, r.b.x};
    return {-r.b.y, -r.a.y, r.a.x, r.b.x};
}
TRect back(Way d, const Side& s) {
    if (d == Right) return TRect(s.lo, s.s0, s.hi, s.s1);
    if (d == Left) return TRect(-s.hi, s.s0, -s.lo, s.s1);
    if (d == Down) return TRect(s.s0, s.lo, s.s1, s.hi);
    return TRect(s.s0, -s.hi, s.s1, -s.lo);
}
bool across(const Side& p, const Side& q) { return p.s0 < q.s1 && q.s0 < p.s1; }

// The windows as they are being settled. Nothing on the desk moves until the sums are done.
struct Crowd {
    std::vector<TWindow*> win;
    std::vector<TRect> at, was;
    std::vector<bool> fresh, pushed;
    bool gentle = false;                       // push, but squeeze nobody
    int n() const { return (int)win.size(); }

    int wall(Way d) const {
        const TPoint s = TProgram::deskTop->size;
        return d == Right ? s.x : d == Down ? s.y : 0;
    }
    int least(int i, Way d) const {
        const bool wide = d == Right || d == Left;
        const int now = wide ? wideOf(at[i]) : highOf(at[i]);
        if (gentle || !(win[i]->flags & wfGrow)) return now;
        const int told = g_bodies[win[i]].least;
        if (told == 0) return now;
        return std::min(now, told > 0 ? (wide ? told : std::min(told, kLeastHigh)) : wide ? kLeastWide : kLeastHigh);
    }
    // The furthest place the near edge of i can be pushed to, with everything behind it squeezed; far is how far its far
    // edge can go then.
    int reach(int i, Way d, int by, int* far = nullptr) const {
        const Side me = turn(d, at[i]);
        int lim = std::max(wall(d), me.hi);
        for (int k = 0; k < n(); ++k) {
            if (k == i || k == by) continue;
            const Side it = turn(d, at[k]);
            if (it.lo >= me.hi && across(it, me)) lim = std::min(lim, reach(k, d, by));
        }
        if (far) *far = lim;
        return g_bodies[win[i]].stay ? me.lo : std::max(me.lo, lim - least(i, d));
    }
    void push(int i, Way d, int lo, int by) {
        const Side me = turn(d, at[i]);
        if (lo <= me.lo) return;
        int far;
        lo = std::min(lo, reach(i, d, by, &far));
        if (lo <= me.lo) return;
        const int size = me.hi - me.lo;
        Side to = me;
        to.lo = lo;
        to.hi = std::min(lo + size, far);
        std::vector<int> behind;
        for (int k = 0; k < n(); ++k) {
            const Side it = turn(d, at[k]);
            if (k != i && k != by && it.lo >= me.hi && it.lo < to.hi && across(it, me)) behind.push_back(k);
        }
        at[i] = back(d, to);
        pushed[i] = true;
        if (to.hi - to.lo < size) {
            Body& b = g_bodies[win[i]];
            int& full = d == Right || d == Left ? b.wide : b.high;
            full = std::max(full, size);
        }
        for (int k : behind) push(k, d, to.hi, by);
    }
    // Which way m sends i: the way it came from the side, or for a window that was not there, the shortest way out.
    Way way(int m, int i) const {
        const TRect &a = at[m], &b = at[i];
        const int deep[4] = {a.b.x - b.a.x, b.b.x - a.a.x, a.b.y - b.a.y, b.b.y - a.a.y};
        bool can[4] = {true, true, true, true};
        if (!fresh[m] && !fresh[i]) {
            const TRect &p = was[m], &q = was[i];
            can[Right] = p.b.x <= q.a.x; can[Left] = q.b.x <= p.a.x; can[Down] = p.b.y <= q.a.y; can[Up] = q.b.y <= p.a.y;
        }
        int best = -1;
        double cost = 0;
        for (int d = 0; d < 4; ++d) {
            if (!can[d]) continue;
            const int room = reach(i, (Way)d, m) - turn((Way)d, b).lo;
            double c = deep[d] * (d >= Down ? 2.0 : 1.0);          // a row is about two columns high
            if (fresh[m]) c += 100.0 * std::max(0, deep[d] - room);
            if (best < 0 || c < cost) { best = d; cost = c; }
        }
        return best < 0 ? Right : (Way)best;
    }
    bool clash(int p, int q) const {                                      // one over the other, and not since before
        return p != q && over(at[p], at[q]) && (fresh[p] || fresh[q] || !over(was[p], was[q]));
    }
    bool clashes(int m) const {
        for (int i = 0; i < n(); ++i) if (clash(m, i)) return true;
        return false;
    }
    void meet(int m, int i) {
        const Way d = way(m, i);
        const Side it = turn(d, at[i]);
        Side me = turn(d, at[m]);
        const int far = reach(i, d, m);
        if (!fresh[m] && me.hi > far) {
            // No further. One that was stretched stops growing; one that was moved stops moving.
            const Side then = turn(d, was[m]);
            me.lo = std::min(me.lo, far - std::min(me.hi - me.lo, then.hi - then.lo));
            me.hi = far;
            at[m] = back(d, me);
        }
        if (me.hi > it.lo) push(i, d, me.hi, m);
    }
    void makeRoom(int m) {
        const std::vector<TRect> before = at;
        const std::vector<bool> had = pushed;
        for (int round = 0; round < 4 && clashes(m); ++round)              // held back, it can meet another
            for (int i = 0; i < n(); ++i) if (clash(m, i)) meet(m, i);
        if (fresh[m] || !clashes(m)) return;
        at = before;                                                      // no way through: it stays where it was
        pushed = had;
        at[m] = was[m];
    }
};

bool working() { return g_on && TProgram::deskTop && !deskmosh::on(); }

// Forgets the closed and meets the new. True when a window is not where it was.
bool look(Crowd& c) {
    c.win = arrange::windows();
    c.win.erase(std::remove_if(c.win.begin(), c.win.end(), [](TWindow* w) { return arrange::isZoomed(w); }), c.win.end());
    const std::set<TWindow*> open(c.win.begin(), c.win.end());
    for (auto i = g_bodies.begin(); i != g_bodies.end();) i = open.count(i->first) ? std::next(i) : g_bodies.erase(i);
    bool changed = false;
    for (TWindow* w : c.win) {
        const TRect r = w->getBounds();
        const bool fresh = !g_bodies.count(w);
        Body& b = g_bodies[w];
        if (fresh) b.seen = r;
        c.at.push_back(r);
        c.was.push_back(b.seen);
        c.fresh.push_back(fresh);
        c.pushed.push_back(false);
        changed = changed || fresh || !(b.seen == r);
    }
    return changed;
}

void apply(Crowd& c) {
    for (int i = 0; i < c.n(); ++i) {
        Body& b = g_bodies[c.win[i]];
        if (!(c.at[i] == c.win[i]->getBounds())) arrange::put(c.win[i], c.at[i]);
        if (c.pushed[i]) { b.pressed = ww::handsNow(); b.pushed = std::chrono::steady_clock::now(); b.gaveWay = true; }
        b.seen = c.win[i]->getBounds();
    }
}

void growBack(Crowd& c) {
    const auto now = ww::handsNow();
    c.gentle = true;
    // One cell more on that side, if nothing is there or what is there can move over.
    auto grow = [&](int i, Way d) {
        Side me = turn(d, c.at[i]);
        if (me.hi + 1 > c.wall(d)) return false;
        std::vector<int> next;
        for (int k = 0; k < c.n(); ++k) {
            const Side it = turn(d, c.at[k]);
            if (k == i || it.lo != me.hi || !across(it, me)) continue;
            if (c.reach(k, d, i) <= it.lo) return false;
            next.push_back(k);
        }
        ++me.hi;
        for (int k : next) c.push(k, d, me.hi, i);
        c.at[i] = back(d, me);
        return true;
    };
    bool any = false;
    for (int i = 0; i < c.n(); ++i) {
        Body& b = g_bodies[c.win[i]];
        if ((!b.wide && !b.high) || (c.win[i]->state & sfDragging)) continue;
        const auto since = [&](Clock::time_point t) { return std::chrono::duration<double, std::milli>(now - t).count(); };
        if (since(b.pressed) < kRestMs || since(b.grown) < kGrowMs) continue;
        b.grown = now;
        if (b.wide > wideOf(c.at[i]) && (grow(i, Right) || grow(i, Left))) any = true;
        if (b.high > highOf(c.at[i]) && (grow(i, Down) || grow(i, Up))) any = true;
        if (wideOf(c.at[i]) >= b.wide) b.wide = 0;
        if (highOf(c.at[i]) >= b.high) b.high = 0;
    }
    std::fill(c.pushed.begin(), c.pushed.end(), false);      // moving over for a neighbour is no squeeze to rest from
    if (any) apply(c);
}

std::string state(TWwdosApp& app) {
    std::ostringstream o;
    o << "{\"on\":" << (g_on ? "true" : "false") << ",\"windows\":[";
    bool first = true;
    const auto wins = arrange::windows();
    for (TWindow* w : wins) {
        const auto had = g_bodies.find(w);
        const Body b = had == g_bodies.end() ? Body() : had->second;
        const TRect r = w->getBounds();
        o << (first ? "" : ",") << "{\"id\":" << json_quote(ww::deskIdOf(app, w)) << ",\"x\":" << r.a.x << ",\"y\":" << r.a.y << ",\"w\":" << wideOf(r)
          << ",\"h\":" << highOf(r) << ",\"full_w\":" << std::max(b.wide, wideOf(r)) << ",\"full_h\":" << std::max(b.high, highOf(r))
          << ",\"stay\":" << (b.stay ? "true" : "false") << ",\"touches\":[";
        bool one = true;
        TRect wider = r, taller = r;
        --wider.a.x; ++wider.b.x; --taller.a.y; ++taller.b.y;
        for (TWindow* k : wins)
            if (k != w && (over(wider, k->getBounds()) || over(taller, k->getBounds()))) { o << (one ? "" : ",") << json_quote(ww::deskIdOf(app, k)); one = false; }
        o << "]}";
        first = false;
    }
    o << "]}";
    return o.str();
}

std::string command(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    if (kv.empty()) return state(app);
    if (!p.has("on") && !p.has("id")) return "err missing on or id";
    std::vector<TWindow*> wins;
    if (p.has("id")) {
        if (!p.has("stay") && !p.has("least")) return "err missing stay or least";
        if (p.has("least") && p.num("least") < 0) return "err least is a number of columns, 0 for one that is never squeezed";
        if (p.str("id") == "all") wins = arrange::windows();
        else {
            std::stringstream in(p.str("id"));
            for (std::string id; std::getline(in, id, ',');) {
                TWindow* w = arrange::find(id);
                if (!w) return "err no window " + id;
                wins.push_back(w);
            }
        }
    }
    if (p.has("on")) {
        const bool on = p.on("on");
        if (on && !g_on) g_bodies.clear();
        g_on = on;
        if (on) { Crowd c; look(c); apply(c); }          // those that overlap now are left as they are
    }
    for (TWindow* w : wins) {
        if (!g_on) return "err windows are not solid: solid on=1 first";
        if (!g_bodies.count(w)) solid::settle();
        if (!g_bodies.count(w)) continue;                // zoomed: it has the whole desk
        if (p.has("stay")) g_bodies[w].stay = p.on("stay");
        if (p.has("least")) g_bodies[w].least = p.num("least");
    }
    return "ok";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    if (name == "solid") return command(app, kv);
    if (name == "solid_state") return state(app);
    if (name == "solid_turn") return command(app, {{"on", g_on ? "0" : "1"}});
    *handled = false;
    return "";
}

}  // namespace

namespace solid {

void settle(bool byHand) {
    if (!working()) return;
    Crowd c;
    if (!look(c)) { growBack(c); return; }
    std::vector<int> movers;
    int fresh = 0;
    for (int i = 0; i < c.n(); ++i) {
        if (c.fresh[i]) ++fresh;
        if (c.fresh[i] || !(c.at[i] == c.was[i])) movers.push_back(i);
        if (!c.fresh[i] && (wideOf(c.at[i]) != wideOf(c.was[i]) || highOf(c.at[i]) != highOf(c.was[i]))) {
            Body& b = g_bodies[c.win[i]];                // somebody gave it a size, and that is its size
            b.wide = b.high = 0;
        }
    }
    // Everybody at once is a tile, a cascade, an undo or a pan: an arrangement, and it is kept.
    if (arrange::windows().size() < 3 || (int)movers.size() < c.n() || fresh) {
        for (int m : movers) c.makeRoom(m);
        for (int m = 0; m < c.n(); ++m)
            if (!fresh && c.clashes(m)) { c.at = c.was; std::fill(c.pushed.begin(), c.pushed.end(), false); break; }
    }
    if (std::find(c.pushed.begin(), c.pushed.end(), true) == c.pushed.end()) { apply(c); return; }
    // What is pushed is moved by whoever moved the window that pushes.
    if (byHand) resident::settle();
    else { resident::WhoScope desk(resident::Who{"app", resident::Source::App}); resident::settle(); }
    const std::string id = resident::hooks().idOf ? resident::hooks().idOf(c.win[movers.front()]) : "";
    resident::WhoScope by(arrange::changerOf(id, {"moved ", "resized ", "opened "}));
    apply(c);
    resident::settle();
}

bool pushedLately(const std::string& id) {
    TWindow* w = g_on ? arrange::find(id) : nullptr;
    const auto had = g_bodies.find(w);
    return w && had != g_bodies.end() && std::chrono::steady_clock::now() - had->second.pushed < std::chrono::seconds(1);
}

bool gaveWay(TWindow* w) {
    const auto had = g_bodies.find(w);
    if (!g_on || had == g_bodies.end() || !had->second.gaveWay) return false;
    had->second.gaveWay = false;
    return true;
}

}  // namespace solid

WW_DESK_FEATURE(solid) {
    f.commands = {
        {"solid", "Windows are solid: one that is moved, stretched or opened pushes the others along, and they get narrower at the edge of the desk and grow back later. on=1|0 for the desk; id=<w1,w2|all> stay=1 for one that will not be pushed, least=<columns> for how narrow it can get (0: never narrower)", false},
        {"solid_state", "Whether windows are solid, and for each its size, its full size when it is squeezed, whether it stays, and which windows it touches", false},
        {"solid_turn", "Solid windows on, or off again", false},
    };
    f.exec = exec;
    f.tick = [](TWwdosApp&) { solid::settle(); };
    f.afterEvent = [](TWwdosApp&, TEvent&) { solid::settle(true); };
    f.menu = {{"So~l~id windows", "solid_turn"}};
}
