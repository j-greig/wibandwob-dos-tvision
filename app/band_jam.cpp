// The band by itself, and with whoever joins in: action=open|jam|play|stop|tempo|state of the band command. A tune is
// eight parts of four bars, dealt again each time round. On the last sixteenth of a bar the three players decide what
// they do in the next one, and do it with the same commands anyone else has. Guide: docs/band.md.
#include "band.h"

#define Uses_TProgram
#define Uses_TDeskTop
#include "synth_panel.h"

#include <algorithm>
#include <map>
#include <random>

#include "command_params.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "sound/sound_host.h"
#include "tr808_view.h"

namespace {

using KV = std::map<std::string, std::string>;
enum { WIB, WOB, CAT, SEATS };
struct Seat { const char* who; const char* machine; };
const Seat kSeat[SEATS] = {{"wib", "tr808"}, {"wob", "tb303"}, {"scramble", "ms20"}};
const int kPartBars = 4, kParts = 8, kPatience = 8;

// How each part of the tune is played. drums: 0 none, 1 hats, 2 the beat, 3 all of it. bass, cat: 0 rests. open: where
// Wob's cutoff is heading.
struct Part { const char* name; int drums, bass, open, cat; };
const Part kTune[kParts] = {
    {"purr", 0, 0, 10, 1}, {"beat", 2, 0, 12, 0}, {"bass", 2, 1, 40, 0}, {"open up", 3, 1, 62, 1},
    {"cat", 3, 1, 34, 2}, {"thin air", 1, 1, 78, 1}, {"all of us", 3, 2, 60, 2}, {"going home", 2, 1, 18, 0}};

struct Jam {
    bool on = false;
    TWwdosApp* app = nullptr;
    int bar = -1;                      // since the tune began
    bool due = false, mine = false;
    int away[SEATS] = {};              // bars until its player comes back; 0: it plays
    std::string hand[SEATS];           // who has it meanwhile
    std::string beat, line, patch;
    std::mt19937 rng;
} jam_;

int roll(int n) { return (int)(jam_.rng() % (unsigned)n); }
template <size_t N> std::string deal(const char* const (&from)[N], const std::string& notThis) {
    std::string s;
    do s = from[roll((int)N)]; while (s == notThis);
    return s;
}

TTR808Window* drums() {
    if (TDeskTop* d = TProgram::deskTop)
        if (TView* v = d->first()) do { if (auto* w = dynamic_cast<TTR808Window*>(v)) return w; v = v->next; } while (v != d->first());
    return nullptr;
}

void act(int seat, KV kv) {
    if (jam_.away[seat]) return;
    jam_.mine = true;
    ww::deskRunAs(*jam_.app, kSeat[seat].machine, kv, {kSeat[seat].who, resident::Source::Resident});
    jam_.mine = false;
}
void sound(std::initializer_list<const char*> which, bool on) {
    for (const char* v : which) act(WIB, {{"action", "mute"}, {"instrument", v}, {"on", on ? "0" : "1"}});
}

void wib(const Part& p, int bar) {
    if (bar == 0) {
        static const char* const beats[] = {"house", "deep-house", "planet-rock", "electro-funk", "rock-the-planet", "dirty-house", "french-house"};
        if (p.drums == 2 && (jam_.beat.empty() || jam_.bar % (kParts * kPartBars) == kPartBars)) {
            jam_.beat = deal(beats, jam_.beat);
            act(WIB, {{"action", "load_preset"}, {"preset", jam_.beat}, {"keep_tempo", "1"}});
        }
        sound({"bd", "sd", "cp", "lt", "mt", "ht"}, p.drums >= 2);
        sound({"cb", "rs", "ma", "cy"}, p.drums >= 3);
        sound({"ch", "oh"}, p.drums >= 1);
        act(WIB, {{"action", p.drums ? "play" : "stop"}});
        if (p.drums == 3) act(WIB, {{"action", "set_param"}, {"instrument", "bd"}, {"param", "decay"}, {"value", std::to_string(35 + roll(60))}});
    }
    if (p.drums >= 2 && bar == kPartBars - 1) {
        act(WIB, {{"action", "fill"}, {"which", std::to_string(1 + roll(4))}});
        act(WIB, {{"action", "fill"}});
    }
    if (p.drums == 3 && bar == 2) sound({roll(2) ? "cb" : "ch"}, roll(2));
}

void wob(const Part& p, int bar) {
    const std::string partMs = std::to_string((int)(kPartBars * 240000.0 / band::tempo()));
    if (bar == 0) {
        if (!p.bass) { act(WOB, {{"action", "stop"}}); return; }
        static const char* const lines[] = {"kettle", "wet stairs", "the goose", "long corridor", "argument", "one note", "cellar light"};
        if (jam_.line.empty() || p.bass == 2 || roll(3) == 0) jam_.line = deal(lines, jam_.line);
        act(WOB, {{"action", "preset"}, {"preset", jam_.line}});
        act(WOB, {{"action", "play"}});
        act(WOB, {{"action", "set"}, {"cutoff", std::to_string(p.open + roll(12))}, {"resonance", std::to_string(60 + roll(36))},
                  {"env_mod", std::to_string(35 + roll(45))}, {"decay", std::to_string(20 + roll(60))}, {"echo", p.drums < 2 ? "45" : std::to_string(roll(22))}, {"over", partMs}});
    } else if (p.bass == 2 && bar == 2) act(WOB, {{"action", "transpose"}, {"by", roll(2) ? "3" : "5"}});
    else if (p.bass && roll(3) == 0) {
        const int s = roll(16);
        act(WOB, {{"action", "step"}, {"step", std::to_string(s)}, {"accent", roll(2) ? "1" : "0"}, {"slide", roll(2) ? "1" : "0"}});
    }
}

// She does little, and means it.
void scramble(const Part& p, int bar) {
    if (bar == 0) {
        act(CAT, {{"action", "stop"}});
        act(CAT, {{"action", "quiet"}});
        if (!p.cat) return;
        const bool alone = p.drums == 0;
        static const char* const some[] = {"the right note", "weather", "someone at the door", "purr"};
        static const char* const lots[] = {"mice", "kettle news", "talking drum", "mice"};
        jam_.patch = alone ? "purr" : p.cat == 2 ? deal(lots, jam_.patch) : deal(some, jam_.patch);
        act(CAT, {{"action", "patch"}, {"patch", jam_.patch}});
        act(CAT, {{"action", "set"}, {"volume", alone ? "80" : "56"}});
        if (jam_.patch == "purr") act(CAT, {{"action", "cat"}, {"sound", "purr"}});
        act(CAT, {{"action", "play"}});
    } else if (p.cat == 2 && bar == 2) {
        act(CAT, {{"action", "stop"}});
        jam_.patch = "copycat";
        act(CAT, {{"action", "patch"}, {"patch", "copycat"}});
        act(CAT, {{"action", "cat"}, {"sound", roll(2) ? "meow" : "mrrp"}});
    } else if (p.cat == 2 && bar == 3) act(CAT, {{"action", "cat"}, {"sound", roll(2) ? "meow" : "mrrp"}});
}

const Part& part() { return kTune[(std::max(0, jam_.bar) / kPartBars) % kParts]; }

void nextBar() {
    ++jam_.bar;
    const int bar = jam_.bar % kPartBars;
    for (int s = 0; s < SEATS; ++s) if (jam_.away[s] > 1 || (jam_.away[s] == 1 && bar == 0)) {
        if (--jam_.away[s] == 0) {
            jam_.hand[s].clear();
            if (s == WIB) { jam_.beat.clear(); if (auto* w = drums()) w->view()->playedBy("wib"); }
        }
    }
    wib(part(), bar);
    wob(part(), bar);
    scramble(part(), bar);
}

void start(TWwdosApp& app, unsigned seed) {
    jam_ = {};
    jam_.on = true;
    jam_.app = &app;
    jam_.rng.seed(seed);
    nextBar();
}

// The three side by side when there is room, one over another when that fits, and else overlapping with every title bar in sight.
void open(TWwdosApp& app) {
    const TPoint desk = TProgram::deskTop->size;
    const bool wide = desk.x >= 160 && desk.y >= 50, tall = desk.y >= 75;
    const int at[SEATS][2] = {{0, 0}, {0, wide || tall ? 25 : 2}, {wide ? 80 : 0, wide ? 0 : tall ? 50 : 4}};
    for (int s = 0; s < SEATS; ++s) {
        const bool there = s == WIB ? drums() != nullptr : !synthPanels(kSeat[s].machine).empty();
        if (!there) ww::deskRun(app, std::string("open_") + kSeat[s].machine, {{"x", std::to_string(at[s][0])}, {"y", std::to_string(at[s][1])}});
    }
}

std::string quoted(const std::string& s) { return "\"" + sound::jsonEscape(s) + "\""; }

std::string state(TWwdosApp& app) {
    std::string who;
    auto add = [&](TWindow* w, const std::string& what, const std::string& by, bool waits) {
        who += std::string(who.empty() ? "" : ",") + "{\"id\":" + quoted(w ? ww::deskIdOf(app, w) : "") + ",\"plays\":" + quoted(what) + ",\"who\":" + quoted(by) + ",\"waiting\":" + (waits ? "true" : "false") + "}";
    };
    if (TDeskTop* d = TProgram::deskTop)
        if (TView* v = d->first()) do {
            if (auto* w = dynamic_cast<TTR808Window*>(v)) if (w->view()->engine().playing() || band::drumWaiting(w->view())) add(w, "tr808", w->view()->startedBy(), !w->view()->engine().playing());
            v = v->next;
        } while (v != d->first());
    for (band::Player* p : band::players()) {
        auto* v = dynamic_cast<TView*>(p);
        add(v ? dynamic_cast<TWindow*>(v->owner) : nullptr, p->bandName(), p->bandWho(), band::waiting(p));
    }
    std::string jam = "null";
    if (jam_.on) {
        jam = "{\"part\":" + quoted(part().name) + ",\"bar\":" + std::to_string(jam_.bar % kPartBars + 1) + ",\"of\":" + std::to_string(kPartBars) + ",\"taken\":{";
        std::string taken;
        for (int s = 0; s < SEATS; ++s) if (jam_.away[s]) taken += std::string(taken.empty() ? "" : ",") + quoted(kSeat[s].machine) + ":" + quoted(jam_.hand[s]);
        jam += taken + "}}";
    }
    return "{\"ok\":true,\"running\":" + std::string(band::running() ? "true" : "false") + ",\"tempo\":" + std::to_string(band::tempo()) + ",\"step\":" + std::to_string(band::step()) +
           ",\"players\":[" + who + "],\"jam\":" + jam + "}";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = name == "band";
    if (!*handled) return "";
    const Params p(kv);
    const std::string action = p.str("action", "state");
    const int bpm = p.num("bpm", p.num("tempo", p.num("value", action == "tempo" ? 0 : band::tempo())));
    if (bpm < 35 || bpm > 300) return "err bpm is 35-300";
    if (action == "tempo") band::setTempo(bpm);
    else if (action == "open") open(app);
    else if (action == "jam") {
        open(app);
        band::setTempo(bpm);
        start(app, p.has("seed") ? (unsigned)p.num("seed") : (unsigned)ww::dice());
        if (p.has("from")) {                          // straight to a part of the tune
            const std::string from = p.str("from");
            int at = -1;
            for (int i = 0; i < kParts; ++i) if (from == kTune[i].name) at = i;
            if (at < 0) { jam_.on = false; return "err from is purr|beat|bass|open up|cat|thin air|all of us|going home"; }
            jam_.bar = at * kPartBars - 1;
            nextBar();
        }
    } else if (action == "play" || action == "stop") {
        // every instrument on the desk, the drum machine first so it keeps the time
        jam_.on = false;
        jam_.mine = true;
        for (const Seat& s : kSeat) ww::deskRun(app, s.machine, {{"action", action}, {"all", "1"}});
        if (action == "stop" && !synthPanels("ms20").empty()) ww::deskRun(app, "ms20", {{"action", "quiet"}});
        jam_.mine = false;
    } else if (action != "state") return "err action is open|jam|play|stop|tempo|state";
    return state(app);
}

}  // namespace

namespace band {

void jamStep(int step) { if (jam_.on && step == kBar - 1) jam_.due = true; }

void jamPoll() {
    if (!jam_.on || !TProgram::deskTop) return;
    if (jam_.due) { jam_.due = false; nextBar(); return; }
    if (!anyone() && !jam_.away[WIB] && !jam_.away[WOB] && !jam_.away[CAT]) jam_.on = false;      // somebody stopped the lot
}

void touched(const std::string& machine) {
    if (!jam_.on || jam_.mine) return;
    for (int s = 0; s < SEATS; ++s) if (machine == kSeat[s].machine) {
        jam_.away[s] = kPatience;
        jam_.hand[s] = sound::currentActor();
        if (s == WIB) if (auto* w = drums()) w->view()->playedBy(jam_.hand[s]);
    }
}

}  // namespace band

WW_DESK_FEATURE(band) {
    f.commands = {{"band", "The TR-808, TB-303 and MS-20 as one band on one clock: action=jam (Wib, Wob and Scramble play them by themselves; touch a machine, by hand, MIDI or command, and it is yours until you leave it alone for eight bars) "
                           "[tempo= seed= from=purr|beat|bass|open up|cat|thin air|all of us|going home]|open (all three)|play (all that are open)|stop|tempo bpm=|state (who plays what, the step, who waits for the bar, the part of the tune)", false}};
    f.exec = exec;
    f.menu = {{"The ~B~and plays", "band action=jam"}};
}
