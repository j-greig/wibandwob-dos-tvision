// The night shift (docs/night-shift.md): jobs the desk does at a set time when nobody is at it, and what came of them,
// told when somebody comes back.
//
// Two files in WWDOS_HOME, both for reading and changing by hand. NIGHT.TXT has a job on each line:
//     03:00 every tidy days=60
//     03:10 once app a game about a moth
//     03:20 every check
//     03:30 every do board_post text=good%20morning
// CHANGELOG.TXT has what was done, the newest last, and under each line the command that shows it.
// A job that came due while the desk was closed is done when it opens. What a job may run is held to the scopes of
// command_scope.h: nothing past the desk. The one program of the person's own is WWDOS_NIGHT_CHECK, and only the
// environment can name it.
#define Uses_TText
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TKeys
#define Uses_MsgBox
#include "desk_clock.h"
#include "art_view.h"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>

#include "command_params.h"
#include "command_scope.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_windows.h"
#include "ega_theme.h"
#include "readable.h"
#include "mind.h"
#include "resident_life.h"
#include "shelf.h"
#include "tape.h"

namespace {

using KV = std::map<std::string, std::string>;

// ---------------------------------------------------------------- time

long long g_skew = 0;                        // WWDOS_NIGHT_SKEW: seconds the tests put the clock forward
long long g_quietMs = 300000;                // WWDOS_NIGHT_QUIET_MS: no key and no mouse for so long is nobody there
const long long kPatience = 3600;            // seconds a due job waits for that; then it is done anyway

long long now() { return (long long)ww::wallTime() + g_skew; }
long long upMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(ww::Clock::now().time_since_epoch()).count(); }
std::string stamp(long long t, const char* form) {
    const std::time_t s = (std::time_t)t;
    char b[40];
    std::strftime(b, sizeof b, form, std::localtime(&s));
    return b;
}
// The last moment, not after t, when the clock said hh:mm. mktime puts right the days with an hour more or less.
long long lastAt(int minute, long long t) {
    const std::time_t s = (std::time_t)t;
    std::tm day = *std::localtime(&s);
    day.tm_hour = minute / 60; day.tm_min = minute % 60; day.tm_sec = 0; day.tm_isdst = -1;
    std::tm copy = day;
    long long at = (long long)std::mktime(&copy);
    if (at > t) { --day.tm_mday; at = (long long)std::mktime(&day); }
    return at;
}

// ---------------------------------------------------------------- the jobs

struct Job {
    int minute = 180;                        // of the day
    bool every = true;
    std::string what;                        // "tidy days=60", "check", "app IDEA", "do LINE"
    long long last = 0;                      // when it was done, or put down: it is due at the first hh:mm after that
    long long due() const { const long long at = lastAt(minute, now()); return at > last ? at : 0; }
    std::string clock() const { char b[8]; std::snprintf(b, sizeof b, "%02d:%02d", minute / 60, minute % 60); return b; }
};
struct Entry { long long when = 0; std::string text, line; };   // line: the command that shows it

std::vector<Job> g_jobs;
std::vector<Entry> g_log;
long long g_read = 0;                        // entries up to here have been shown
size_t g_shown = 0;                          // and how many of g_log the file has
const size_t kMostJobs = 24, kMostLog = 200;

std::string file(const char* name) { return life::home() + "/" + name; }

// "" or what is wrong with it.
std::string wrong(const std::string& what) {
    std::istringstream in(what);
    std::string kind, name;
    in >> kind >> name;
    if (kind == "tidy" || kind == "check") return "";
    if (kind == "app") return name.empty() ? "app needs an idea: app a game about a moth" : "";
    if (kind != "do") return "a job is tidy, check, app IDEA or do COMMAND";
    std::string cmd;
    const KV kv = ww::commandWords(what.substr(3), cmd);
    const ww::Scope s = ww::scopeOf(cmd, kv);
    return cmd.empty() ? "do needs a command" : s == ww::Scope::Out ? cmd + " reaches past the desk, which no job may" : "";
}

bool readJob(const std::string& row, Job& j) {   // 03:00 every tidy days=60 | 1766714400
    std::istringstream in(row);
    std::string at, how, rest;
    int h = 0, m = 0;
    if (!(in >> at >> how) || std::sscanf(at.c_str(), "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59 || (how != "every" && how != "once")) return false;
    std::getline(in >> std::ws, rest);
    const size_t bar = rest.rfind(" | ");
    j.last = now();                          // written by hand: due the next time the clock says so
    if (bar != std::string::npos && rest.find_first_not_of("0123456789", bar + 3) == std::string::npos) { j.last = std::atoll(rest.c_str() + bar + 3); rest.erase(bar); }
    j.minute = h * 60 + m;
    j.every = how == "every";
    j.what = rest;
    return wrong(rest).empty();
}
void saveJobs() {
    std::string text = "; The night shift (docs/night-shift.md): when, every or once, and tidy, check, app IDEA or do COMMAND.\n; read " + std::to_string(g_read) + "\n";
    for (const auto& j : g_jobs) text += j.clock() + (j.every ? " every " : " once ") + j.what + " | " + std::to_string(j.last) + "\n";
    ww::writeWhole(file("NIGHT.TXT"), text);
}
void loadJobs() {
    std::ifstream in(file("NIGHT.TXT"));
    g_jobs.clear();
    for (std::string row; std::getline(in, row);) {
        Job j;
        if (row.compare(0, 7, "; read ") == 0) g_read = std::atoll(row.c_str() + 7);
        else if (!row.empty() && row[0] != ';' && g_jobs.size() < kMostJobs && readJob(row, j)) g_jobs.push_back(j);
    }
}

const char* const kHead = "WIBWOB-DOS CHANGELOG. What the night shift did, the newest last; > is the command that shows it.\n";
void loadLog() {                             // the last ones, to show again: 26 Dec 2026 03:00  words
    std::ifstream in(file("CHANGELOG.TXT"));
    for (std::string row; std::getline(in, row);) {
        std::tm t{};
        char mon[4] = "";
        static const std::string months = "JanFebMarAprMayJunJulAugSepOctNovDec";
        if (row.compare(0, 4, "  > ") == 0 && !g_log.empty()) g_log.back().line = row.substr(4);
        else if (row.size() > 19 && std::sscanf(row.c_str(), "%2d %3s %4d %2d:%2d", &t.tm_mday, mon, &t.tm_year, &t.tm_hour, &t.tm_min) == 5 && months.find(mon) != std::string::npos) {
            t.tm_mon = (int)months.find(mon) / 3; t.tm_year -= 1900; t.tm_isdst = -1;
            g_log.push_back({(long long)std::mktime(&t), row.substr(19), ""});
        }
    }
    if (g_log.size() > kMostLog) g_log.erase(g_log.begin(), g_log.end() - kMostLog);
}
std::string month(long long t) {             // in English whatever the machine speaks, so it can be read back
    static const char* const names[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const std::time_t s = (std::time_t)t;
    return names[std::localtime(&s)->tm_mon];
}
void tell(const std::string& text, const std::string& line = "") {
    std::string words = text;
    for (char& c : words) if (c == '\n' || c == '\r') c = ' ';
    const long long t = now();
    g_log.push_back({t, words, line});
    if (g_log.size() > kMostLog) g_log.erase(g_log.begin());
    const bool fresh = !std::ifstream(file("CHANGELOG.TXT")).good();
    std::ofstream out(file("CHANGELOG.TXT"), std::ios::app);
    if (fresh) out << kHead << "\n";
    out << stamp(t, "%d ") << month(t) << stamp(t, " %Y %H:%M") << "  " << words << "\n";
    if (!line.empty()) out << "  > " << line << "\n";
}

// ---------------------------------------------------------------- doing one

const resident::Who kNight{"night", resident::Source::App};
mind::Asked g_check;                         // the person's own check, while it runs
long long g_checkSince = 0;

std::string things(int n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }
int countOf(const std::string& text, const std::string& what) {
    int n = 0;
    for (size_t at = 0; (at = text.find(what, at)) != std::string::npos; at += what.size()) ++n;
    return n;
}

void tidy(TWwdosApp& app, const std::string& args) {
    std::string cmd;
    KV kv = ww::commandWords("tidy " + args, cmd);
    kv["action"] = "do";
    const std::string r = ww::deskRunAs(app, "tidy", kv, kNight);
    const size_t at = r.find("\"files\":[");
    const int n = at == std::string::npos ? 0 : countOf(r.substr(at), "/");
    tell(r.compare(0, 3, "err") == 0 ? "could not tidy: " + r.substr(4) : n ? "put away " + things(n, "thing", "things") + " nobody had used for " + (kv.count("days") ? kv["days"] : "60") + " days; find still finds them"
                                                                         : "tidied: everything was in its place", n ? "tidy action=back" : "");
}

void makeApp(TWwdosApp& app, const std::string& idea) {
    const std::string r = ww::deskRunAs(app, "new_app", {{"about", idea}, {"open", "0"}}, kNight), name = json_string_field(r, "called");
    if (name.empty()) { tell("could not make \"" + idea + "\": " + r); return; }
    tell("made an app of \"" + idea + "\"", "open_app called=" + name);
}

// What the desk can look over by itself: that every app still reads and every tape still plays, and whether windows lie under
// others. Then the person's own check, a program the environment names.
void check(TWwdosApp& app) {
    const std::string apps = ww::deskRun(app, "app_list");
    const int all = countOf(apps, "{\"called\":"), bad = countOf(apps, "\"wrong\":");
    std::string names;
    int tapes = 0;
    for (const auto& f : tape::shelf().list()) { ++tapes; tape::Tape t; if (!t.load(f.name)) names += (names.empty() ? "" : ", ") + f.name; }
    std::string s = "looked over " + things(all, "app", "apps") + " and " + things(tapes, "tape", "tapes") + ": ";
    s += !bad && names.empty() ? "all well" : (bad ? things(bad, "app does", "apps do") + " not read" : "") + (bad && !names.empty() ? "; " : "") + (names.empty() ? "" : "cannot play " + names);
    tell(s, bad ? "app_list" : "");
    const char* own = std::getenv("WWDOS_NIGHT_CHECK");
    if (own && *own && !g_check) { g_check = mind::run("(" + std::string(own) + ") </dev/null 2>&1 || echo \"it failed\""); g_checkSince = upMs(); }
}
void lookAtCheck() {
    if (!g_check || !mind::done(g_check)) {
        if (g_check && upMs() - g_checkSince > 4 * 3600 * 1000LL) { g_check = nullptr; tell("your own check has not ended after four hours"); }
        return;
    }
    std::string out, last, row;
    mind::reply(g_check, out);
    g_check = nullptr;
    std::istringstream in(out);
    while (std::getline(in, row)) if (row.find_first_not_of(" \t\r") != std::string::npos) last = row;
    ww::writeWhole(file("NIGHTCHECK.TXT"), out);
    tell("your own check: " + (last.empty() ? std::string("it said nothing") : last.substr(0, 120)), ww::commandLine("open_text_view", {{"path", file("NIGHTCHECK.TXT")}}));
}

void perform(TWwdosApp& app, const Job& j) {
    std::istringstream in(j.what);
    std::string kind, rest;
    in >> kind;
    std::getline(in >> std::ws, rest);
    if (!wrong(j.what).empty()) tell("left out \"" + j.what + "\": " + wrong(j.what));
    else if (kind == "tidy") tidy(app, rest);
    else if (kind == "app") makeApp(app, rest);
    else if (kind == "check") check(app);
    else {
        std::string cmd;
        const KV kv = ww::commandWords(rest, cmd);
        const std::string r = ww::deskRunAs(app, cmd, kv, kNight);
        tell("ran " + cmd + (r.compare(0, 3, "err") == 0 ? ", which said no: " + r.substr(4) : ""));
    }
}

// ---------------------------------------------------------------- the window: what was done, and what there is to do

std::vector<std::string> g_lines;            // commands chosen in the window, run on the tick

class TNightView : public TArtView {
public:
    TNightView(const TRect& r) : TArtView(r, "night", 1000) { eventMask |= evMouseDown; }

    std::string describeState() const override {
        return things((int)g_log.size(), "thing", "things") + " done, " + things((int)g_jobs.size(), "job", "jobs") + " for the night" + (unread() ? ", " + std::to_string(unread()) + " not seen yet" : "");
    }
    bool describeText(std::vector<std::string>& out) const override { for (const auto& r : rows()) out.push_back(r.when + "  " + r.text); return true; }
    static int unread() { int n = 0; for (const auto& e : g_log) n += e.when > g_read; return n; }

    void draw() override {
        TColorAttr ink(TColorBIOS(7), TColorBIOS(0));
        ww::contentAttr(this, 15, ink);
        TColorAttr face = ink, lit = ink, dim = ink;
        face.setForeground(ink.getBackground()); face.setBackground(ink.getForeground());
        if (ink.getForeground().isBIOS()) lit.setForeground(TColorBIOS(15));
        dim = ww::dimmed(ink);
        const auto all = rows();
        at = std::max(0, std::min((int)all.size() - 1, at));
        const int fit = std::max(1, size.y - 1);
        if (at < top) top = at;
        if (at >= top + fit) top = at - fit + 1;
        TDrawBuffer b;
        for (int y = 0; y < size.y; ++y) {
            const int i = top + y;
            const bool foot = y == size.y - 1, here = !foot && i == at && i < (int)all.size() && (state & sfFocused);
            b.moveChar(0, ' ', here ? face : ink, size.x);
            if (foot) b.moveStr(1, "Enter show  A idea  T tidy  C check  Del", dim);
            else if (i < (int)all.size()) {
                const Row& r = all[(size_t)i];
                b.moveStr(1, r.when.c_str(), here ? face : r.head ? lit : dim);
                b.moveStr(r.head ? 1 : 15, r.text.c_str(), here ? face : r.head || r.fresh ? lit : ink);
            }
            writeLine(0, y, size.x, 1, b);
        }
    }
    void handleEvent(TEvent& ev) override {
        if (ev.what == evMouseDown) {
            const int y = makeLocal(ev.mouse.where).y;
            if (y < size.y - 1) { at = top + y; if (ev.mouse.eventFlags & meDoubleClick) choose(); drawView(); }
            clearEvent(ev);
            return;
        }
        TArtView::handleEvent(ev);
    }
    int at = 0;
    void toNew() {                           // the first thing that has not been seen
        const auto all = rows();
        for (size_t i = 0; i < all.size(); ++i) if (all[i].fresh) { at = (int)i; return; }
        at = 0;
    }

protected:
    bool press(const KeyDownEvent& k) override {
        const int fit = std::max(1, size.y - 1);
        const auto all = rows();
        at = std::max(0, std::min(at, (int)all.size() - 1));       // several keys may come before it is drawn again
        if (k.keyCode == kbUp) --at;
        else if (k.keyCode == kbDown) ++at;
        else if (k.keyCode == kbPgUp) at -= fit;
        else if (k.keyCode == kbPgDn) at += fit;
        else if (k.keyCode == kbEnter) choose();
        else if (k.keyCode == kbDel && at < (int)all.size() && all[(size_t)at].job >= 0) g_lines.push_back("night action=drop n=" + std::to_string(all[(size_t)at].job + 1));
        else if (k.textLength == 1 && (k.text[0] | 32) == 'a') {
            char typed[160] = "";
            if (inputBox("An app for the night", "~W~hat should it do?", typed, sizeof typed - 1) == cmOK && *typed) { Job j; j.minute = 190; j.every = false; j.what = "app " + std::string(typed); j.last = now(); if (g_jobs.size() < kMostJobs) g_jobs.push_back(j); saveJobs(); }
        }
        else if (k.textLength == 1 && (k.text[0] | 32) == 't') toggle("tidy", 180);
        else if (k.textLength == 1 && (k.text[0] | 32) == 'c') toggle("check", 200);
        else return false;
        drawView();
        return true;
    }

private:
    struct Row { std::string when, text, line; int job = -1; bool head = false, fresh = false; };
    static std::vector<Row> rows() {
        std::vector<Row> out;
        out.push_back({"", "TONIGHT", "", -1, true, false});
        for (size_t i = 0; i < g_jobs.size(); ++i) { const Job& j = g_jobs[i]; out.push_back({j.clock() + (j.every ? "  every" : "  once"), j.what, "", (int)i, false, false}); }
        if (g_jobs.empty()) out.push_back({"", "nothing yet: A, T or C puts something down", "", -1, false, false});
        out.push_back({"", "", "", -1, true, false});
        out.push_back({"", "DONE", "", -1, true, false});
        for (size_t i = g_log.size(); i-- > 0;) out.push_back({stamp(g_log[i].when, "%d ") + month(g_log[i].when) + stamp(g_log[i].when, " %H:%M"), g_log[i].text, g_log[i].line, -1, false, g_log[i].when > g_read});
        if (g_log.empty()) out.push_back({"", "nothing yet", "", -1, false, false});
        return out;
    }
    void choose() { const auto all = rows(); if (at < (int)all.size() && !all[(size_t)at].line.empty()) g_lines.push_back(all[(size_t)at].line); }
    static void toggle(const std::string& what, int minute) {
        for (size_t i = 0; i < g_jobs.size(); ++i) if (g_jobs[i].what.compare(0, what.size(), what) == 0) { g_jobs.erase(g_jobs.begin() + (long)i); saveJobs(); return; }
        Job j;
        j.minute = minute; j.what = what; j.last = now();
        g_jobs.push_back(j);
        saveJobs();
    }
    int top = 0;
};
class TNightWindow : public TTileWindow {
public:
    TNightWindow(const TRect& r) : TWindowInit(&TWindow::initFrame), TTileWindow(r, "The night shift") { insert(view = new TNightView(inside())); }
    void sizeLimits(TPoint& lo, TPoint& hi) override { TWindow::sizeLimits(lo, hi); lo = TPoint{30, 7}; }
    TNightView* view;
};
bool matches(TWindow* w) { return dynamic_cast<TNightWindow*>(w) != nullptr; }
const char* spawn(TWwdosApp& app, const KV& kv) {
    auto* w = ww::frontWindow<TNightWindow>();
    if (w) { w->view->toNew(); w->select(); return nullptr; }
    TRect r;
    const TPoint desk = TProgram::deskTop->size;
    if (!Params(kv).bounds(r)) r = ww::centred(TRect(0, 0, desk.x, desk.y), 72, 18);
    w = new TNightWindow(r);
    w->view->toNew();
    ww::deskInsert(app, w);
    return nullptr;
}

// ---------------------------------------------------------------- the feature

long long g_touched = 0;                     // the person's last key or mouse, in upMs
bool g_doing = false;                        // jobs are being done; the window comes when they are and somebody is here

void tick(TWwdosApp& app) {
    static long long next = 0;
    const auto lines = std::move(g_lines);
    g_lines.clear();
    for (const auto& l : lines) ww::featureRunAs(app, l, resident::personWho());
    if (upMs() < next) return;
    next = upMs() + 1000;
    lookAtCheck();
    const bool quiet = upMs() - g_touched > g_quietMs;
    for (size_t i = 0; i < g_jobs.size(); ++i) {
        const long long due = g_jobs[i].due();
        if (!due || (!quiet && now() - due < kPatience)) continue;
        const Job j = g_jobs[i];             // one in a second; put down as done first, so a desk that ends in it does not do it again
        g_jobs[i].last = now();
        if (!j.every) g_jobs.erase(g_jobs.begin() + (long)i);
        saveJobs();
        perform(app, j);
        g_doing = true;
        return;
    }
    if (!TNightView::unread() || g_check || (quiet && g_touched) || (!g_doing && !g_touched)) return;
    // Somebody is here, or the desk has just been opened: what is new, without taking the keys from the window they are in.
    TView* was = TProgram::deskTop->current;
    spawn(app, {});
    if (was && !matches(static_cast<TWindow*>(was))) was->select();
    if (auto* w = ww::frontWindow<TNightWindow>()) w->view->drawView();
    g_read = g_log.back().when;
    g_doing = false;
    saveJobs();
}

std::string state() {
    std::string out = "{\"jobs\":[";
    for (size_t i = 0; i < g_jobs.size(); ++i) out += (i ? "," : "") + ("{\"n\":" + std::to_string(i + 1)) + ",\"at\":" + json_quote(g_jobs[i].clock()) + ",\"every\":" + (g_jobs[i].every ? "true" : "false") + ",\"what\":" + json_quote(g_jobs[i].what) + ",\"due\":" + (g_jobs[i].due() ? "true" : "false") + "}";
    out += "],\"done\":[";
    for (size_t i = g_log.size() > 20 ? g_log.size() - 20 : 0, n = 0; i < g_log.size(); ++i, ++n) out += (n ? "," : "") + ("{\"when\":" + std::to_string(g_log[i].when)) + ",\"text\":" + json_quote(g_log[i].text) + ",\"show\":" + json_quote(g_log[i].line) + "}";
    return out + "],\"unread\":" + std::to_string(TNightView::unread()) + ",\"checking\":" + (g_check ? "true" : "false") + "}";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = name == "night" || name == "night_state";
    if (!*handled) return "";
    const Params p(kv);
    const std::string action = name == "night_state" ? "state" : p.str("action", "state");
    if (action == "state") return state();
    if (action == "add") {
        int h = -1, m = -1;
        const std::string at = p.str("at", "03:00");
        if (std::sscanf(at.c_str(), "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return "err at= is a time: 03:00";
        const std::string bad = wrong(p.str("what"));
        if (!bad.empty()) return "err " + bad;
        if (p.str("what").find('\n') != std::string::npos || p.str("what").size() > 300) return "err a job is one line of 300 letters at most";
        if (g_jobs.size() >= kMostJobs) return "err " + std::to_string(kMostJobs) + " jobs are enough for a night";
        Job j;
        j.minute = h * 60 + m; j.what = p.str("what"); j.last = now();
        j.every = p.has("every") ? p.on("every") : j.what.compare(0, 4, "app ") != 0;
        g_jobs.push_back(j);
        saveJobs();
        return state();
    }
    if (action == "drop") {
        const int n = p.num("n");
        if (n < 1 || n > (int)g_jobs.size()) return "err n= is a job's number: night lists them";
        g_jobs.erase(g_jobs.begin() + (n - 1));
        saveJobs();
        return state();
    }
    if (action == "now") {                   // all of it at once, for whoever cannot wait
        const auto all = g_jobs;
        g_jobs.erase(std::remove_if(g_jobs.begin(), g_jobs.end(), [](const Job& j) { return !j.every; }), g_jobs.end());
        for (auto& j : g_jobs) j.last = now();
        saveJobs();
        for (const auto& j : all) perform(app, j);
        g_doing = true;
        return state();
    }
    return "err action is state, add, drop or now";
}

void start(TWwdosApp&) {
    if (const char* v = std::getenv("WWDOS_NIGHT_SKEW")) g_skew = std::atoll(v);
    if (const char* v = std::getenv("WWDOS_NIGHT_QUIET_MS")) g_quietMs = std::max(0LL, std::atoll(v));
    loadJobs();
    loadLog();
}
void afterEvent(TWwdosApp&, TEvent& e) { if (e.what & (evKeyDown | evMouse)) g_touched = upMs(); }

}  // namespace

WW_DESK_FEATURE(night_shift) {
    f.commands = {{"night", "The night shift: action=add at=03:00 what='tidy days=60'|check|'app IDEA'|'do COMMAND key=value' [every=0|1]; drop n=; now does all of it at once; state lists the jobs and what was done", false},
                  {"night_state", "The night's jobs and what was done, reading only", false}};
    f.exec = exec;
    f.start = start;
    f.tick = tick;
    f.afterEvent = afterEvent;
    f.windowTypes = {{"night", spawn, matches, nullptr, 72, 18}};
    f.menu = {{"N~i~ght shift", "open_night"}};
}
