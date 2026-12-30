// Windows that travel instead of jumping, windows rolled up to their title bar, and a pointer a script can move.
// docs/desk-glide.md.
//
//   glide id=|all [x= y= w= h= by_x= by_y=] [ms= ease= arc= delay=]      one window, or all of them, to a place
//   glide line="cascade" [ms= ease= arc= stagger=]                       whatever that command does to where windows stand
//   roll id=|all [on=0|1] [ms=]                                          up to the title bar, and down again
//   pointer [x= y= | to=<window> at=] [ms=] [do=] [name= text= show=]    a hand on the desk that travels and clicks
//
// All of it runs on the desk's own clock (desk_clock.h), so it can be slowed, stopped and stepped.
#define Uses_TFrame
#define Uses_TWindow
#define Uses_TDeskTop
#define Uses_TProgram
#define Uses_TEvent
#include "desk_clock.h"

#include "command_params.h"
#include "desk_arrange.h"
#include "desk_feature.h"
#include "desk_sprites.h"
#include "desk_undo.h"
#include "desk_windows.h"
#include "resident_input.h"
#include "app_api.h"
#include "core/json_utils.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>

namespace {

using KV = std::map<std::string, std::string>;
using Clock = ww::Clock;
const int kDefaultMs = 450, kMostMs = 600000;

double ease(const std::string& how, double t) {
    if (how == "linear") return t;
    if (how == "in") return t * t * t;
    if (how == "out") return 1 - std::pow(1 - t, 3);
    if (how == "over") { const double c = 1.70158, u = t - 1; return 1 + (c + 1) * u * u * u + c * u * u; }   // past it, and back
    if (how == "drop") {                                                                                     // falls, and bounces twice
        const double n = 7.5625, d = 2.75;
        if (t < 1 / d) return n * t * t;
        if (t < 2 / d) { t -= 1.5 / d; return n * t * t + 0.75; }
        if (t < 2.5 / d) { t -= 2.25 / d; return n * t * t + 0.9375; }
        t -= 2.625 / d;
        return n * t * t + 0.984375;
    }
    return t < 0.5 ? 4 * t * t * t : 1 - std::pow(-2 * t + 2, 3) / 2;                                         // slow at both ends
}
bool easeNamed(const std::string& n) { return n.empty() || n == "both" || n == "linear" || n == "in" || n == "out" || n == "over" || n == "drop"; }

double sinceMs(Clock::time_point t) { return std::chrono::duration<double, std::milli>(ww::handsNow() - t).count(); }

// ---------------------------------------------------------------- windows on their way

struct Way {
    TRect from, to;
    Clock::time_point start;
    double ms = 0, arc = 0;
    std::string how;
    bool roll = false;               // only the height changes, and what is inside keeps its place
    double at[4] = {0, 0, 0, 0};     // x y w h now, between cells
};
std::map<TWindow*, Way> g_ways;

struct Rolled { int height; TView* shade; std::vector<std::pair<TView*, ushort>> grow; };
std::map<TWindow*, Rolled> g_rolled;

// A window one row high has its bottom edge where its title was. This stands in front and draws the title again.
class TShade : public TFrame {
public:
    TShade(const TRect& r) : TFrame(r) { growMode = gfGrowHiX; eventMask |= evMouseDown; }
    void draw() override {
        size.y = 2;                  // the frame draws a first and a last row; the window cuts the last away
        TFrame::draw();
        size.y = 1;
    }
    TColorAttr mapColor(uchar index) noexcept override {      // as the frame it stands in for
        auto* w = (TWindow*) owner;
        return w && w->frame && w->frame != this ? w->frame->mapColor(index) : TFrame::mapColor(index);
    }
};

bool inDesk(TWindow* w) {
    for (TWindow* k : arrange::windows()) if (k == w) return true;
    return false;
}
void forgetClosed() {
    std::set<TWindow*> open;
    for (TWindow* w : arrange::windows()) open.insert(w);
    for (auto i = g_ways.begin(); i != g_ways.end();) i = open.count(i->first) ? std::next(i) : g_ways.erase(i);
    for (auto i = g_rolled.begin(); i != g_rolled.end();) i = open.count(i->first) ? std::next(i) : g_rolled.erase(i);
}

void unroll(TWindow* w) {
    auto r = g_rolled.find(w);
    if (r == g_rolled.end()) return;
    if (r->second.shade) w->destroy(r->second.shade);
    for (auto& g : r->second.grow) g.first->growMode = g.second;
    g_rolled.erase(r);
    w->redraw();
}

// A camera that travels, and windows on their way while it does (or while anybody pans): their way moves with the ground.
struct Camera { double x0, y0, x1, y1, ms; Clock::time_point start; std::string how; bool on = false; } g_camera;
TPoint g_panned{0, 0};
void withPan() {
    const TPoint now{api_pan_x(), api_pan_y()}, by{now.x - g_panned.x, now.y - g_panned.y};
    g_panned = now;
    if (by.x || by.y) for (auto& k : g_ways) { k.second.from.move(-by.x, -by.y); k.second.to.move(-by.x, -by.y); k.second.at[0] -= by.x; k.second.at[1] -= by.y; }
}
void ride() {
    if (!g_camera.on) return;
    const double t = g_camera.ms <= 0 ? 1 : std::max(0., std::min(1., sinceMs(g_camera.start) / g_camera.ms)), e = ease(g_camera.how, t);
    if (t >= 1) g_camera.on = false;
    const int x = (int)std::lround(g_camera.x0 + (g_camera.x1 - g_camera.x0) * e), y = (int)std::lround(g_camera.y0 + (g_camera.y1 - g_camera.y0) * e);
    if (x != api_pan_x() || y != api_pan_y()) api_pan_to(x, y);
}

void setOut(TWindow* w, const TRect& to, double ms, double delay, double arc, const std::string& how, bool roll = false) {
    withPan();
    Way y;
    y.from = w->getBounds();
    y.to = to;
    y.start = ww::handsNow() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double, std::milli>(delay));
    y.ms = std::max(ms, 0.0);
    y.arc = arc;
    y.how = how;
    y.roll = roll;
    deskundo::setOff();
    y.at[0] = y.from.a.x; y.at[1] = y.from.a.y; y.at[2] = y.from.b.x - y.from.a.x; y.at[3] = y.from.b.y - y.from.a.y;
    g_ways[w] = y;
}

void arrive(TWindow* w, const Way& y) {
    if (!y.roll) return;
    if (y.to.b.y - y.to.a.y > 1) { unroll(w); return; }
    Rolled& r = g_rolled[w];
    if (!r.shade) {
        r.shade = new TShade(TRect(0, 0, w->size.x, 1));
        w->insert(r.shade);
        r.shade->setState(sfActive, (w->state & sfActive) ? True : False);
        w->redraw();
    }
}

bool carried();       // a pointer has hold of a window

void travel() {
    withPan();
    if (g_ways.empty()) { if (!carried()) deskundo::arrived(); return; }     // the last on its way was closed
    forgetClosed();
    std::vector<TWindow*> there;
    for (auto& k : g_ways) {
        TWindow* w = k.first;
        Way& y = k.second;
        const double gone = sinceMs(y.start);
        if (gone < 0) continue;
        const double t = y.ms <= 0 ? 1 : std::min(1.0, gone / y.ms), e = ease(y.how, t);
        const double a[4] = {(double)y.from.a.x, (double)y.from.a.y, (double)(y.from.b.x - y.from.a.x), (double)(y.from.b.y - y.from.a.y)};
        const double b[4] = {(double)y.to.a.x, (double)y.to.a.y, (double)(y.to.b.x - y.to.a.x), (double)(y.to.b.y - y.to.a.y)};
        for (int i = 0; i < 4; ++i) y.at[i] = a[i] + (b[i] - a[i]) * e;
        y.at[1] -= y.arc * 4 * t * (1 - t);
        const int x = (int)std::lround(y.at[0]), top = (int)std::lround(y.at[1]);
        // The far edge is a place of its own: one that is the same at both ends stands still on the way.
        auto size = [&](int i, int from) {
            if (a[i + 2] == b[i + 2]) return (int)b[i + 2];
            const double far = a[i] + a[i + 2] == b[i] + b[i + 2] && (i == 0 || !y.arc) ? b[i] + b[i + 2] : y.at[i] + y.at[i + 2];
            return std::max(1, (int)std::lround(far) - from);
        };
        const int wide = size(0, x), high = size(1, top);
        arrange::put(w, TRect(x, top, x + wide, top + high));
        if (t >= 1) there.push_back(w);
    }
    for (TWindow* w : there) {
        const Way y = g_ways[w];
        g_ways.erase(w);
        arrive(w, y);
    }
    if (g_ways.empty() && !carried()) deskundo::arrived();
    sprites::layout();                                       // what stands on a window is never a frame behind it
}

// ---------------------------------------------------------------- pointers

struct Pointer {
    double x = 0, y = 0, fromX = 0, fromY = 0, toX = 0, toY = 0, ms = 0;
    Clock::time_point start;
    Clock::time_point sent;          // when it was last sent on with no ms
    bool moving = false, shown = false, follows = false;
    std::string then, how, over;     // what it does on arrival, and to which window
    std::string held;                // the window it has by the title bar
    int holdX = 0, holdY = 0;
};
std::map<std::string, Pointer> g_pointers;
bool carried() {
    for (auto& k : g_pointers) if (!k.second.held.empty()) return true;
    return false;
}
void setDown(Pointer& p) {
    p.held.clear();
    if (g_ways.empty() && !carried()) deskundo::arrived();
}
const char* const kArrow = "|\\\n|\"\\";

void drawPointer(const std::string& name, Pointer& p, KV more = {}) {
    more["name"] = name;
    more["x"] = std::to_string((int)std::lround(p.x));
    more["y"] = std::to_string((int)std::lround(p.y));
    if (!p.shown) {
        const KV first = {{"win", ""}, {"air", "2"}, {"front", "1"}, {"text", kArrow}, {"fg", "15"}};
        for (auto& f : first) if (!more.count(f.first)) more.insert(f);
        p.shown = true;
    }
    sprites::command("sprite", more);
}

TWindow* windowAt(int x, int y) {
    for (TWindow* w : arrange::windows()) if (w->getBounds().contains(TPoint{x, y})) return w;
    return nullptr;
}

std::string act(TWwdosApp& app, Pointer& p) {
    const std::string what = p.then;
    p.then.clear();
    const int x = (int)std::lround(p.x), y = (int)std::lround(p.y);
    if (what.empty()) return "ok";
    if (what == "up") { setDown(p); return "ok"; }
    TWindow* w = windowAt(x, y);
    const std::string id = w ? ww::deskIdOf(app, w) : "";
    if (what == "down") {
        if (!w) return "err there is no window at " + std::to_string(x) + " " + std::to_string(y) + " to take hold of; to=WINDOW at=title finds one";
        ww::deskRun(app, "focus_window", {{"id", id}});
        g_ways.erase(w);
        deskundo::capture();
        deskundo::setOff();
        p.held = id;
        p.holdX = x - w->origin.x;
        p.holdY = y - w->origin.y;
        return "ok it has hold of " + id;
    }
    KV kv = {{"action", what == "double" ? "double" : "click"}, {"x", std::to_string(x)}, {"y", std::to_string(y)}};
    if (what == "right") kv["button"] = "right";
    if (w) { ww::deskRun(app, "focus_window", {{"id", id}}); kv["id"] = id; }
    const std::string said = ww::deskRun(app, "resident_mouse", kv);
    if (!ww::clockRate()) resident::deliverNow();            // a film: the click is on this frame
    return said;
}

void point(TWwdosApp& app, const std::string& one = "", std::string* said = nullptr) {      // all, or one, and what came of it
    for (auto& k : g_pointers) {
        if (said && k.first != one) continue;
        Pointer& p = k.second;
        if (!p.moving) continue;
        const double t = p.ms <= 0 ? 1 : std::min(1.0, sinceMs(p.start) / p.ms), e = ease(p.how, t);
        p.x = p.fromX + (p.toX - p.fromX) * e;
        p.y = p.fromY + (p.toY - p.fromY) * e;
        if (t >= 1) p.moving = false;
        if (!p.held.empty()) {
            TWindow* w = ww::deskFind(app, p.held);
            if (w) { const int x = (int)std::lround(p.x) - p.holdX, y = (int)std::lround(p.y) - p.holdY; arrange::put(w, TRect(x, y, x + w->size.x, y + w->size.y)); }
            else setDown(p);
        }
        drawPointer(k.first, p);
        if (!p.moving) { const std::string r = act(app, p); if (said) *said = r; }
    }
}

// ---------------------------------------------------------------- commands

std::vector<TWindow*> named(TWwdosApp& app, const std::string& ids, std::string& err) {
    if (ids == "all" || ids.empty()) return arrange::windows();
    std::vector<TWindow*> out;
    std::stringstream in(ids);
    for (std::string id; std::getline(in, id, ',');) {
        TWindow* w = ww::deskFind(app, id);
        if (!w || !inDesk(w)) { err = "err no window " + id; return {}; }
        out.push_back(w);
    }
    return out;
}

bool timing(const Params& p, double& ms, double& arc, double& delay, std::string& how, std::string& err) {
    ms = p.num("ms", kDefaultMs);
    arc = std::atof(p.str("arc", "0").c_str());
    delay = p.num("delay", 0);
    how = p.str("ease");
    if (ms < 0 || ms > kMostMs || delay < 0 || delay > kMostMs) err = "err ms and delay go from 0 to 600000";
    else if (!easeNamed(how)) err = "err ease is both, linear, in, out, over or drop";
    return err.empty();
}

std::string glide(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    double ms, arc, delay;
    std::string how, err;
    if (!timing(p, ms, arc, delay, how, err)) return err;
    const int stagger = p.num("stagger", 0);
    forgetClosed();
    deskundo::capture();
    if (kv.count("line")) {
        // Let the command do it, see where everybody went, put them back, and send them.
        std::map<TWindow*, TRect> before;
        std::map<TWindow*, Way> under;                       // a window the command leaves alone goes on with its own way
        for (TWindow* w : arrange::windows()) {
            if (g_rolled.count(w)) continue;
            auto y = g_ways.find(w);
            before[w] = w->getBounds();
            if (y != g_ways.end()) { under[w] = y->second; g_ways.erase(y); }
        }
        TProgram::deskTop->lock();
        std::string name;
        const KV words = ww::commandWords(p.str("line"), name);
        const std::string said = name == "glide" ? "err a glide cannot carry a glide" : ww::deskRun(app, name, words);
        int n = 0;
        if (said.compare(0, 3, "err") != 0) {
            auto wins = arrange::windows();
            std::reverse(wins.begin(), wins.end());          // the one at the back leaves first
            for (TWindow* w : wins) {
                auto b = before.find(w);
                if (b == before.end() || b->second == w->getBounds()) continue;
                TRect to = w->getBounds();
                if (auto y = under.find(w); y != under.end() && !y->second.roll) {      // on its way: what the command left alone still gets there
                    const TPoint size = to.b - to.a, had = b->second.b - b->second.a;
                    if (to.a == b->second.a) to.a = y->second.to.a;
                    to.b = to.a + (size == had ? y->second.to.b - y->second.to.a : size);
                }
                arrange::put(w, b->second);
                setOut(w, to, ms, delay + stagger * n++, arc, how);
            }
        }
        for (TWindow* w : arrange::windows()) {              // also when the command was refused
            auto y = under.find(w);
            if (y != under.end() && !g_ways.count(w) && w->getBounds() == before[w]) g_ways[w] = y->second;
        }
        TProgram::deskTop->unlock();
        if (said.compare(0, 3, "err") == 0) return said;
        return "{\"ok\":true,\"moving\":" + std::to_string(n) + "}";
    }
    if (p.str("id").empty()) return "err missing id or line";
    int n = 0;
    for (TWindow* w : named(app, p.str("id"), err)) {
        if (g_rolled.count(w) && (kv.count("h") || kv.count("height"))) continue;
        const TRect r = w->getBounds();
        const int x = p.num("x", r.a.x) + p.num("by_x", 0), y = p.num("y", r.a.y) + p.num("by_y", 0);
        const int wide = std::max(1, p.num("w", p.num("width", r.b.x - r.a.x))), high = std::max(1, p.num("h", p.num("height", r.b.y - r.a.y)));
        setOut(w, TRect(x, y, x + wide, y + high), ms, delay + stagger * n++, arc, how);
    }
    if (!err.empty()) return err;
    travel();
    return "{\"ok\":true,\"moving\":" + std::to_string(n) + "}";
}

std::string camera(const KV& kv, double x, double y) {      // pan, pan_to, pan_home with ms=
    double ms, arc, delay;
    std::string how, err;
    if (!timing(Params(kv), ms, arc, delay, how, err)) return err;
    g_camera = {(double)api_pan_x(), (double)api_pan_y(), x, y, ms, ww::handsNow() + std::chrono::milliseconds((int)delay), how, true};
    return "ok";
}

std::string state(TWwdosApp& app) {
    forgetClosed();
    std::ostringstream o;
    o << "{\"moving\":[";
    bool first = true;
    for (auto& k : g_ways) {
        o << (first ? "" : ",") << "{\"id\":" << json_quote(ww::deskIdOf(app, k.first)) << ",\"x\":" << k.second.at[0] << ",\"y\":" << k.second.at[1]
          << ",\"w\":" << k.second.at[2] << ",\"h\":" << k.second.at[3] << "}";
        first = false;
    }
    o << "],\"rolled\":[";
    first = true;
    for (auto& k : g_rolled) { o << (first ? "" : ",") << json_quote(ww::deskIdOf(app, k.first)); first = false; }
    o << "],\"pointers\":[";
    first = true;
    for (auto& k : g_pointers) {
        o << (first ? "" : ",") << "{\"name\":" << json_quote(k.first) << ",\"x\":" << k.second.x << ",\"y\":" << k.second.y << ",\"moving\":"
          << (k.second.moving ? "true" : "false") << ",\"holds\":" << json_quote(k.second.held) << "}";
        first = false;
    }
    o << "]}";
    return o.str();
}

void rollOne(TWindow* w, bool up, double ms, double delay) {
    const TRect r = w->getBounds();
    auto had = g_rolled.find(w);
    if (up) {
        if (had != g_rolled.end()) return;
        Rolled k{r.b.y - r.a.y, nullptr, {}};
        if (TView* v = w->first()) do {                      // what is inside keeps its size while the blind passes over it
            if (v != w->frame) { k.grow.push_back({v, v->growMode}); v->growMode = 0; }
            v = v->next;
        } while (v != w->first());
        g_rolled[w] = k;
        setOut(w, TRect(r.a.x, r.a.y, r.b.x, r.a.y + 1), ms, delay, 0, "", true);
    } else {
        if (had == g_rolled.end()) return;
        if (had->second.shade) { w->destroy(had->second.shade); had->second.shade = nullptr; }
        setOut(w, TRect(r.a.x, r.a.y, r.b.x, r.a.y + had->second.height), ms, delay, 0, "", true);
    }
}

std::string roll(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    std::string err;
    double ms, arc, delay;
    std::string how;
    if (!timing(p, ms, arc, delay, how, err)) return err;
    forgetClosed();
    const auto wins = named(app, p.str("id"), err);
    if (!err.empty()) return err;
    if (wins.empty()) return "err no window is open";
    bool up = false;                                         // with several, one that is down rolls them all up
    for (TWindow* w : wins) if (!g_rolled.count(w)) up = true;
    if (kv.count("on")) up = p.num("on", 1) != 0;
    deskundo::capture();
    int n = 0;
    for (TWindow* w : wins) rollOne(w, up, ms, delay + p.num("stagger", 0) * n++);
    travel();
    return "ok";
}

std::string pointer(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    const std::string name = p.str("name", "pointer"), what = p.str("do"), at = p.str("at", "middle");
    if (p.str("show", "1") == "0") { sprites::command("sprite_clear", {{"name", name}}); g_pointers.erase(name); return "ok"; }
    static const std::set<std::string> acts = {"", "click", "double", "right", "down", "up"};
    if (!acts.count(what)) return "err do is click, double, right, down (take hold of the window there) or up";
    double ms, arc, delay;
    std::string how, err;
    if (!timing(p, ms, arc, delay, how, err)) return err;
    double x, y;
    auto had = g_pointers.find(name);
    const bool fresh = had == g_pointers.end();
    if (!p.str("to").empty()) {
        TWindow* w = ww::deskFind(app, p.str("to"));
        if (!w) return "err no window " + p.str("to");
        const TRect r = w->getBounds();
        const int wide = r.b.x - r.a.x, high = r.b.y - r.a.y;
        x = r.a.x + wide / 2; y = r.a.y + high / 2;
        if (at == "title") { x = r.a.x + wide / 3; y = r.a.y; }
        else if (at == "close") { x = r.a.x + 3; y = r.a.y; }
        else if (at == "zoom") { x = r.b.x - 4; y = r.a.y; }
        else if (at == "corner") { x = r.b.x - 1; y = r.b.y - 1; }
        else if (at != "middle") return "err at is middle, title, close, zoom or corner";
        x += p.num("by_x", 0); y += p.num("by_y", 0);
    } else {
        x = p.num("x", fresh ? 0 : (int)std::lround(had->second.x)) + p.num("by_x", 0);
        y = p.num("y", fresh ? 0 : (int)std::lround(had->second.y)) + p.num("by_y", 0);
    }
    Pointer& q = g_pointers[name];
    if (fresh) { q.x = x; q.y = y; ms = 0; }
    const bool sent = q.sent != Clock::time_point() && !p.has("ms") && (q.moving || q.follows) && sinceMs(q.sent) > 0 && sinceMs(q.sent) < 90;     // told where to be frame by frame: it is there
    q.sent = p.has("ms") ? Clock::time_point() : ww::handsNow();
    q.follows = sent;
    if (sent || (!p.has("ms") && x == q.x && y == q.y)) ms = 0;          // it is there already: what it does is done now
    q.fromX = q.x; q.fromY = q.y; q.toX = x; q.toY = y;
    q.ms = ms; q.start = ww::handsNow() + std::chrono::milliseconds((int)delay);
    q.moving = true; q.how = how; q.then = what;
    KV look;
    for (const char* k : {"text", "fg", "bg"}) if (kv.count(k)) look[k] = kv.at(k);
    drawPointer(name, q, look);
    std::string said = "ok";
    if (ms <= 0 && delay <= 0) point(app, name, &said);
    return what == "down" ? said : "ok";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    if (name == "glide") return glide(app, kv);
    if (name == "glide_state") return state(app);
    if (name == "roll") return roll(app, kv);
    if (name == "roll_front") {
        const auto wins = arrange::windows();
        return wins.empty() ? "err no window is open" : roll(app, {{"id", ww::deskIdOf(app, wins.front())}});
    }
    if (name == "pointer") return pointer(app, kv);
    *handled = false;
    return "";
}

void tick(TWwdosApp& app) { ride(); point(app); travel(); }

// The wheel on a title bar rolls the window up, and down again.
void afterEvent(TWwdosApp&, TEvent& e) {
    if (e.what != evMouseWheel || !(e.mouse.wheel & (mwUp | mwDown)) || !TProgram::deskTop) return;
    const TPoint at = TProgram::deskTop->makeLocal(e.mouse.where);
    TWindow* w = windowAt(at.x, at.y);
    if (!w || at.y != w->origin.y) return;
    const bool up = e.mouse.wheel & mwUp;
    if (!g_ways.count(w) && up != (g_rolled.count(w) > 0)) rollOne(w, up, 200, 0);
    e.what = evNothing;
}

}  // namespace

std::string ww::panTo(const KV& kv, int x, int y) {
    const bool goes = kv.count("ms") || kv.count("ease") || kv.count("delay");
    if (const std::string said = goes ? camera(kv, x, y) : "ok"; said != "ok") return said;
    if (goes) return api_pan_state();
    g_camera.on = false;
    return api_pan_to(x, y);
}

void ww::stopGlide(TWindow* w) {
    auto on = g_ways.find(w);
    if (on == g_ways.end()) return;
    const Way y = on->second;
    g_ways.erase(on);
    if (y.roll) { arrange::put(w, y.to); arrive(w, y); }     // half rolled up is no state to be left in
    if (g_ways.empty() && !carried()) deskundo::arrived();   // what moves it next is a step of its own
}

bool ww::betweenCells(TWindow* w, double& x, double& y) {
    double px = 0, py = 0;
    auto on = g_ways.find(w);
    if (on != g_ways.end()) { px = on->second.at[0]; py = on->second.at[1]; }
    else {
        const Pointer* hand = nullptr;                       // or a pointer carries it
        if (TProgram::application) for (auto& k : g_pointers) if (k.second.moving && !k.second.held.empty() && arrange::find(k.second.held) == w) hand = &k.second;
        if (!hand) return false;
        px = hand->x - hand->holdX;
        py = hand->y - hand->holdY;
    }
    if (std::lround(px) != w->origin.x || std::lround(py) != w->origin.y) return false;     // something else has moved it since
    x = px;
    y = py;
    return true;
}

WW_DESK_FEATURE(desk_glide) {
    f.commands = {
        {"glide", "Windows travel instead of jumping: id=<w1,w2|all> to x= y= w= h= (or by_x= by_y=), or line=<any command that moves windows, such as cascade or tile>; ms= (450) ease=both|linear|in|out|over|drop arc=rows delay= stagger=", false},
        {"glide_state", "What is on its way, with places between cells, which windows are rolled up, and where the pointers are", false},
        {"roll", "Roll a window up to its title bar, or down again: id=<w1,w2|all> on=1|0 ms= stagger=", false},
        {"roll_front", "Roll the front window up or down", false},
        {"pointer", "A pointer that travels and clicks for real: x= y=, ms= how long it takes (450; 0 is at once), or to=<window> at=middle|title|close|zoom|corner; do=click|double|right|down|up (down takes hold of the window there and says which, up lets go); name= for more than one, text= fg= its look, show=0 puts it away", false},
    };
    f.exec = exec;
    f.tick = tick;
    f.afterEvent = afterEvent;
    f.menu = {{"Glide to a cascade", "glide line=cascade ms=600 stagger=40"}, {"Glide into tiles", "glide line=tile ms=600 stagger=40"}, {"Roll up or down", "roll_front"}};
}
