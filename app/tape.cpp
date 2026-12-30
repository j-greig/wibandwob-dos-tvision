// The recorder, the reader, the fork and the export. The window is tape_window.cpp.
#include "desk_clock.h"
#include "tape.h"

#define Uses_TEvent
#define Uses_TKeys
#define Uses_TProgram
#define Uses_TDeskTop
#include "wwdos_app.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <set>

#include "command_params.h"
#include "command_scope.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "resident_life.h"
#include "resident_overlay.h"
#include "screen_text.h"

namespace tape {
namespace {

using KV = std::map<std::string, std::string>;
using Clock = ww::Clock;

const double kDeskEvery = 5;                 // seconds between looks at the workspace; it is written when it changed
const double kDeskAfterKey = 0.7;
const long long kMostBytes = 256ll << 20;    // then the tape ends by itself
const size_t kKeepEvery = 200;               // frames between kept pictures

double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

// ---------------------------------------------------------------- recording

struct Recorder {
    ww::ScreenCast film;
    Clock::time_point began;
    double lasted = 0;                       // seconds of the tape that stopped last
    double period = 0.1, nextFrame = 0, nextDesk = 0;
    std::string name, lastDesk;
    long acts = 0, inputs = 0;
    resident::TOverlayCell* lamp = nullptr;
} g_rec;
TWwdosApp* g_app = nullptr;

double now() { return since(g_rec.began); }

void lamp(bool on) {                         // a red dot at the right end of the menu bar while a tape runs
    if (!on) { if (g_rec.lamp) TObject::destroy(g_rec.lamp); g_rec.lamp = nullptr; return; }
    g_rec.lamp = new resident::TOverlayCell(TRect(TScreen::screenWidth - 2, 0, TScreen::screenWidth - 1, 1));
    g_rec.lamp->text = "\xE2\x97\x8F";
    g_rec.lamp->attr = TColorAttr(TColorBIOS(12), TColorBIOS(7));
    TProgram::application->insert(g_rec.lamp);
}

void noteDesk() {
    const std::string desk = g_app->buildWorkspaceJson();
    std::string still = desk;                // the time of day in it is not a change
    const size_t a = still.find("\"timestamp\"");
    if (a != std::string::npos) still.erase(a, still.find('\n', a) - a);
    if (still == g_rec.lastDesk) return;
    g_rec.lastDesk = still;
    g_rec.film.note(now(), 's', desk);
}

void onCommand(const std::string& name, const KV& kv, const resident::Who& who, const std::string& resp) {
    if (!g_rec.film.on() || name == "tape" || name.rfind("tape_", 0) == 0) return;
    std::string line, args, id = Params(kv).str("id"), made = json_string_field(resp, "id");
    if (!made.empty()) id = made;
    const bool hidden = ww::featuresSay(name, kv, line);   // it keeps its words to itself: the tape has only what the act log has
    if (!hidden)
        for (const auto& p : kv)
            if (p.first != "actor" && p.first != "source" && p.first != "auth" && !(p.first == "name" && p.second == name)) args += (args.empty() ? "" : ",") + json_quote(p.first) + ":" + json_quote(p.second);
    g_rec.film.note(now(), 'c', "{\"by\":" + json_quote(who.actor) + ",\"source\":" + json_quote(resident::sourceName(who.source)) + ",\"name\":" + json_quote(hidden ? line : name) +
                    ",\"id\":" + json_quote(id) + ",\"ok\":" + (resp.rfind("err", 0) == 0 ? "false" : "true") + ",\"kv\":{" + args + "}}");
    ++g_rec.acts;
}

// k code state text  |  m what x y buttons wheel flags state, each number in decimal and the text in hex
std::string written(const TEvent& e) {
    std::string s;
    auto add = [&s](long n) { s += ' ' + std::to_string(n); };
    if (e.what == evKeyDown) {
        s = "k"; add(e.keyDown.keyCode); add(e.keyDown.controlKeyState); s += ' ';
        const TStringView t = e.keyDown.getText();
        for (unsigned char c : t) { char b[3]; std::snprintf(b, sizeof b, "%02x", c); s += b; }
        if (t.empty()) s += '-';
    } else {
        s = "m"; add(e.what); add(e.mouse.where.x); add(e.mouse.where.y); add(e.mouse.buttons); add(e.mouse.wheel); add(e.mouse.eventFlags); add(e.mouse.controlKeyState);
    }
    return s;
}
bool readBack(const std::string& s, TEvent& e) {
    std::istringstream in(s);
    std::string kind, hex;
    long n[7] = {0};
    in >> kind;
    e = TEvent();
    if (kind == "k") {
        in >> n[0] >> n[1] >> hex;
        e.what = evKeyDown;
        e.keyDown.keyCode = (ushort)n[0];
        e.keyDown.controlKeyState = (ushort)n[1];
        for (size_t i = 0; hex != "-" && i + 1 < hex.size() && e.keyDown.textLength < sizeof e.keyDown.text; i += 2)
            e.keyDown.text[e.keyDown.textLength++] = (char)std::strtol(hex.substr(i, 2).c_str(), nullptr, 16);
        return (bool)in;
    }
    if (kind != "m") return false;
    for (long& v : n) in >> v;
    e.what = (ushort)n[0];
    e.mouse.where = TPoint{(int)n[1], (int)n[2]};
    e.mouse.buttons = (uchar)n[3]; e.mouse.wheel = (uchar)n[4]; e.mouse.eventFlags = (ushort)n[5]; e.mouse.controlKeyState = (ushort)n[6];
    return (bool)in && (e.what & evMouse);
}

void afterEvent(TWwdosApp&, TEvent& e) {
    if (!g_rec.film.on() || !(e.what & (evKeyDown | evMouseDown | evMouseUp | evMouseMove | evMouseWheel))) return;
    if (resident::eventWho().source != resident::Source::Console) return;
    if (e.what == evMouseMove && !e.mouse.buttons) return;       // a hand passing over is not an act
    g_rec.film.note(now(), 'p', written(e));
    ++g_rec.inputs;
    g_rec.nextDesk = std::min(g_rec.nextDesk, now() + kDeskAfterKey);   // so a fork has what was just typed
}

std::string state() {
    std::string out = std::string("{\"recording\":") + (g_rec.film.on() ? "true" : "false") + ",\"name\":" + json_quote(g_rec.name) + ",\"file\":" + json_quote(g_rec.film.path) +
        ",\"seconds\":" + std::to_string(g_rec.film.on() ? now() : g_rec.lasted) + ",\"frames\":" + std::to_string(g_rec.film.frames) + ",\"acts\":" + std::to_string(g_rec.acts) +
        ",\"inputs\":" + std::to_string(g_rec.inputs) + ",\"tapes\":[";
    const char* comma = "";
    for (const auto& f : shelf().list()) { out += std::string(comma) + "{\"name\":" + json_quote(f.name) + ",\"bytes\":" + std::to_string(f.bytes) + "}"; comma = ","; }
    return out + "]}";
}

std::string start(const std::string& asked, int fps) {
    if (g_rec.film.on()) return "err a tape is running: " + g_rec.name;
    std::string name = asked;
    if (ww::slug(name).empty()) {
        char b[40];
        const std::time_t t = ww::wallTime();
        std::strftime(b, sizeof b, "desk-%Y-%m-%d-%H%M", std::localtime(&t));
        name = b;
    }
    g_rec.name = shelf().freeName(name);
    if (!shelf().write(g_rec.name, "")) return "err cannot write in " + shelf().dir();
    g_rec.began = Clock::now();
    g_rec.period = 1.0 / std::max(1, std::min(30, fps));
    g_rec.acts = g_rec.inputs = 0;
    g_rec.lastDesk.clear();
    const std::string err = g_rec.film.open(shelf().path(g_rec.name), g_rec.name);
    if (!err.empty()) return err;
    noteDesk();
    g_rec.nextFrame = g_rec.period;
    g_rec.nextDesk = kDeskEvery;
    lamp(true);
    return state();
}

std::string stop() {
    if (!g_rec.film.on()) return "err no tape is running";
    lamp(false);
    noteDesk();
    g_rec.lasted = now();
    g_rec.film.frame(g_rec.lasted);
    g_rec.film.close();
    return state();
}

// ---------------------------------------------------------------- playing back into a desk (WWDOS_TAPE_PLAY)

struct Playback {
    bool on = false;
    std::vector<Input> inputs;
    size_t input = 0;
    std::vector<Act> acts;
    size_t act = 0;
    KV ids;
    std::string done;                        // "", then the report
    ww::Scopes may;
    Clock::time_point began;
    double speed = 1, start = 0, end = 0, skipped = 0;
    int left = 0;
} g_play;

// Runs an act of a tape again, on the windows that stand for the ones it named. "" or why it was left out.
std::string again(const Act& a, KV& ids, const ww::Scopes& may) {
    if (!a.ok || a.source == "console" || a.source == "app") return "";      // the keys do these, or the desk itself
    if (a.kv.empty() && a.name.find(' ') != std::string::npos) return a.name;
    KV kv = a.kv;
    for (const char* k : {"id", "win", "window_id"}) if (kv.count(k) && ids.count(kv[k])) kv[k] = ids[kv[k]];
    if (!may.has(ww::scopeOf(a.name, kv))) return a.name;
    resident::Source source;
    if (!resident::parseSource(a.source, source)) source = resident::Source::Visitor;
    const std::string resp = ww::deskRunAs(*g_app, a.name, kv, resident::Who{a.by, source});
    const std::string made = json_string_field(resp, "id");
    if (!made.empty() && !a.id.empty()) ids[a.id] = made;
    return resp.rfind("err", 0) == 0 ? a.name + " (" + resp + ")" : "";
}

double playTime() { return g_play.start + since(g_play.began) * g_play.speed; }

bool giveEvent(TEvent& e) {
    if (!g_play.on || g_play.input >= g_play.inputs.size() || g_play.inputs[g_play.input].t > playTime()) return false;
    if (g_play.act < g_play.acts.size() && g_play.acts[g_play.act].t < g_play.inputs[g_play.input].t) return false;   // in their order
    return readBack(g_play.inputs[g_play.input++].text, e);
}

void playTick() {
    if (!g_play.on) return;
    const double t = playTime();
    while (g_play.act < g_play.acts.size() && g_play.acts[g_play.act].t <= t &&
           (g_play.input >= g_play.inputs.size() || g_play.acts[g_play.act].t <= g_play.inputs[g_play.input].t))
        if (!again(g_play.acts[g_play.act++], g_play.ids, g_play.may).empty()) ++g_play.left;
    if (g_play.act < g_play.acts.size() || g_play.input < g_play.inputs.size() || t < g_play.end) return;
    g_play.on = false;
    g_play.done = "{\"acts\":" + std::to_string(g_play.act) + ",\"inputs\":" + std::to_string(g_play.input) + ",\"left_out\":" + std::to_string(g_play.left) + "}";
}

void playFrom(const char* name) {
    Tape t;
    if (!t.load(name)) { g_play.done = "{\"error\":\"no such tape\"}"; return; }
    if (!t.desks.empty()) g_app->loadWorkspaceText(t.desks[0].text, &g_play.ids);
    g_play.inputs = t.inputs;
    for (const auto& a : t.acts) g_play.acts.push_back(a);
    const char* may = std::getenv("WWDOS_TAPE_ALLOW");
    g_play.may = ww::Scopes(std::string("desk note sound ") + (may ? may : ""));
    const char* speed = std::getenv("WWDOS_TAPE_SPEED");
    if (speed && std::atof(speed) > 0) g_play.speed = std::atof(speed);
    g_play.end = t.length;
    g_play.began = Clock::now();
    g_play.on = true;
}

// ---------------------------------------------------------------- the feature

void onStart(TWwdosApp& app) {
    g_app = &app;
    resident::onCommandRan(onCommand);
    if (const char* name = std::getenv("WWDOS_TAPE_PLAY")) playFrom(name);
    if (const char* name = std::getenv("WWDOS_TAPE")) if (*name && std::string(name) != "0") start(std::string(name) == "1" ? "" : name, 10);
}

void tick(TWwdosApp&) {
    playTick();
    if (!g_rec.film.on()) return;
    const double t = now();
    if (t >= g_rec.nextDesk) { noteDesk(); g_rec.nextDesk = t + kDeskEvery; }
    if (t < g_rec.nextFrame) return;
    ww::featuresScreenShow();
    g_rec.film.frame(t);
    ww::featuresScreenLift();
    while (g_rec.nextFrame <= t) g_rec.nextFrame += g_rec.period;
    if (g_rec.film.bytes() > kMostBytes || !g_rec.film.sameSize()) stop();
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    if (name == "tape_state") return g_play.on || !g_play.done.empty() ? state().substr(0, state().size() - 1) + ",\"played\":" + (g_play.on ? "false" : g_play.done) + "}" : state();
    if (name == "tape") {
        const std::string a = p.str("action", g_rec.film.on() ? "stop" : "start");
        if (a == "start") return start(p.str("called"), p.num("fps", 10));
        if (a == "stop") return stop();
        if (a == "toggle") return g_rec.film.on() ? stop() : start(p.str("called"), p.num("fps", 10));
        if (a == "state") return state();
        if (a != "mark") return "err action is start, stop, toggle, mark or state";
        if (!g_rec.film.on()) return "err no tape is running";
        g_rec.film.note(now(), 'm', p.str("text", "here"));
        return "ok";
    }
    Tape t;
    std::string which = p.str("called");
    if (which.empty() && !shelf().list().empty()) which = shelf().list()[0].name;
    if (g_rec.film.on() && which == g_rec.name) return "err that tape is still running: tape action=stop first";
    if (!t.load(which)) return "err no tape called " + which + " (tape_state lists them)";
    const double at = p.has("at") ? std::atof(p.str("at").c_str()) : t.length;
    if (name == "tape_fork") return fork(app, t, at);
    if (name == "tape_export")
        return exportTo(t, p.str("as", "film"), std::atof(p.str("from", "0").c_str()), p.has("to") ? std::atof(p.str("to").c_str()) : t.length, p.num("fps", 10));
    if (name == "tape_read") {                 // what happened, as text
        std::string out = "{\"name\":" + json_quote(t.name) + ",\"width\":" + std::to_string(t.width) + ",\"height\":" + std::to_string(t.height) + ",\"seconds\":" +
                          std::to_string(t.length) + ",\"acts\":[";
        const char* comma = "";
        for (const auto& a : t.acts) { out += std::string(comma) + "{\"at\":" + std::to_string(a.t) + ",\"what\":" + json_quote(says(a)) + "}"; comma = ","; }
        out += "],\"marks\":[";
        comma = "";
        for (const auto& m : t.marks) { out += std::string(comma) + "{\"at\":" + std::to_string(m.t) + ",\"text\":" + json_quote(m.text) + "}"; comma = ","; }
        out += "],\"screen\":[";
        comma = "";
        for (const auto& row : t.at(at)) {
            std::string line;
            for (const auto& c : row) line += c.glyph;
            while (!line.empty() && line.back() == ' ') line.pop_back();
            out += std::string(comma) + json_quote(line);
            comma = ",";
        }
        return out + "]}";
    }
    *handled = false;
    return "";
}

}  // namespace

const ww::Shelf& shelf() { static const ww::Shelf s("TAPES", ".cast"); return s; }
bool recording() { return g_rec.film.on(); }

std::string clock(double seconds) {
    char b[24];
    const int s = (int)std::max(0.0, seconds);
    std::snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60);
    return b;
}

std::string says(const Act& a) {
    std::string s = a.by + ": " + a.name;
    for (const auto& p : a.kv) {
        if (p.first == "x" || p.first == "y" || p.first == "w" || p.first == "h" || p.first == "name" || p.second.empty()) continue;
        s += " " + p.first + "=" + ww::clipText(p.second, 24);
    }
    return a.ok ? s : s + " (refused)";
}

// ---------------------------------------------------------------- reading

bool Tape::load(const std::string& which) {
    std::string text;
    if (!shelf().read(which, text)) return false;
    name = ww::slug(which);
    size_t p = text.find('\n');
    const std::string head = text.substr(0, p);
    auto number = [&head](const char* k, int otherwise) { const size_t at = json_find_value(head, k); return at == std::string::npos ? otherwise : std::atoi(head.c_str() + at); };
    width = std::max(1, std::min(1000, number("width", 80)));
    height = std::max(1, std::min(400, number("height", 25)));
    title = json_string_field(head, "title");
    while (p != std::string::npos && ++p < text.size()) {
        const size_t end = text.find('\n', p);
        if (end == std::string::npos) break;          // a line without its end was cut off
        const std::string line = text.substr(p, end - p);
        p = end;
        const double t = std::atof(line.c_str() + 1);
        const size_t kind = line.find('"'), body = kind == std::string::npos ? kind : line.find('"', kind + 3);
        if (body == std::string::npos) continue;
        const std::string what = json_read_string(line, body);
        length = std::max(length, t);
        switch (line[kind + 1]) {
            case 'o': frames.push_back({t, what}); break;
            case 'm': marks.push_back({t, what}); break;
            case 's': desks.push_back({t, what, acts.size()}); break;
            case 'p': inputs.push_back({t, what}); break;
            case 'c': {
                Act a{t, json_string_field(what, "by"), json_string_field(what, "source"), json_string_field(what, "name"), json_string_field(what, "id"),
                      what.find("\"ok\":true") != std::string::npos, {}, acts.size()};
                size_t k = what.find("\"kv\":{");
                if (k != std::string::npos)
                    for (k += 6; k < what.size() && what[k] == '"';) {
                        const std::string key = json_read_string(what, k, &k);
                        if (k + 1 >= what.size() || what[k] != ':' || what[k + 1] != '"') break;
                        a.kv[key] = json_read_string(what, k + 1, &k);
                        if (k < what.size() && what[k] == ',') ++k;
                    }
                acts.push_back(std::move(a));
                break;
            }
            default: break;
        }
    }
    return !frames.empty();
}

const Tape::Screen& Tape::at(double t) {
    const size_t want = (size_t)(std::upper_bound(frames.begin(), frames.end(), t, [](double v, const Moment& m) { return v < m.t; }) - frames.begin());
    if (screen.empty() || want < next) {
        next = 0;
        screen.assign((size_t)height, std::vector<ww::SgrCell>((size_t)width, ww::SgrCell{" ", ww::kSgrInk, ww::kSgrPaper}));
        for (const auto& k : kept) if (k.next <= want && k.next > next) { next = k.next; screen = k.screen; }
    }
    for (; next < want; ++next) {
        const std::string& f = frames[next].text;
        int y = 0, x = 0;
        uint32_t fg = ww::kSgrInk, bg = ww::kSgrPaper;
        for (size_t p = 0; p < f.size();) {
            const int row = y, col = x;
            std::vector<ww::SgrCell> cells;
            p = ww::sgrRead(f, p, cells, fg, bg, &y, &x);
            if (row >= 0 && row < height)
                for (size_t i = 0; i < cells.size() && col + (int)i < width; ++i) if (col + (int)i >= 0) screen[(size_t)row][(size_t)col + i] = cells[i];
            if (p < f.size() && f[p] == '\n') { ++p; ++y; x = 0; }
        }
        if ((next + 1) % kKeepEvery == 0 && (kept.empty() || kept.back().next < next + 1)) kept.push_back({next + 1, screen});
    }
    return screen;
}

int Tape::actBefore(double t) const {
    int n = -1;
    for (const auto& a : acts) { if (a.t > t) break; ++n; }
    return n;
}

// ---------------------------------------------------------------- fork, export

std::string fork(TWwdosApp& app, Tape& tape, double at) {
    const Moment* from = nullptr;
    for (const auto& d : tape.desks) if (d.t <= at + 0.001) from = &d;
    if (!from) return "err this tape has no desk in it to go back to: it is a film of a screen";
    const ww::Shelf present("FORKS", ".json");
    const std::string before = present.freeName("before " + tape.name);
    if (!present.write(before, app.buildWorkspaceJson())) return "err the desk as it is now could not be saved, so nothing was changed";
    KV ids;
    const std::string why = app.loadWorkspaceText(from->text, &ids);
    if (!why.empty()) return "err " + why;
    int ran = 0;
    std::set<std::string> left;
    for (const auto& a : tape.acts) {
        if (a.n < from->n || a.t > at) continue;
        const std::string no = again(a, ids, ww::Scopes("desk"));
        if (no.empty()) ++ran; else left.insert(no);
    }
    std::string out = "{\"tape\":" + json_quote(tape.name) + ",\"at\":" + std::to_string(at) + ",\"from\":" + std::to_string(from->t) + ",\"windows\":" + std::to_string(ids.size()) +
                      ",\"again\":" + std::to_string(ran) + ",\"left_out\":[";
    const char* comma = "";
    for (const auto& l : left) { out += comma + json_quote(l); comma = ","; }
    return out + "],\"before\":" + json_quote(present.path(before)) + "}";
}

std::string exportTo(Tape& tape, const std::string& as, double from, double to, int fps) {
    if (as != "film" && as != "text") return "err as is film (a text film in colour) or text (what happened); tools/tape.py makes an mp4";
    from = std::max(0.0, from);
    to = std::min(tape.length, to);
    std::string out;
    int count = 0;
    if (as == "text") {
        for (const auto& a : tape.acts) if (a.t >= from && a.t <= to) { out += clock(a.t) + "  " + says(a) + "\n"; ++count; }
    } else {
        fps = std::max(1, std::min(30, fps));
        out = "FPS=" + std::to_string(fps) + "\n";
        const int most = std::min(4000, (int)std::floor((to - from) * fps) + 1);
        for (; count < most; ++count) {
            if (count) out += "----\n";
            for (const auto& row : tape.at(from + (double)count / fps)) {
                uint32_t fg = 1, bg = 1;                          // no colour is these, so the first cell says its own
                for (const auto& c : row) {
                    if (c.glyph.empty()) continue;
                    if (c.fg != fg || c.bg != bg) {
                        char b[64];
                        std::snprintf(b, sizeof b, "\x1b[38;2;%u;%u;%u;48;2;%u;%u;%um", c.fg >> 16, c.fg >> 8 & 255, c.fg & 255, c.bg >> 16, c.bg >> 8 & 255, c.bg & 255);
                        out += b;
                        fg = c.fg; bg = c.bg;
                    }
                    out += c.glyph;
                }
                out += "\x1b[0m\n";
            }
        }
    }
    const std::string path = shelf().dir() + "/" + tape.name + (as == "film" ? ".film.txt" : ".acts.txt");
    if (!ww::writeWhole(path, out)) return "err cannot write " + path;
    return "{\"file\":" + json_quote(path) + ",\"as\":" + json_quote(as) + ",\"count\":" + std::to_string(count) + "}";
}

}  // namespace tape

using namespace tape;
WW_DESK_FEATURE(tape) {
    f.commands = {
        {"tape", "Record the desk (docs/tape.md): action=start|stop|toggle|mark|state [called= fps=10 text= for a mark]. The tape has the screen, every command with who ran it, and the person's keys", false},
        {"tape_state", "Whether a tape is running, and the tapes there are", false},
        {"tape_read", "What happened on a tape: called= (the newest without), its commands and marks, and the screen at= seconds", false},
        {"tape_fork", "Make the desk what it was at= seconds on the tape called=, and go on from there. The present is saved first; commands that reach past the desk are not run again", false},
        {"tape_export", "Write the tape called= as=film (a text film in colour) or as=text (what happened), from= to= seconds, fps=", false},
    };
    f.exec = exec;
    f.menu = {{"Rec~o~rd on/off", "tape action=toggle"}};
    f.start = onStart;
    f.tick = tick;
    f.afterEvent = afterEvent;
    f.giveEvent = giveEvent;
    f.stop = [](TWwdosApp&) { if (recording()) stop(); };
}
