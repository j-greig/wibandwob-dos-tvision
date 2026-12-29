// Things that cross (docs/crossings.md): a seed, a shower, a note, a drawing, a beat or an app goes from window to window on
// this desk, or off its edge and on to another desk.
//
// A thing is in exactly one place. On a desk with no neighbours that place is here. Once the desk has joined a gap
// (gap_join, sent by the page or program that links the desks: embed/gap/), a ledger outside says where everything is,
// and this file does as it says: a thing that goes over the edge is held here, out of sight, until the other side has
// signed for it (gap_gone), and an arrival (gap_take) that was already taken is not taken twice.
//
// What arrives is a drawing and a few words. No part of it is read as a command: this desk decides by its kind what an
// arrival does here, and a value it carries reaches only the commands this desk's own wires name.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TWindow
#define Uses_TDialog
#include <tvision/tv.h>

#include "command_params.h"
#include "desk_clock.h"
#include "core/json_utils.h"
#include "desk_app.h"
#include "desk_feature.h"
#include "desk_mosh.h"
#include "desk_sprites.h"
#include "desk_status.h"
#include "row_view.h"
#include "sound/soft.h"
#include "sound/sound_host.h"
#include "warm_spot.h"
#include "window_type_registry.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <random>
#include <sstream>

extern int api_pan_x();
extern int api_pan_y();

namespace {

using KV = std::map<std::string, std::string>;
using Rows = std::vector<std::string>;

const size_t kMostThings = 16;          // on one desk
const size_t kMostBody = 8000;          // letters of an app that crosses
const int kMostW = 40, kMostH = 12;     // cells of a drawing that arrives
const double kFall = 45, kGrow = 900;   // milliseconds for a cell, a row and a stage
const double kBeatStays = 2500;             // how long a landed beat lies about: its value is said, so it only marks where it came in

double nowMs() { return ww::deskMillis(); }

// ---------------------------------------------------------------- what there is

enum Mode { Rolling, Falling, Lying, Jumping, Held };
const char* const kModes[] = {"rolling", "falling", "lying", "jumping", "held"};

struct Kind { const char* name; const char* text; int fg; const char* means; };
const Kind kKinds[] = {
    {"seed", "o", 14, "rolls, falls and grows; what grows depends on what it lands on"},
    {"rain", "~~~~~\n' ' '", 11, "rains on the desk it lands on, and is used up"},
    {"note", "", 15, "a few words"},
    {"drawing", "", 7, "a small drawing"},
    {"beat", "(d)", 13, "carries a value, a tempo of 120 unless it is told another"},
    {"app", "[=]", 14, "an app on a disk: whoever opens it here has it (docs/desk-apps.md)"},
};
const Kind* kindOf(const std::string& name) {
    for (const auto& k : kKinds) if (name == k.name) return &k;
    return nullptr;
}

struct Thing {
    std::string id, kind, text, name, by, key, value;
    std::string ink, paper;             // colours of a drawing cell by cell, rows of hex digits (docs/desk-sprites.md)
    std::string body;                   // an app's text
    int hop = 0, travelled = 0, fg = 7;
    Mode mode = Falling;
    std::string on;                     // the window it is bound to, "" for the bare desk
    bool inside = false;                // in the window, not on top of it
    int x = 0, y = 0;                   // left cell and bottom row, desk cells, kept while it is bound too
    int relX = 0, relY = 0;
    std::string goal;                   // the edge it rolls to, or the window it jumps to
    std::string to;                     // the desk it is going to
    int steps = 0;                      // cells still to roll
    double at = 0, landed = 0, until = 0;
    std::string soil;                   // the window type it landed on, "desk", or "" before it has
    std::string edge; int share = 0;    // held: where it went over, 0 to 1000 down the edge
    bool fresh = true, spent = false, sign = false;   // sign: a light or a cup, put here by this desk
};
std::vector<Thing> g_things;

struct Next { std::string desk; bool open = false; double warmth = 0; };   // a desk of the gap
struct Gap {
    bool joined = false, door = true;
    int pace = 90;                      // milliseconds a cell when something rolls
    int stop = -1;                      // the column where what arrives comes to rest; -1: each thing its own
    std::string desk;
    std::vector<Next> row;              // every desk of the gap from left to right, this one too
    size_t here = 0;                    // this one's place in it
    double warmerSince = 0;             // how long the other side has been warmer than here
    int catHop = 0, catShare = 0;
    bool catHere = false, catOut = false;
    std::string catEdge, catTo;
    std::vector<std::string> hands;     // whose hands from elsewhere are over this desk
    int handX = -1, handY = 0;          // where the person's own mouse was last, -1 before it moved
    double handsAsked = 0;              // when somebody last asked for it
} g;

// The desk by that name or on that side, or nullptr; edge is the side of this desk that faces it.
const Next* desk(const std::string& to, std::string& edge) {
    if (!g.joined || g.here >= g.row.size()) return nullptr;
    size_t i = to == "left" ? g.here - 1 : to == "right" ? g.here + 1 : 0;   // left of the first is past the end too
    if (to != "left" && to != "right") while (i < g.row.size() && g.row[i].desk != to) ++i;
    if (i >= g.row.size() || i == g.here) return nullptr;
    edge = i < g.here ? "left" : "right";
    return &g.row[i];
}

struct Shared { std::string value, by; int n = 0; };
std::map<std::string, Shared> g_shared;
struct Wire { std::string key, type, run; };
std::vector<Wire> g_wires = {{"tempo", "tr808", "tr808 action=tempo bpm={}"}, {"tempo", "tracker", "tracker action=tempo value={}"}};

sound::SoftVoice g_voice;
int g_made = 0;

// ---------------------------------------------------------------- words and drawings from elsewhere

bool word(const std::string& s, size_t most = 24) {
    if (s.empty() || s.size() > most) return false;
    for (unsigned char c : s) if (!std::isalnum(c) && c != '-' && c != '_' && c != '.') return false;
    return true;
}
// One line of plain cells: control characters and glyphs that are not one cell wide are left out.
std::string clean(const std::string& s, int most) {
    std::string out;
    int n = 0;
    for (const auto& c : ww::cellsOf(s)) {
        if (n >= most) break;
        if (c.empty() || ((unsigned char)c[0] < 0x20) || c[0] == 0x7f || strwidth(TStringView(c)) != 1) continue;
        out += c;
        ++n;
    }
    return out;
}
Rows rowsOf(const std::string& text) {
    Rows out;
    size_t p = 0;
    while (p <= text.size() && (int)out.size() < kMostH) {
        size_t e = text.find('\n', p);
        if (e == std::string::npos) e = text.size();
        out.push_back(clean(text.substr(p, e - p), kMostW));
        p = e + 1;
    }
    while (out.size() > 1 && out.back().empty()) out.pop_back();
    return out;
}
std::string join(const Rows& r) {
    std::string s;
    for (size_t i = 0; i < r.size(); ++i) s += (i ? "\n" : "") + r[i];
    return s;
}
// Colours cell by cell: hex digits, '.' for none, and no more of them than a drawing has cells.
std::string colours(const std::string& s) {
    std::string out;
    for (char c : s.substr(0, (size_t)(kMostW + 1) * kMostH)) out += c == '\n' || std::isxdigit((unsigned char)c) ? c : '.';
    return out;
}
int widthOf(const Rows& r) {
    size_t w = 1;
    for (const auto& l : r) w = std::max(w, ww::cellsOf(l).size());
    return (int)w;
}
unsigned mix(const std::string& s) {
    unsigned h = 2166136261u;
    for (unsigned char c : s) h = (h ^ c) * 16777619u;
    return h ^ (h >> 15);
}

// ---------------------------------------------------------------- windows

// The front window at a desk cell; nullptr for the bare desk.
TWindow* windowAt(int x, int y) {
    TDeskTop* d = TProgram::deskTop;
    if (!d || !d->first()) return nullptr;
    TView* v = d->first();
    do {
        auto* w = dynamic_cast<TWindow*>(v);
        if (w && (w->state & sfVisible) && !deskmosh::isShard(w) && w->getBounds().contains(TPoint{x, y})) return w;
        v = v->next;
    } while (v != d->first());
    return nullptr;
}
std::string typeOf(TWindow* w) {
    for (const auto& s : all_window_type_specs()) if (s.is(w)) return s.type;
    return "window";
}
std::string titleOf(TWindow* w) { const char* t = w->getTitle(0); return t ? t : ""; }
// A window answers to its title in a wire too, as one word: "Tea Timer" is tea-timer. new_app gives every app one type.
std::string titleWord(TWindow* w) {
    std::string out;
    for (unsigned char c : titleOf(w)) {
        if (std::isalnum(c)) out += (char)std::tolower(c);
        else if (!out.empty() && out.back() != '-') out += '-';
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    return out;
}
int deskW() { return TProgram::deskTop->size.x; }
int deskH() { return TProgram::deskTop->size.y; }

// ---------------------------------------------------------------- what grows

// A sprout in the ways of the ground it stands on. On an editor the title climbs out of the ground a letter at a time,
// on a drum machine it bears drumsticks, on a terminal prompts, on the bare desk it is grass. In Niff's garden
// nothing is hurried.
Rows grown(const Thing& t, TWindow* w, double age) {
    const int stage = std::min(5, (int)(age / kGrow));
    if (t.soil == "garden" || stage < 1) return {t.text};
    const unsigned h = mix(t.id);
    if (t.soil == "desk") {
        static const char* const grass[] = {" , ", "\\, ", "\\|,", "\\|/", "\\|/"};
        Rows r{grass[stage - 1]};
        if (stage == 5) r.insert(r.begin(), h % 2 ? " * " : "' '");
        return r;
    }
    std::string bears = "'\"*";
    const bool letters = t.soil.find("text") != std::string::npos || t.soil == "browser";
    if (t.soil == "tr808" || t.soil == "tracker" || t.soil == "synth") bears = "dbd";
    else if (t.soil.find("terminal") != std::string::npos) bears = "$>_";
    else if (t.soil.find("paint") != std::string::npos) bears = "#%#";
    else bears = h % 3 == 0 ? "ooO" : h % 3 == 1 ? "'\"*" : "~~@";
    std::string climb;
    if (letters && w) for (const auto& c : ww::cellsOf(titleOf(w))) if (c.size() == 1 && std::isalpha((unsigned char)c[0])) climb += c;
    Rows r;
    for (int i = 0; i < stage; ++i) {   // from the ground up
        std::string row = "   ";
        row[1] = climb.empty() ? '|' : climb[(size_t)i % climb.size()];
        if (climb.empty() && i) row[(h >> i) & 1 ? 2 : 0] = bears[(size_t)i % bears.size()];
        if (i == 4) row = climb.empty() ? std::string(" ") + bears[2] + " " : " * ";
        r.insert(r.begin(), row);
    }
    return r;
}
Rows looks(const Thing& t) {
    if (t.kind == "seed" && t.mode == Lying && t.landed)
        return grown(t, t.on.empty() ? nullptr : sprites::findWindow ? sprites::findWindow(t.on) : nullptr, nowMs() - t.landed);
    return rowsOf(t.text);
}

std::string spriteOf(const Thing& t) { return "thing:" + t.id; }
void hide(const Thing& t) { sprites::command("sprite_clear", {{"name", spriteOf(t)}}); }
void draw(const Thing& t, const KV& more = {}) {
    const Rows r = looks(t);
    KV kv{{"name", spriteOf(t)}, {"text", join(r)}, {"fg", std::to_string(t.fg)}, {"win", t.on}, {"ink", t.ink}, {"paper", t.paper}};
    const int top = (int)r.size() - 1;
    kv["x"] = std::to_string(t.on.empty() ? t.x + api_pan_x() : t.relX);
    kv["y"] = std::to_string((t.on.empty() ? t.y + api_pan_y() : t.relY) - top);
    kv["air"] = t.on.empty() || !t.inside ? "1" : "0";
    for (const auto& m : more) kv[m.first] = m.second;
    sprites::command("sprite", kv);
}

void bind(Thing& t, TWwdosApp& app, TWindow* w, bool inside) {
    t.on = ww::deskIdOf(app, w);
    t.inside = inside;
    t.relX = t.x - w->origin.x - 1;
    t.relY = t.y - w->origin.y - 1;
}

// ---------------------------------------------------------------- shared values

std::string setShared(TWwdosApp& app, const std::string& key, const std::string& value, const std::string& by, int n) {
    if (!word(key) || !word(value)) return "err key and value are up to 24 letters, digits, '.', '-' or '_'";
    Shared& s = g_shared[key];
    if (n && n < s.n) return "err an older value";             // n counts the changes, on every desk that shares it
    const bool same = s.value == value;
    s.value = value;
    s.by = by;
    s.n = n ? n : s.n + 1;
    if (same) return "ok";
    for (const auto& w : g_wires) {
        if (w.key != key) continue;
        std::vector<std::string> ids;
        TDeskTop* d = TProgram::deskTop;
        if (TView* v = d ? d->first() : nullptr) do {
            auto* win = dynamic_cast<TWindow*>(v);
            const std::string id = win && !deskmosh::isShard(win) ? ww::deskIdOf(app, win) : "";
            if (!id.empty() && (w.type == id || typeOf(win) == w.type || titleWord(win) == w.type)) ids.push_back(id);
            v = v->next;
        } while (v != d->first());
        for (const auto& id : ids) {
            std::string run = w.run;
            for (size_t p; (p = run.find("{}")) != std::string::npos;) run.replace(p, 2, value);
            ww::deskRun(app, "cmd:" + run + " id=" + id);
        }
    }
    return "ok";
}

// ---------------------------------------------------------------- moving

void say(const Thing& t, const std::string& what) {
    resident::addAct(resident::Who{t.by.empty() ? "desk" : t.by, resident::Source::App}, "the " + t.name + " " + what, t.on, "ok");
}

void land(TWwdosApp& app, Thing& t, TWindow* w, bool inside) {
    t.mode = Lying;
    t.landed = nowMs();
    t.soil = w ? typeOf(w) : "desk";
    if (w) bind(t, app, w, inside);
    else t.on.clear();
    say(t, w ? (inside ? "lands in " : "lands on ") + ww::deskIdOf(app, w) + " \"" + titleOf(w) + "\"" : std::string("lands on the bare desk"));
    if (t.kind == "rain") {
        ww::deskRun(app, "cmd:weather action=front kind=rain ms=20000 from=" + std::string(t.x * 2 < deskW() ? "west" : "east"));
        t.until = nowMs() + 6000;
    }
    if (!t.key.empty()) setShared(app, t.key, t.value, t.by, 0);
    if (t.kind == "beat") t.until = nowMs() + kBeatStays;      // its value is said; a row of old beats would cover the desk
    draw(t);
}

// Over the edge: the other side has not signed yet, so it is still this desk's to lose.
void overEdge(Thing& t) {
    hide(t);
    t.mode = Held;
    t.edge = t.goal;
    t.share = std::max(0, std::min(1000, t.y * 1000 / std::max(1, deskH())));
    t.on.clear();
}

void fallFrom(Thing& t) { t.mode = Falling; t.goal.clear(); t.soil.clear(); }

void step(TWwdosApp& app, Thing& t, double now) {
    if (t.mode == Held || t.spent) return;
    if (t.until && now >= t.until) { hide(t); t.spent = true; return; }
    TWindow* w = t.on.empty() ? nullptr : ww::deskFind(app, t.on);
    if (!t.on.empty()) {
        if (!w) { t.on.clear(); t.inside = false; fallFrom(t); draw(t); return; }   // closed under it: down it comes
        t.x = w->origin.x + 1 + t.relX;
        t.y = w->origin.y + 1 + t.relY;
    }
    if (t.mode == Lying) {
        if (t.kind != "seed" || now < t.at || now - t.landed > kGrow * 7) return;
        t.at = now + kGrow / 2;
        draw(t);
        return;
    }
    if (now < t.at) return;
    const int wide = widthOf(looks(t));
    if (t.mode == Jumping) {
        TWindow* to = ww::deskFind(app, t.goal);
        if (!to) { fallFrom(t); return; }
        t.x = std::max(to->origin.x + 1, to->origin.x + (to->size.x - wide) / 2);
        t.y = std::max(to->origin.y + 1, to->origin.y + to->size.y / 2);
        t.goal.clear();
        t.mode = Falling;
        bind(t, app, to, true);
        draw(t);
        return;
    }
    if (t.mode == Rolling) {
        t.at = now + g.pace;
        const int dir = t.goal == "left" || (t.goal.empty() && t.steps < 0) ? -1 : 1;
        if (!t.on.empty() && t.inside) {                       // along the inside of a window, to its frame and out
            t.relX += dir;
            t.x += dir;
            if (t.relX + wide <= 0 || t.relX >= w->size.x - 2) { t.on.clear(); t.inside = false; }
            draw(t);
            return;
        }
        t.on.clear();
        t.x += dir;
        if (!t.goal.empty()) {
            if (t.x + wide <= 0 || t.x >= deskW()) { overEdge(t); return; }
        } else {
            t.steps -= dir;
            if (!t.steps) t.mode = Falling;
        }
        draw(t);
        return;
    }
    // Falling: down to the frame below it, inside a window or on top of one, or to the bottom of the desk.
    t.at = now + kFall;
    if (!t.on.empty()) {
        if (t.relY >= w->size.y - 3) { land(app, t, w, true); return; }
        ++t.relY;
        draw(t);
        return;
    }
    if (t.y >= deskH() - 1) { t.y = deskH() - 1; land(app, t, nullptr, false); return; }
    TWindow* under = windowAt(t.x, t.y + 1);
    if (under && t.y + 1 == under->origin.y) { land(app, t, under, false); return; }
    if (under && windowAt(t.x, t.y) == under) { bind(t, app, under, true); draw(t); return; }
    ++t.y;
    draw(t);
}

// ---------------------------------------------------------------- the cat goes when it is warmer next door

void lookNextDoor(double now) {
    if (!g.joined || !g.catHere || !warm::on()) return;
    if (warm::catGone()) {
        if (!g.catOut) { g.catOut = true; g.catHere = false; g.catShare = 800; }
        return;
    }
    if (warm::catLeaving()) return;
    const Next* best = nullptr;
    for (const auto& n : g.row)
        if (n.desk != g.desk && n.open && n.warmth > warm::warmest() + 15 && (!best || n.warmth > best->warmth)) best = &n;
    if (!best || !warm::catRests()) { g.warmerSince = 0; return; }
    if (!g.warmerSince) g.warmerSince = now;
    if (now - g.warmerSince < 4000) return;
    g.warmerSince = 0;
    g.catTo = best->desk;
    desk(g.catTo, g.catEdge);
    warm::catLeaves(g.catEdge == "right");
}

void tick(TWwdosApp& app) {
    if (!TProgram::deskTop) return;
    const double now = nowMs();
    for (auto& t : g_things) step(app, t, now);
    // Used up: gone at once on a desk of its own, kept until the ledger has it when the desk has joined a gap.
    g_things.erase(std::remove_if(g_things.begin(), g_things.end(), [](const Thing& t) { return t.spent && (t.sign || !g.joined); }), g_things.end());
    lookNextDoor(now);
    g_voice.tick(sound::clockMs());
}

// ---------------------------------------------------------------- commands


std::string says(const Thing& t) {
    std::string s = "a " + t.name;
    if (t.mode == Held) return s + " has gone over the " + t.edge + " edge and is not signed for yet";
    if (t.mode != Lying) return s + " is " + kModes[t.mode];
    if (t.kind == "seed" && t.landed && t.soil != "garden") s += nowMs() - t.landed > kGrow * 5 ? " has grown" : " is growing";
    else if (t.kind == "seed") s += " lies: nothing yet";
    else s += " lies";
    return s + (t.on.empty() ? " on the bare desk" : (t.inside ? " in " : " on ") + t.on);
}
std::string json(const Thing& t, bool whole) {
    std::string s = "{\"id\":" + json_quote(t.id) + ",\"hop\":" + std::to_string(t.hop) + ",\"kind\":" + json_quote(t.kind) + ",\"name\":" + json_quote(t.name) +
        ",\"by\":" + json_quote(t.by) + ",\"mode\":" + json_quote(t.spent ? "spent" : kModes[t.mode]) + ",\"on\":" + json_quote(t.on) + ",\"soil\":" + json_quote(t.soil) +
        ",\"x\":" + std::to_string(t.x) + ",\"y\":" + std::to_string(t.y) + ",\"travelled\":" + std::to_string(t.travelled) +
        ",\"says\":" + json_quote(says(t));
    if (whole) s += ",\"text\":" + json_quote(t.text) + ",\"fg\":" + std::to_string(t.fg) + ",\"ink\":" + json_quote(t.ink) + ",\"paper\":" + json_quote(t.paper) + ",\"key\":" + json_quote(t.key) + ",\"value\":" + json_quote(t.value) + (t.body.empty() ? "" : ",\"body\":" + json_quote(t.body));
    return s + "}";
}
std::string list(bool (*keep)(const Thing&), bool whole) {
    std::string s;
    size_t bodies = 0;                  // an answer stays short enough to be one message (embed/gap/wire.js); the rest comes next time
    for (const auto& t : g_things) if (keep(t) && (!whole || t.body.empty() || ++bodies <= 2)) s += (s.empty() ? "" : ",") + json(t, whole);
    return "[" + s + "]";
}
std::string sharedJson() {
    std::string s;
    for (const auto& v : g_shared)
        s += (s.empty() ? "{" : ",{") + ("\"key\":" + json_quote(v.first)) + ",\"value\":" + json_quote(v.second.value) + ",\"by\":" + json_quote(v.second.by) + ",\"n\":" + std::to_string(v.second.n) + "}";
    return "[" + s + "]";
}
std::string number(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }

// What the ledger asks for several times a second.
std::string gapState() {
    std::string out;
    for (const auto& t : g_things)
        if (t.mode == Held) out += (out.empty() ? "" : ",") + ("{\"id\":" + json_quote(t.id)) + ",\"hop\":" + std::to_string(t.hop) + ",\"edge\":" + json_quote(t.edge) + ",\"to\":" + json_quote(t.to) + ",\"at\":" + std::to_string(t.share) + "}";
    if (g.catOut) out += (out.empty() ? "" : ",") + ("{\"id\":\"scramble\",\"hop\":" + std::to_string(g.catHop)) + ",\"edge\":" + json_quote(g.catEdge) + ",\"to\":" + json_quote(g.catTo) + ",\"at\":" + std::to_string(g.catShare) + "}";
    return "{\"ok\":true,\"desk\":" + json_quote(g.desk) + ",\"joined\":" + (g.joined ? "true" : "false") + ",\"door\":" + json_quote(g.door ? "open" : "shut") +
        ",\"warmth\":" + number(warm::warmest()) + ",\"cat\":" + (g.catHere ? "true" : "false") + ",\"desks\":" + std::to_string(g.row.size()) + ",\"cols\":" + std::to_string(deskW()) +
        ",\"rows\":" + std::to_string(deskH()) + ",\"things\":" + list([](const Thing& t) { return !t.sign && !t.spent && !t.fresh; }, false) +
        ",\"made\":" + list([](const Thing& t) { return !t.sign && t.fresh; }, true) +
        ",\"spent\":" + list([](const Thing& t) { return !t.sign && !t.fresh && t.spent; }, false) +
        ",\"out\":[" + out + "],\"shared\":" + sharedJson() + "}";
}

std::string newId() {
    static std::mt19937 rng{std::random_device{}()};
    char b[24];
    std::snprintf(b, sizeof b, "%08x%03x", (unsigned)rng(), (unsigned)++g_made & 0xfff);
    return b;
}
Thing* find(const std::string& id) {
    for (auto& t : g_things) if (t.id == id) return &t;
    return nullptr;
}
int most(const Params& p, const char* k, int def, int low, int high) { return std::max(low, std::min(high, p.num(k, def))); }

// Reads kind, text, name, by, fg, key and value into t; "" or what is wrong.
std::string read(const Params& p, Thing& t) {
    t.kind = p.str("kind", "seed");
    const Kind* k = kindOf(t.kind);
    if (!k) return "err kind is seed, rain, note, drawing, beat or app";
    if (t.kind == "app") {
        t.body = p.str("body");
        if (t.body.empty() && !deskapp::shelved(p.str("called"), t.body)) return "err called= is an app of this desk: app_list has them";
        deskapp::App a;
        const std::string bad = t.body.size() > kMostBody ? "it is over 8,000 letters, too much for a disk" : a.parse(t.body);
        if (!bad.empty()) return "err " + bad;
        if (!p.has("name")) t.name = clean(a.title, 32);
    }
    t.text = join(rowsOf(p.has("text") && !p.str("text").empty() ? p.str("text") : std::string(k->text)));
    if (t.text.find_first_not_of(" \n") == std::string::npos) return "err a " + t.kind + " needs text";
    if (t.name.empty()) t.name = clean(p.str("name", k->name), 32);
    if (t.name.empty()) t.name = k->name;
    t.by = clean(p.str("by"), 24);
    t.fg = most(p, "fg", k->fg, 0, 15);
    if (t.kind == "drawing") { t.ink = colours(p.str("ink")); t.paper = colours(p.str("paper")); }
    t.key = p.str("key", t.kind == "beat" ? "tempo" : "");
    t.value = p.str("value", t.kind == "beat" ? "120" : "");
    if (!t.key.empty() && (!word(t.key) || !word(t.value))) return "err key and value are up to 24 letters, digits, '.', '-' or '_'";
    return "";
}

std::string send(TWwdosApp& app, const Params& p, Thing* t = nullptr) {
    if (!t && p.has("id")) t = find(p.str("id"));
    if (!t && !p.has("id")) for (auto& o : g_things) if (!o.sign && !o.spent && o.mode != Held) t = &o;   // the newest
    if (!t || t->sign || t->spent) return "err no thing " + p.str("id");
    if (t->mode == Held) return "err it has left already";
    const std::string to = p.str("to", "right");
    std::string edge;
    t->to.clear();
    if (const Next* n = desk(to, edge)) {
        t->to = n->desk;
        t->mode = Rolling;
        if (!t->on.empty() && !t->inside) t->on.clear();
    } else if (to == "left" || to == "right") {
        return "err there is no desk to the " + to;
    } else {
        TWindow* w = ww::deskFind(app, to);
        if (!w) return "err to is left, right, a desk of the gap or a window";
        const int wide = widthOf(looks(*t)), ms = 700;
        t->on.clear();
        t->inside = false;
        t->mode = Jumping;
        const int tx = std::max(w->origin.x + 1, w->origin.x + (w->size.x - wide) / 2), ty = std::max(w->origin.y + 1, w->origin.y + w->size.y / 2);
        t->soil.clear();
        const int high = (int)looks(*t).size() - 1;
        draw(*t, {{"to_x", std::to_string(tx + api_pan_x())}, {"to_y", std::to_string(ty + api_pan_y() - high)}, {"ms", std::to_string(ms)}, {"arc", "5"}});
        t->at = nowMs() + ms;
    }
    t->goal = edge.empty() ? to : edge;
    t->landed = 0;
    t->soil.clear();
    say(*t, "sets out for " + to);
    return "{\"ok\":true,\"id\":" + json_quote(t->id) + ",\"to\":" + json_quote(to) + "}";
}

std::string make(TWwdosApp& app, const Params& p) {
    if (g_things.size() >= kMostThings) return "err there are " + std::to_string(kMostThings) + " things here already";
    Thing t;
    std::string err = read(p, t);
    if (!err.empty()) return err;
    if (t.by.empty()) t.by = resident::currentWho().actor;
    t.id = newId();
    const int wide = widthOf(rowsOf(t.text));
    const std::string win = p.str("win");
    if (!win.empty()) {
        TWindow* w = ww::deskFind(app, win);
        if (!w) return "err no window " + win;
        t.x = w->origin.x + 1 + most(p, "x", (w->size.x - 2 - wide) / 2, 0, std::max(0, w->size.x - 3));
        t.y = w->origin.y + 1 + most(p, "y", 0, 0, std::max(0, w->size.y - 3));
        bind(t, app, w, true);
    } else {
        t.x = most(p, "x", (deskW() - wide) / 2, 0, std::max(0, deskW() - 1));
        t.y = most(p, "y", 0, 0, std::max(0, deskH() - 1));
    }
    g_things.push_back(t);
    draw(g_things.back());
    if (!p.str("to").empty()) return send(app, p, &g_things.back());
    return "{\"ok\":true,\"id\":" + json_quote(t.id) + "}";
}

// Puts an app that crossed on this desk's shelf and opens it. It is from whoever sent it, so it asks before it is heard or
// leaves words (docs/desk-apps.md).
std::string openThing(TWwdosApp& app, Thing* t) {
    if (!t || t->mode == Held) return "err no thing with that id here";
    if (t->body.empty()) return "err there is nothing in a " + t->kind + " to open";
    const std::string kept = ww::deskRun(app, "app_write", {{"text", t->body}, {"from", t->by.empty() ? "another desk" : t->by}});
    if (kept.compare(0, 3, "err") == 0) return kept;
    return ww::deskRun(app, "open_app", {{"called", json_string_field(kept, "called")}});
}

// ---------------------------------------------------------------- hands: whose mouse is where

// hands=who:x:y,... shows the hands of others over this desk, 0 to 1000 across and down. The answer has this person's own; held
// at the edge of the screen it is just inside the desk next door.
std::string hands(const Params& p) {
    static bool every = false;                                 // whether the terminal tells of a mouse with no button down
    g.handsAsked = nowMs();
    if (!every) { every = true; deskstatus::emit("\x1b[?1003h"); }
    if (p.has("hands")) {
        std::vector<std::string> now;
        std::istringstream in(p.str("hands"));
        for (std::string one; std::getline(in, one, ',') && now.size() < 60;) {
            const size_t a = one.find(':'), b = one.find(':', a + 1);
            if (a == std::string::npos || b == std::string::npos || !word(one.substr(0, a))) return "err hands is who:x:y, one after another";
            const int x = std::atoi(one.c_str() + a + 1), y = std::atoi(one.c_str() + b + 1);
            const std::string who = one.substr(0, a);
            now.push_back(who);
            const int wide = (int)who.size() + 2, cx = std::max(0, std::min(deskW() - 1, x * deskW() / 1000)), cy = std::max(0, std::min(deskH() - 1, y * deskH() / 1000));
            const bool left = cx + wide > deskW();             // near the right edge the name goes before the hand
            sprites::command("sprite", {{"name", "hand:" + who}, {"text", left ? who + " \xE2\x96\xB2" : "\xE2\x96\xB2 " + who}, {"fg", "15"}, {"bg", std::to_string(1 + mix(who) % 6)},
                {"x", std::to_string((left ? cx - wide + 1 : cx) + api_pan_x())}, {"y", std::to_string(cy + api_pan_y())}, {"air", "2"}, {"front", "1"}, {"solid", "1"}});
        }
        for (const auto& who : g.hands) if (std::find(now.begin(), now.end(), who) == now.end()) sprites::command("sprite_clear", {{"name", "hand:" + who}});
        g.hands = now;
    }
    if (g.handX < 0) return "{\"ok\":true}";
    std::string on;
    int x = g.handX * 1000 / std::max(1, deskW() - 1);
    const int y = std::max(0, std::min(1000, g.handY * 1000 / std::max(1, deskH() - 1)));
    if (g.joined && (g.handX == 0 || g.handX >= deskW() - 1)) {
        const bool right = g.handX > 0;
        const size_t next = g.here + (right ? 1 : -1);         // before the first there is a very large number
        if (next < g.row.size() && g.row[next].open) { on = g.row[next].desk; x = right ? 0 : 1000; }
    }
    return "{\"ok\":true,\"hand\":{\"x\":" + std::to_string(x) + ",\"y\":" + std::to_string(y) + ",\"on\":" + json_quote(on) + "}}";
}
void afterEvent(TWwdosApp& app, TEvent& e) {
    if (!(e.what & evMouse) || !TProgram::deskTop) return;
    const TPoint at = TProgram::deskTop->makeLocal(e.mouse.where);
    g.handX = std::max(0, std::min(deskW() - 1, at.x));
    g.handY = at.y;
    if (e.what != evMouseDown || !(e.mouse.eventFlags & meDoubleClick)) return;
    for (auto& t : g_things)
        if (!t.body.empty() && t.mode == Lying && at.y == t.y && at.x >= t.x && at.x < t.x + widthOf(looks(t))) { openThing(app, &t); e.what = evNothing; return; }
}

std::string take(const Params& p) {
    const std::string id = p.str("id"), edge = p.str("edge", "left");
    const int hop = p.num("hop");
    if (!g.joined) return "err not joined";
    if (!word(id, 32) || (edge != "left" && edge != "right")) return "err a thing needs an id and an edge";
    const bool lies = p.on("lies");                            // it was here before the desk was reloaded
    if (id == "scramble") {
        if (hop <= g.catHop && g.catHere) return "ok already";
        if (hop < g.catHop) return "err an old crossing";
        if (!lies && !g.door && !p.on("home")) return "err shut";
        g.catHop = hop;
        g.catHere = true;
        g.catOut = false;
        warm::catComes(edge == "right");
        return "ok signed";
    }
    Thing* old = find(id);
    if (old && hop <= old->hop) return old->mode == Held ? "err an old crossing" : "ok already";
    if (!old && !lies && !g.door && !p.on("home")) return "err shut";   // its own thing always comes home
    if (!old && g_things.size() >= kMostThings) return "err full";
    Thing t;
    const std::string err = read(p, t);
    if (!err.empty()) return err;
    t.id = id;
    t.hop = hop;
    t.travelled = most(p, "travelled", 0, 0, 9999);
    t.fresh = false;
    const int wide = widthOf(rowsOf(t.text)), dir = edge == "left" ? 1 : -1;
    t.y = std::max((int)rowsOf(t.text).size() - 1, std::min(deskH() - 1, most(p, "at", 500, 0, 1000) * deskH() / 1000));
    if (lies) { t.x = (int)(mix(id) % (unsigned)std::max(1, deskW() - wide)); t.y = std::max((int)rowsOf(t.text).size() - 1, 0); }
    else {
        t.x = edge == "left" ? 1 - wide : deskW() - 1;
        t.mode = Rolling;
        t.steps = dir * (wide + deskW() / 6 + (int)(mix(id + p.str("hop")) % (unsigned)std::max(1, deskW() / 2)));
        if (g.stop >= 0 && g.stop != t.x) t.steps = std::min(g.stop, std::max(0, deskW() - wide)) - t.x;
    }
    if (old) *old = t;
    else g_things.push_back(t);
    draw(t);
    say(t, "arrives from the " + edge);
    return "ok signed";
}

void hum() {
    sound::Note n;
    sound::softPatch("hum", n.patch);
    double at = sound::clockMs();
    static const int notes[] = {64, 67, 62};
    for (int m : notes) { n.midi = m; n.vel = 26; n.durMs = 700; g_voice.at(at, n, g.desk.empty() ? "desk" : g.desk, "hum"); at += 820; }
}

// A sign for something that happened to a neighbour (docs/crossings.md § On chain): it belongs to this desk alone.
std::string sign(TWwdosApp& app, const Params& p) {
    const std::string kind = p.str("kind"), about = clean(p.str("about"), 32);
    if (kind == "hum") { hum(); return "ok"; }
    if (kind != "light" && kind != "cup") return "err kind is light, hum or cup";
    const std::string id = kind + "-" + std::to_string(mix(about) % 100000);
    if (Thing* t = find(id)) { t->until = nowMs() + std::max(1, p.num("ms", 86400000)); return "ok already"; }
    if (g_things.size() >= kMostThings) return "err full";
    Thing t;
    t.id = id;
    t.kind = "drawing";
    t.sign = true;
    t.fresh = false;
    t.fg = kind == "light" ? 14 : 15;
    t.text = kind == "light" ? "\\|/\n(_)" : "c[_]";
    t.name = kind + (about.empty() ? "" : " for " + about);
    t.x = kind == "cup" ? (p.str("side", "right") == "left" ? 0 : deskW() - 4) : deskW() / 2;
    t.y = kind == "cup" ? deskH() - 1 : 1;
    if (kind == "light")                                       // in one window: the one in front
        if (auto* w = dynamic_cast<TWindow*>(TProgram::deskTop->current)) { t.x = w->origin.x + std::max(1, w->size.x - 6); t.y = std::max(1, w->origin.y - 1); }
    t.until = nowMs() + std::max(1, p.num("ms", 86400000));
    g_things.push_back(t);
    draw(t);
    (void)app;
    return "ok";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    if (name == "things") return "{\"ok\":true,\"things\":" + list([](const Thing&) { return true; }, true) + ",\"shared\":" + sharedJson() + "}";
    if (name == "thing_make") return make(app, p);
    if (name == "thing_send") return send(app, p);
    if (name == "thing_open") return openThing(app, find(p.str("id")));
    if (name == "thing_mend") {
        Thing* t = find(p.str("id"));
        if (!t || t->sign || t->spent || t->mode == Held) return "err no thing " + p.str("id") + " here";
        const std::string text = join(rowsOf(p.str("text", t->text.c_str())));
        if (text.find_first_not_of(" \n") == std::string::npos) return "err a thing needs text";
        t->text = text;
        if (t->kind == "drawing" && p.has("ink")) t->ink = colours(p.str("ink"));
        if (t->kind == "drawing" && p.has("paper")) t->paper = colours(p.str("paper"));
        if (p.has("name") && !clean(p.str("name"), 32).empty()) t->name = clean(p.str("name"), 32);
        t->fresh = true;                                       // the ledger writes down what it is now
        draw(*t);
        return "ok";
    }
    if (name == "thing_drop") {
        Thing* t = find(p.str("id"));
        if (!t || t->mode == Held) return "err no thing " + p.str("id") + " to put away";
        hide(*t);
        t->spent = true;
        return "ok";
    }
    if (name == "share") {
        if (!p.has("key")) return "{\"ok\":true,\"shared\":" + sharedJson() + "}";
        return setShared(app, p.str("key"), p.str("value"), g.desk.empty() ? resident::currentWho().actor : g.desk, 0);
    }
    if (name == "wire") {
        if (!p.has("key")) {
            std::string s;
            for (const auto& w : g_wires) s += (s.empty() ? "{" : ",{") + ("\"key\":" + json_quote(w.key)) + ",\"to\":" + json_quote(w.type) + ",\"run\":" + json_quote(w.run) + "}";
            return "{\"ok\":true,\"wires\":[" + s + "]}";
        }
        const std::string key = p.str("key"), to = p.str("to"), run = p.str("run");
        if (!word(key) || !word(to)) return "err wire needs key= and to=<window type, title or id>";
        g_wires.erase(std::remove_if(g_wires.begin(), g_wires.end(), [&](const Wire& w) { return w.key == key && w.type == to; }), g_wires.end());
        if (run.empty()) return "ok";                          // no command: the wire is taken out
        if (run.find("{}") == std::string::npos || run.size() > 120 || run.find('\n') != std::string::npos) return "err run is a command line with {} where the value goes";
        if (g_wires.size() >= 32) return "err 32 wires are enough";
        g_wires.push_back({key, to, run});
        return "ok";
    }
    if (name == "gap_door") {
        if (p.has("open")) { g.door = p.on("open"); }
        else if (p.on("toggle")) g.door = !g.door;
        if (p.has("pace")) g.pace = most(p, "pace", 90, 20, 1000);
        if (p.has("stop")) g.stop = most(p, "stop", -1, -1, 500);
        return std::string("{\"ok\":true,\"door\":\"") + (g.door ? "open" : "shut") + "\"}";
    }
    if (name == "gap_state") return gapState();
    if (name == "gap_join") {
        if (!word(p.str("desk"))) return "err desk is a short name";
        if (!g.joined) { g.catHere = g.catOut = false; g.catHop = 0; for (auto& t : g_things) t.fresh = true; warm::catElsewhere(true); }
        g.joined = true;
        g.desk = p.str("desk");
        return gapState();
    }
    if (name == "gap_row") {                                   // desks=wib:1:30,wob:0:0 - a name, its door, its warmth
        std::vector<Next> row;
        std::istringstream in(p.str("desks"));
        for (std::string one; std::getline(in, one, ',') && row.size() < 64;) {
            const size_t a = one.find(':'), b = one.find(':', a + 1);
            if (a == std::string::npos || b == std::string::npos || !word(one.substr(0, a))) return "err desks is name:open:warmth, one after another";
            row.push_back({one.substr(0, a), one[a + 1] == '1', (double)std::max(0, std::min(100, std::atoi(one.c_str() + b + 1)))});
        }
        g.row = row;
        g.here = 0;
        while (g.here < row.size() && row[g.here].desk != g.desk) ++g.here;
        return "ok";
    }
    if (name == "gap_leave") {
        g.joined = false;
        g.row.clear();
        for (auto& t : g_things) if (t.mode == Held) { t.y = std::max(0, t.y); t.x = t.edge == "left" ? 0 : deskW() - widthOf(rowsOf(t.text)); fallFrom(t); }
        g.catOut = g.catHere = false;
        warm::catElsewhere(false);
        return "ok";
    }
    if (name == "gap_known") {
        Thing* t = find(p.str("id"));
        if (t) t->fresh = false;
        return t ? "ok" : "err no thing " + p.str("id");
    }
    if (name == "gap_take") return take(p);
    if (name == "gap_gone") {                                  // signed for elsewhere, used up, or never here
        const std::string id = p.str("id");
        if (id == "scramble") { if (p.num("hop") >= g.catHop) { g.catHop = p.num("hop"); g.catOut = g.catHere = false; warm::catElsewhere(true); } return "ok"; }
        Thing* t = find(id);
        if (t && p.on("back")) {                               // the ledger does not carry it: it stays here
            if (t->mode == Held) { t->x = t->edge == "left" ? 0 : deskW() - widthOf(rowsOf(t->text)); fallFrom(*t); }
            return "ok";
        }
        if (t && p.num("hop") < t->hop) return "err an old crossing";
        if (t) { hide(*t); g_things.erase(g_things.begin() + (t - g_things.data())); }
        return "ok";
    }
    if (name == "gap_value") return setShared(app, p.str("key"), p.str("value"), clean(p.str("by"), 24), p.num("n"));
    if (name == "gap_sign") return sign(app, p);
    if (name == "gap_hands") return hands(p);
    *handled = false;
    return "";
}

}  // namespace

WW_DESK_FEATURE(crossing) {
    f.commands = {
        {"things", "The things on this desk that can cross (docs/crossings.md), where each is and what it is doing, and the shared values", false},
        {"thing_make", "Put a thing on the desk: kind=seed|rain|note|drawing|beat|app [text= name= fg=0..15 win= x= y= key= value=]. It falls and lands: a seed grows by what it lands on, rain rains, a beat sets a shared value, an app (called=) is a disk to open. to= sends it on at once", false},
        {"thing_send", "Send a thing: to=<window> jumps into it, to=left|right or to=<desk> rolls off the edge to another desk [id=, else the newest]", false},
        {"thing_open", "Take the app that came on a disk: id=. It goes on this desk's shelf and opens; it asks before it is heard or leaves words", false},
        {"thing_mend", "Change what a thing here looks like or is called: id= [text=] [name=]", false},
        {"thing_drop", "Put a thing away for good: id=", false},
        {"share", "Set a value that windows and neighbouring desks can follow: key=tempo value=128. With no key: every shared value", false},
        {"wire", "Let a window follow a shared value: key=tempo to=<window type, id or title as one word: tea-timer> run='tr808 action=tempo bpm={}' (no run= takes the wire out; no key= lists them). Only this desk's own wires decide what a value does here", false},
        {"gap_door", "Open or shut this desk's door to things from other desks: open=1|0, or toggle=1. What is already here may leave, and its own things may come home. stop=<column> is where arrivals come to rest, stop=-1 lets each find its own; pace=<ms> is the time a thing takes over a cell", false},
        {"gap_state", "What the ledger that links desks reads: the door, warmth, things here, made, used up and gone over an edge. Changes nothing", false},
        {"gap_join", "This desk joins a gap as desk=<name> (sent by the program that links desks, embed/gap/)", false},
        {"gap_row", "The desks of the gap from left to right, this one too: desks=name:open:warmth,name:open:warmth,...", false},
        {"gap_leave", "This desk leaves the gap; what it had sent off and nobody signed for comes back", false},
        {"gap_known", "The ledger has written down a thing made here: id=", false},
        {"gap_take", "A thing arrives: id= hop= kind= text= name= by= edge=left|right at=0..1000. Answers 'ok signed', 'ok already', 'err shut' or 'err full'", false},
        {"gap_gone", "A thing was signed for elsewhere or is used up: id= hop=. back=1 gives it back to this desk instead", false},
        {"gap_value", "A shared value from another desk: key= value= by= n=", false},
        {"gap_sign", "Something happened to a neighbour: kind=light|hum|cup about= [ms= side=]", false},
        {"gap_hands", "The hands of others over this desk: hands=who:x:y,... in thousandths of it. Answers with where this person's own is", false},
    };
    f.exec = exec;
    f.says = [](const std::string& name, const KV&) {
        return name == "things" || name.compare(0, 4, "gap_") == 0 ? std::string() : name;
    };
    f.menu = {{"Drop a se~e~d", "thing_make kind=seed"}, {"Send it right", "thing_send to=right"},
              {"Send it left", "thing_send to=left"}, {"Door to other des~k~s", "gap_door toggle=1"}};
    f.start = [](TWwdosApp&) { if (const char* d = std::getenv("WWDOS_GAP_DOOR")) g.door = std::string(d) != "shut"; };
    f.tick = tick;
    f.afterEvent = afterEvent;
    f.stop = [](TWwdosApp&) { if (g.handsAsked) deskstatus::emit("\x1b[?1003l"); };
}
