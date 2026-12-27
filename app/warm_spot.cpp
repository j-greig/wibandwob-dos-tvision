// The warm spot (docs/warm-spot.md): one window at a time runs warm, and Scramble sleeps on it.
//
// Warmth is earned by use. The acts log already names every author and window (the person's keys and
// clicks, a resident's commands), so it is the only thing read here. A window gains a second of warmth
// for each second it is used and loses half every half_life once it is left. The warmest window at or
// above the threshold is the warm spot, marked with one character on its frame. Scramble notices in her
// own time, walks there a few cells at a time and lies down; when the spot moves she wakes and follows.
//
// She is a desk sprite (desk_sprites.h) in the poses she already has. There is one Scramble: while her own
// window is open she is in it and does not walk.
#define Uses_TProgram
#define Uses_TApplication
#define Uses_TDeskTop
#define Uses_TWindow
#define Uses_TDialog
#define Uses_TDrawBuffer
#define Uses_TScreen
#define Uses_TEvent
#define Uses_TView
#define Uses_TGroup
#include <cstring>
#include <tvision/tv.h>

#include "desk_feature.h"
#include "desk_clock.h"
#include "desk_mosh.h"
#include "desk_sprites.h"
#include "notitle_frame.h"
#include "resident_overlay.h"
#include "resident_senses.h"
#include "scramble_view.h"
#include "sound/sound_host.h"
#include "sound/tune.h"
#include "warm_spot.h"
#include "core/json_utils.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

extern int api_pan_x();
extern int api_pan_y();

namespace {

using KV = std::map<std::string, std::string>;

// ---------------------------------------------------------------- her poses

// Copied whole from modules/wibwob-2026/primers (test_warm_spot.py compares them): never redraw her here.
// scramble-asleep.txt
const char* const kAsleep =
    "          z  \n"
    " /ᐠ -w- ᐟ\\   \n"
    "(        )∼∼ \n"
    " \\______/    \n";
// scramble-sitting.txt
const char* const kSitting =
    " /ᐠ｡ﻌ｡ᐟ\\     \n"
    "(       )─── \n"
    " \\_____/     \n"
    "  uu uu      \n";
// scramble-blinking-tail-anim.txt: she blinks and flicks her tail
const char* const kTail =
    "                   \n"
    " /ᐠ｡ﻌ｡ᐟ\\           \n"
    "(       )───       \n"
    " \\_____/           \n"
    "  uu  uu           \n"
    "----\n"
    "                   \n"
    " /ᐠ｡ﻌ｡ᐟ\\           \n"
    "(       )──╮       \n"
    " \\_____/           \n"
    "  uu  uu           \n"
    "----\n"
    "                   \n"
    " /ᐠ｡ﻌ｡ᐟ\\           \n"
    "(       )───       \n"
    " \\_____/           \n"
    "  uu  uu           \n"
    "----\n"
    "                   \n"
    " /ᐠ-ﻌ-ᐟ\\           \n"
    "(       )──╯       \n"
    " \\_____/           \n"
    "  uu  uu           \n"
    "----\n"
    "                   \n"
    " /ᐠ｡ﻌ｡ᐟ\\           \n"
    "(       )───       \n"
    " \\_____/           \n"
    "  uu  uu           \n"
    "----\n"
    "                   \n"
    " /ᐠ｡ﻌ｡ᐟ\\           \n"
    "(       )──╮       \n"
    " \\_____/           \n"
    "  uu  uu           \n"
    "----\n"
    "                   \n"
    " /ᐠ｡ﻌ｡ᐟ\\           \n"
    "(       )───       \n"
    " \\_____/           \n"
    "  uu  uu           \n"
    "----\n"
    "                   \n"
    " /ᐠ｡ﻌ｡ᐟ\\           \n"
    "(       )──╯       \n"
    " \\_____/           \n"
    "  uu  uu           \n";
// The tail's second frame. Its paws stand a cell apart from the sitting pose's, so the two in turn are her walk.
const std::string kStep = [] {
    const std::string all = kTail, cut = "----\n";
    const size_t a = all.find(cut) + cut.size();
    return all.substr(a, all.find(cut, a) - a);
}();
const int kCatW = 12;   // the widest inked row
const int kCatH = 3;    // ears, body and base; the z above may be cut by the edge of the desk

// ---------------------------------------------------------------- rates

struct Rate { const char* name; double value, low, high; const char* means; };
Rate g_rates[] = {
    {"threshold", 20, 1, 100, "warmth a window needs to be the warm spot (a second of use is 1, the most is 100)"},
    {"half_life", 240, 0.1, 86400, "seconds for a window nobody uses to lose half its warmth"},
    {"notice", 25, 0, 86400, "seconds the spot must have been where it is before Scramble gets up"},
    {"stretch", 4, 0, 60, "seconds she takes to wake, and to lie down"},
    {"step_ms", 320, 10, 5000, "milliseconds between her steps"},
    {"stride", 3, 1, 20, "cells in a step"},
    {"linger", 90, 0, 86400, "seconds she stays where she was called when it is not the warm spot"},
    {"tune_rest", 3600, 0, 86400, "seconds between her tune and the next time a new spot may bring it, softly"},
};
double rate(const char* name) {
    for (const auto& r : g_rates) if (std::string(name) == r.name) return r.value;
    return 0;
}

std::string str(const KV& kv, const char* k, const std::string& def = "") {
    auto it = kv.find(k);
    return it == kv.end() ? def : it->second;
}

// Sets every rate named in kv; "" or what is wrong (and then nothing is set).
std::string setRates(const KV& kv) {
    for (int pass = 0; pass < 2; ++pass)
        for (auto& r : g_rates) {
            const std::string v = str(kv, r.name);
            if (v.empty()) continue;
            char* end = nullptr;
            const double d = std::strtod(v.c_str(), &end);
            if (*end || !(d >= r.low && d <= r.high)) {
                std::ostringstream o;
                o << "err " << r.name << " is " << r.low << " to " << r.high;
                return o.str();
            }
            if (pass) r.value = d;
        }
    return "";
}

// ---------------------------------------------------------------- state

bool g_on = true;
double nowS() { return ww::deskMillis() / 1000; }

struct Warmth {
    double heat = 0;      // at the time of the last use
    double at = 0;        // when that was
    std::string by;       // who
};
std::map<std::string, Warmth> g_heat;   // by window id
std::string g_spot;                     // the warm spot's id, "" when nothing is warm enough
double g_spotSince = 0;
uint64_t g_seenRev = 0, g_seenN = 0;
long long g_seenMs = -1;
TView* g_mark = nullptr;

enum Doing { Away, InHerWindow, Walking, Settling, Asleep, Waking, PutDown, Leaving };
const char* const kDoing[] = {"away", "in her window", "walking", "settling", "asleep", "waking", "being put down", "leaving"};
bool g_elsewhere = false;                // on another desk, or on her way to one (docs/crossings.md)
bool g_wentRight = false;                // the edge she leaves by
int g_comesFrom = 0;                     // -1 left, 1 right: the edge she comes in by, once

struct Cat {
    Doing doing = Away;
    double since = 0;         // when this began
    std::string on;           // the window she is on ("" on the bare desk)
    std::string to;           // where she is going
    std::string perch;        // title | corner | desk
    int x = 0, feet = 0;      // her left cell and the row under her paws, in world cells
    int relX = 0, relFeet = 0, air = 1;   // on a window: the same inside its frame
    int floor = 0;            // where the ground is if the window goes
    double stepAt = 0, lookAt = 0;
    int steps = 0;
    bool resting = false;     // sent home: she stays there until she is called
    std::string called;       // a window she was called to, "" when she was not
    std::string calledBy;
    double calledAt = 0;      // when, and once she is there, when she got there
    double wantSince = 0;     // how long the place she wants has been the same
    std::string want;
} g_cat;

double g_tuneAt = -1e9;
int g_tunes = 0;
bool g_tuneOn = true;

// ---------------------------------------------------------------- windows

std::string title(TWindow* w) {
    const char* t = w->getTitle(0);
    return t ? t : "";
}

std::vector<TWindow*> deskWindows() {   // visible, front first
    std::vector<TWindow*> out;
    TDeskTop* d = TProgram::deskTop;
    if (!d || !d->first()) return out;
    TView* v = d->first();
    do {
        auto* w = dynamic_cast<TWindow*>(v);
        if (w && (w->state & sfVisible) && !deskmosh::isShard(w)) out.push_back(w);
        v = v->next;
    } while (v != d->first());
    return out;
}

// A window that can be warm: on the desk, seen, not a dialog (it is gone in a moment) and not Scramble's own.
TWindow* warmable(TWwdosApp& app, const std::string& id) {
    TWindow* w = id.empty() ? nullptr : ww::deskFind(app, id);
    if (!w || w->owner != TProgram::deskTop || !(w->state & sfVisible)) return nullptr;
    if (deskmosh::isShard(w) || dynamic_cast<TDialog*>(w) || dynamic_cast<TScrambleWindow*>(w)) return nullptr;
    return w;
}

double heatOf(const std::string& id) {
    auto it = g_heat.find(id);
    if (it == g_heat.end()) return 0;
    return it->second.heat * std::pow(0.5, std::max(0.0, nowS() - it->second.at) / rate("half_life"));
}

void warm(const std::string& id, double by, const std::string& who) {
    const double h = std::max(0.0, std::min(100.0, heatOf(id) + by));
    g_heat[id] = Warmth{h, nowS(), who};
}

// ---------------------------------------------------------------- warmth

// Use, as the acts log tells it. A second of steady typing is worth a second, however fast; an act that comes
// after a pause is worth one second from the person and three from anyone else, whose one command can be a page.
void readActs(TWwdosApp& app) {
    if (resident::actsRevision() == g_seenRev) return;
    g_seenRev = resident::actsRevision();
    std::vector<resident::ActRecord> acts;
    resident::lastActs(64, acts);
    for (const auto& a : acts) {
        if (a.n <= g_seenN && a.ms <= g_seenMs) continue;   // typing goes on in one record with a later time
        if (a.source == "app" || a.source == "file" || a.window.empty() || a.result.rfind("err", 0) == 0) continue;
        if (a.what.rfind("warm_", 0) == 0 || a.what.rfind("scramble_", 0) == 0) continue;   // said, not used
        if (!warmable(app, a.window)) continue;
        auto it = g_heat.find(a.window);
        const double gap = it == g_heat.end() ? 1e9 : nowS() - it->second.at;
        warm(a.window, std::min(a.source == "console" ? 1.0 : 3.0, gap), a.actor);
    }
    if (!acts.empty()) {
        g_seenN = acts.back().n;
        for (const auto& a : acts) g_seenMs = std::max(g_seenMs, a.ms);
    }
}

void findSpot(TWwdosApp& app) {
    std::string best;
    double most = 0;
    for (auto it = g_heat.begin(); it != g_heat.end();) {
        const double h = heatOf(it->first);
        if (h < 0.01 || !ww::deskFind(app, it->first)) { it = g_heat.erase(it); continue; }
        // On a tie the spot stays where it is.
        if (h >= rate("threshold") && warmable(app, it->first) && (h > most || (h == most && it->first == g_spot))) {
            most = h;
            best = it->first;
        }
        ++it;
    }
    if (best == g_spot) return;
    g_spot = best;
    g_spotSince = nowS();
}

// The mark: a shimmer in the top edge of the warm window's frame, in the frame's own colours, so it reads in every
// theme. It sits right of the close box, or in the corner when a long title reaches that far; hidden under a window
// in front, and not drawn at all on a frameless window, whose drawing reaches its edge.
void placeMark(TWwdosApp& app) {
    TWindow* w = warmable(app, g_spot);
    TDeskTop* d = TProgram::deskTop;
    TPoint at{0, 0};
    bool seen = hasVisibleFrame(w) && w->size.x > 4;
    if (seen) {
        const int titleAt = (w->size.x - (int)cstrlen(title(w).c_str())) / 2;
        at = TPoint{w->origin.x + (titleAt > 8 ? 6 : 1), w->origin.y};
        seen = d->getExtent().contains(at);
        for (TWindow* f : deskWindows()) {
            if (f == w || !seen) break;
            if (f->getBounds().contains(at)) seen = false;
        }
    }
    auto* m = static_cast<resident::TOverlayCell*>(g_mark);
    if (!seen) {
        if (m && (m->state & sfVisible)) m->hide();
        return;
    }
    at.x += d->origin.x;
    at.y += d->origin.y;
    // The cell to the left is frame (or its corner): what it wears, the mark wears.
    const TColorAttr a = TScreen::screenBuffer[at.y * TScreen::screenWidth + at.x - (at.x ? 1 : 0)].attribute;
    if (!m) {
        m = new resident::TOverlayCell(TRect(at.x, at.y, at.x + 1, at.y + 1));
        m->text = "≈";
        m->attr = a;
        g_mark = m;
        TProgram::application->insert(m);
        return;
    }
    const bool redraw = !(m->attr == a);
    m->attr = a;
    if (m->origin.x != at.x || m->origin.y != at.y) m->moveTo(at.x, at.y);
    if (!(m->state & sfVisible)) m->show();
    else if (redraw) m->drawView();
}

// ---------------------------------------------------------------- Scramble

const char* const kSprite = sprites::kScramble;

int rowsOf(const char* pose) {
    int n = 0;
    for (const char* p = pose; *p && std::strncmp(p, "----\n", 5); ++p) if (*p == '\n') ++n;
    return n;
}

void begin(Doing d) { g_cat.doing = d; g_cat.since = nowS(); }

void say(const std::string& what, const std::string& window) {
    resident::addAct(resident::Who{"scramble", resident::Source::App}, what, window, "ok");
}

// Draws her in a pose with her paws on her row: bound to the window she is on, or in the world.
void show(const char* pose, bool moving = false) {
    KV kv{{"name", kSprite}, {"text", pose}, {"fg", "auto"}, {"fps", "4"}, {"loop", moving ? "1" : "0"}};
    const bool bound = !g_cat.on.empty();
    const int x = bound ? g_cat.relX : g_cat.x, feet = bound ? g_cat.relFeet : g_cat.feet;
    kv["win"] = g_cat.on;
    kv["x"] = std::to_string(x);
    kv["y"] = std::to_string(feet - rowsOf(pose) + 1);
    kv["air"] = std::to_string(bound ? g_cat.air : 1);
    sprites::command("sprite", kv);
}

bool drawn() { return sprites::command("sprite_state", {}).find(std::string("\"") + kSprite + "\"") != std::string::npos; }
void takeOff() { sprites::command("sprite_clear", {{"name", kSprite}}); }

struct Perch { int x, feet, air; const char* name; };   // desk cells

// Where she lies on a window: along the top of it, at the right, when that is clear; else inside, in the bottom
// right corner. Bound to the window, a window in front hides her as it hides the window.
Perch perchOn(TWindow* w) {
    const TRect r = w->getBounds();
    const TPoint desk = TProgram::deskTop->size;
    int x = r.b.x - kCatW - 3;
    if (x < r.a.x) x = r.a.x + (w->size.x - kCatW) / 2;
    x = std::max(0, std::min(x, desk.x - kCatW));
    bool clear = r.a.y >= kCatH;
    const TRect top(x, r.a.y - kCatH, x + kCatW, r.a.y);
    bool behind = false;
    for (TWindow* o : deskWindows()) {
        if (o == w) { behind = true; continue; }
        TRect both = o->getBounds();
        both.intersect(top);
        if (behind && !both.isEmpty()) clear = false;
    }
    if (clear) return Perch{x, r.a.y - 1, 1, "title"};
    if (w->size.x >= kCatW + 4 && w->size.y >= kCatH + 3)
        return Perch{std::min(r.b.x - kCatW - 2, desk.x - kCatW), std::min(r.b.y - 2, desk.y - 1), 0, "corner"};
    return Perch{x, std::max(kCatH, r.a.y) - 1, 2, "title"};   // too small to lie in: on top whatever is there
}

void lieOn(TWindow* w, const Perch& p) {
    g_cat.relX = p.x - w->origin.x - 1;
    g_cat.relFeet = p.feet - w->origin.y - 1;
    g_cat.air = p.air;
    g_cat.perch = p.name;
}

void tune(double loudness, double rest) {
    if (!g_tuneOn || nowS() - g_tuneAt < rest) return;
    if (!sound::playTune("scramble-theme", "scramble", loudness)) return;
    g_tuneAt = nowS();
    ++g_tunes;
}
// She arrives: her tune, unless she was here a few minutes ago.
void arrives() { tune(1.0, rate("tune_rest") / 6); }

std::string named(TWwdosApp& app, const std::string& id) {
    TWindow* w = ww::deskFind(app, id);
    return w ? id + " \"" + title(w) + "\"" : id;
}

// In from the far side of the desk, so she crosses it.
void walkIn(TWwdosApp& app, TWindow* w) {
    const Perch p = perchOn(w);
    const int width = TProgram::deskTop->size.x;
    g_cat.on.clear();
    const bool fromRight = g_comesFrom ? g_comesFrom > 0 : p.x + kCatW / 2 <= width / 2;
    g_comesFrom = 0;
    g_cat.x = (fromRight ? width - 1 : 1 - kCatW) + api_pan_x();
    g_cat.feet = p.feet + api_pan_y();
    begin(Walking);
    say("comes in and walks to " + named(app, g_cat.to), g_cat.to);
    arrives();
}

void getUp() {
    begin(Waking);
    show(kTail, true);
}

void lieDown(TWwdosApp& app) {
    begin(Settling);
    show(kTail, true);
    if (g_cat.on.empty()) return;
    if (g_cat.on == g_cat.called) g_cat.calledAt = nowS();
    say("lies down on " + named(app, g_cat.on), g_cat.on);
    if (g_cat.on == g_spot) tune(0.45, rate("tune_rest"));
}

// One step towards the perch; true when she is there.
bool step(TWindow* w) {
    const Perch p = perchOn(w);
    const int stride = (int)rate("stride");
    auto toward = [](int from, int to, int by) { return from < to ? std::min(to, from + by) : std::max(to, from - by); };
    g_cat.x = toward(g_cat.x, p.x + api_pan_x(), stride);
    g_cat.feet = toward(g_cat.feet, p.feet + api_pan_y(), 1);
    ++g_cat.steps;
    if (g_cat.x == p.x + api_pan_x() && g_cat.feet == p.feet + api_pan_y()) {
        g_cat.on = g_cat.to;
        g_cat.to.clear();
        lieOn(w, p);
        return true;
    }
    show(g_cat.steps % 2 ? kStep.c_str() : kSitting);
    return false;
}

// The window under her went: she is held where she was, then let down to the desk a row at a time.
void putDown() {
    say("is put down gently: " + g_cat.on + " went from under her", "");
    g_cat.on.clear();
    g_cat.to.clear();
    g_cat.perch = "desk";
    begin(PutDown);
    show(kTail, true);
}

// Where she would like to be: where she was called, else the warm spot.
std::string wanted(TWwdosApp& app) {
    if (!g_cat.called.empty()) {
        const bool there = g_cat.on == g_cat.called && g_cat.doing != Walking;
        if (!warmable(app, g_cat.called) || (there && nowS() - g_cat.calledAt > rate("linger"))) g_cat.called.clear();
    }
    return !g_cat.called.empty() ? g_cat.called : g_spot;
}

TWindow* herWindow() {
    for (TWindow* w : deskWindows()) if (dynamic_cast<TScrambleWindow*>(w)) return w;
    return nullptr;
}

void live(TWwdosApp& app) {
    const double now = nowS();
    if (g_elsewhere) return;
    if (herWindow()) {
        if (g_cat.doing == InHerWindow) return;
        if (g_cat.doing == Away) arrives();
        else takeOff();
        g_cat = Cat();
        begin(InHerWindow);
        return;
    }
    if (g_cat.doing == InHerWindow) begin(Away);

    // sprite_clear sweeps her off with the rest: she has gone home.
    if (g_cat.doing != Away && now - g_cat.lookAt > 1) {
        g_cat.lookAt = now;
        if (g_cat.since < now && g_cat.steps && !drawn()) { g_cat = Cat(); begin(Away); }
    }

    // On a window she goes where it goes; what is under her is kept for when it closes.
    if (!g_cat.on.empty()) {
        TWindow* w = warmable(app, g_cat.on);
        if (!w) { putDown(); return; }
        const TRect r = w->getBounds();
        g_cat.x = r.a.x + 1 + g_cat.relX + api_pan_x();
        g_cat.feet = r.a.y + 1 + g_cat.relFeet + api_pan_y();
        g_cat.floor = std::max(kCatH, std::min((int)r.b.y, (int)TProgram::deskTop->size.y)) - 1 + api_pan_y();
        // The window was resized, or another came to lie behind her: she shifts without waking.
        const Perch p = perchOn(w);
        if (g_cat.doing == Asleep && (p.x != g_cat.x - api_pan_x() || p.feet != g_cat.feet - api_pan_y() || p.air != g_cat.air)) {
            lieOn(w, p);
            show(kAsleep);
        }
    }

    const std::string want = wanted(app);
    if (want != g_cat.want) { g_cat.want = want; g_cat.wantSince = now; }
    // Her own time: shorter when she is called. A witness watches and does not walk (resident_mode).
    const double patience = want == g_cat.called ? rate("notice") / 5 : rate("notice");
    const bool goes = !want.empty() && want != g_cat.on && now - g_cat.wantSince >= patience &&
                      resident::modeOf("scramble") != "witness";

    switch (g_cat.doing) {
        case Away:
            if (goes && !g_cat.resting) { g_cat.to = want; walkIn(app, warmable(app, want)); }
            break;
        case Asleep:
            if (goes) { g_cat.to = want; getUp(); }
            break;
        case Waking:
            if (now - g_cat.since < rate("stretch")) break;
            if (!warmable(app, g_cat.to)) { g_cat.to.clear(); begin(Asleep); show(kAsleep); break; }
            g_cat.on.clear();
            begin(Walking);
            say("walks to " + named(app, g_cat.to), g_cat.to);
            break;
        case Walking: {
            if (now < g_cat.stepAt) break;
            g_cat.stepAt = now + rate("step_ms") / 1000;
            TWindow* w = warmable(app, g_cat.to);
            if (w) { if (step(w)) lieDown(app); break; }
            // It closed before she got there: she turns to what is warm now, or lies down where she is.
            g_cat.to = want;
            if (want.empty()) { g_cat.perch = "desk"; lieDown(app); }
            break;
        }
        case Settling:
            if (now - g_cat.since < rate("stretch")) break;
            begin(Asleep);
            show(kAsleep);
            break;
        case Leaving: {
            if (now < g_cat.stepAt) break;
            g_cat.stepAt = now + rate("step_ms") / 1000;
            g_cat.x += (g_wentRight ? 1 : -1) * (int)rate("stride");
            ++g_cat.steps;
            const int at = g_cat.x - api_pan_x();
            if (at > -kCatW && at < TProgram::deskTop->size.x) { show(g_cat.steps % 2 ? kStep.c_str() : kSitting); break; }
            takeOff();
            g_cat = Cat();
            g_elsewhere = true;
            break;
        }
        case PutDown:
            if (now < g_cat.stepAt) break;
            g_cat.stepAt = now + rate("step_ms") / 1000;
            if (g_cat.feet >= g_cat.floor) { lieDown(app); break; }
            ++g_cat.feet;
            show(kTail, true);
            break;
        default: break;
    }
}

// ---------------------------------------------------------------- commands

std::string one(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", v);
    return b;
}

std::string whereSheIs(TWwdosApp& app) {
    if (g_elsewhere) return "Scramble is on another desk";
    switch (g_cat.doing) {
        case Away: return g_cat.resting ? "Scramble is at home until she is called" : "Scramble is not on the desk";
        case InHerWindow: return "Scramble is in her own window";
        case Walking: return "Scramble is walking to " + named(app, g_cat.to);
        case PutDown: return "Scramble is being put down on the desk";
        case Leaving: return "Scramble is leaving for another desk";
        default: break;
    }
    const std::string on = g_cat.on.empty() ? " on the bare desk"
        : g_cat.perch == "corner" ? " in the corner of " + named(app, g_cat.on) : " on top of " + named(app, g_cat.on);
    return "Scramble is " + std::string(kDoing[g_cat.doing]) + on;
}

std::string ratesJson() {
    std::ostringstream o;
    o << "{";
    for (const auto& r : g_rates) o << (&r == g_rates ? "" : ",") << json_quote(r.name) << ":" << r.value;
    o << "}";
    return o.str();
}

std::string stateJson(TWwdosApp& app) {
    const double now = nowS();
    std::vector<std::pair<double, std::string>> by;
    for (const auto& h : g_heat) if (heatOf(h.first) >= 0.1 && warmable(app, h.first)) by.push_back({heatOf(h.first), h.first});
    std::sort(by.begin(), by.end(), [](const std::pair<double, std::string>& a, const std::pair<double, std::string>& b) {
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    });
    std::ostringstream o;
    o << "{\"ok\":true,\"standing\":\"data\",\"on\":" << (g_on ? "true" : "false") << ",\"says\":"
      << json_quote((g_spot.empty() ? std::string("nothing is warm") : named(app, g_spot) + " is the warm spot") + ". " + whereSheIs(app) + ".")
      << ",\"warm\":" << json_quote(g_spot) << ",\"warm_for_s\":" << one(g_spot.empty() ? 0 : now - g_spotSince) << ",\"windows\":[";
    for (size_t i = 0; i < by.size(); ++i) {
        const Warmth& h = g_heat[by[i].second];
        o << (i ? "," : "") << "{\"id\":" << json_quote(by[i].second) << ",\"title\":" << json_quote(title(ww::deskFind(app, by[i].second)))
          << ",\"warmth\":" << one(by[i].first) << ",\"used_s_ago\":" << one(now - h.at) << ",\"by\":" << json_quote(h.by) << "}";
    }
    const bool here = g_cat.doing != Away && g_cat.doing != InHerWindow;
    o << "],\"scramble\":{\"doing\":" << json_quote(kDoing[g_cat.doing]) << ",\"for_s\":" << one(now - g_cat.since)
      << ",\"on\":" << json_quote(g_cat.on) << ",\"perch\":" << json_quote(here && g_cat.to.empty() ? g_cat.perch : "") << ",\"to\":" << json_quote(g_cat.to)
      << ",\"called_to\":" << json_quote(g_cat.called) << ",\"called_by\":" << json_quote(g_cat.called.empty() ? "" : g_cat.calledBy);
    if (here) o << ",\"x\":" << g_cat.x - api_pan_x() << ",\"y\":" << g_cat.feet - api_pan_y();
    o << ",\"steps\":" << g_cat.steps << "},\"tune\":{\"track\":\"scramble-theme\",\"on\":" << (g_tuneOn ? "true" : "false")
      << ",\"played\":" << g_tunes << ",\"playing\":" << (sound::tunePlaying() ? "true" : "false") << "},\"rates\":" << ratesJson() << "}";
    return o.str();
}

std::string call(TWwdosApp& app, const KV& kv) {
    if (g_elsewhere || g_cat.doing == Leaving) return "err she is on another desk; she comes back when it is warmer here";
    std::string id = str(kv, "id");
    const resident::Who who = resident::currentWho();
    if (id == "front") {
        auto* w = dynamic_cast<TWindow*>(TProgram::deskTop->current);
        id = w ? ww::deskIdOf(app, w) : "";
    }
    if (id.empty()) id = g_spot;
    if (id.empty()) return "err nothing is warm: call her to a window with id= (id=front is the window in front)";
    if (herWindow()) return "err she is in her own window; close it and she can come out";
    if (!warmable(app, id)) return "err no window " + id + " she can lie on";
    g_cat.resting = false;
    g_cat.called = id;
    g_cat.calledBy = who.actor;
    g_cat.calledAt = nowS();
    return "{\"ok\":true,\"id\":" + json_quote(id) + ",\"says\":" +
           json_quote(g_cat.on == id ? "she is already there" : "she heard. she will come in her own time") + "}";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    if (g_on) { readActs(app); findSpot(app); }   // what was done just before this counts already
    if (name == "warm_spot") return stateJson(app);
    if (!g_on) return "err the warm spot is off here (WWDOS_WARM=0)";
    if (name == "warm_rates") {
        const std::string err = setRates(kv);
        return err.empty() ? "{\"ok\":true,\"rates\":" + ratesJson() + "}" : err;
    }
    if (name == "warm_window") {
        const std::string id = str(kv, "id");
        if (id.empty()) return "err warm_window needs id=";
        if (!warmable(app, id)) return "err no window " + id + " that can be warm";
        const bool to = kv.count("to");
        const std::string by = to ? str(kv, "to") : str(kv, "by", "20");
        char* end = nullptr;
        const double d = std::strtod(by.c_str(), &end);
        if (by.empty() || *end || !(d >= (to ? 0 : -100) && d <= 100)) return to ? "err to is 0 to 100" : "err by is -100 to 100";
        warm(id, to ? d - heatOf(id) : d, resident::currentWho().actor);
        findSpot(app);
        return "{\"ok\":true,\"id\":" + json_quote(id) + ",\"warmth\":" + one(heatOf(id)) + ",\"warm\":" + json_quote(g_spot) + "}";
    }
    if (name == "scramble_call") return call(app, kv);
    if (name == "scramble_home") {
        if (g_elsewhere || g_cat.doing == Leaving) return "err she is on another desk";
        if (g_cat.doing == InHerWindow) return "err she is in her own window";
        if (g_cat.doing != Away) { takeOff(); say("goes home", ""); }
        g_cat = Cat();
        g_cat.resting = true;
        begin(Away);
        return "{\"ok\":true,\"says\":\"she has gone home until she is called\"}";
    }
    *handled = false;
    return "";
}

void start(TWwdosApp&) {
    const char* on = std::getenv("WWDOS_WARM");
    g_on = !(on && std::string(on) == "0");
    const char* t = std::getenv("WWDOS_SCRAMBLE_TUNE");
    g_tuneOn = !(t && std::string(t) == "0");
    if (const char* r = std::getenv("WWDOS_WARM_RATES")) {   // "threshold=5 notice=2 ..."
        KV kv;
        std::istringstream in(r);
        for (std::string w; in >> w;) {
            const size_t eq = w.find('=');
            if (eq != std::string::npos) kv[w.substr(0, eq)] = w.substr(eq + 1);
        }
        const std::string err = setRates(kv);
        if (!err.empty()) fprintf(stderr, "WWDOS_WARM_RATES: %s\n", err.c_str());
    }
}

void tick(TWwdosApp& app) {
    if (!g_on || !TProgram::deskTop) return;
    sound::tuneTick();
    readActs(app);
    findSpot(app);
    placeMark(app);
    live(app);
}

}  // namespace

namespace warm {

bool on() { return g_on; }
double warmest() {
    double most = 0;
    for (const auto& h : g_heat) most = std::max(most, heatOf(h.first));
    return most;
}
bool catRests() { return g_on && !g_elsewhere && (g_cat.doing == Asleep || g_cat.doing == Away) && !herWindow() && g_cat.called.empty(); }
bool catLeaving() { return g_cat.doing == Leaving; }
bool catGone() { return g_elsewhere; }
void catElsewhere(bool away) {
    if (away == g_elsewhere && g_cat.doing != Leaving) return;
    if (g_cat.doing != Away && g_cat.doing != InHerWindow) takeOff();
    if (away || g_cat.doing == Leaving) g_cat = Cat();
    g_elsewhere = away;
}
void catLeaves(bool right) {
    g_wentRight = right;
    if (g_cat.doing == Away) { g_elsewhere = true; return; }   // she was not out: she goes from where nobody saw
    say("gets up and leaves: the desk next door is warmer", "");
    g_cat.on.clear();
    g_cat.to.clear();
    begin(Leaving);
}
void catComes(bool right) {
    catElsewhere(false);
    g_cat = Cat();
    g_comesFrom = right ? 1 : -1;
    g_cat.wantSince = -1e9;                                    // she has made up her mind already
    g_cat.want = g_spot;
}

}  // namespace warm

WW_DESK_FEATURE(warm_spot) {
    f.commands = {
        {"warm_spot", "Which window is the warm spot, how warm every window is and why, and where Scramble is and what she is doing", false},
        {"warm_window", "Warm a window by hand: id= by=20 (-100 to 100), or to=60 (0 to 100). The warmest window over the threshold is the warm spot", false},
        {"warm_rates", "Read or set how warmth and Scramble move: threshold half_life notice stretch step_ms stride linger tune_rest", false},
        {"scramble_call", "Call Scramble to a window: id= (front: the window in front; default: the warm spot). She comes in her own time and stays a while", false},
        {"scramble_home", "Send Scramble home from the desk until she is called", false},
    };
    f.exec = exec;
    f.menu = {{"~C~all Scramble", "scramble_call id=front"}, {"Send Scramble ~h~ome", "scramble_home"}};
    f.start = start;
    f.tick = tick;
}
