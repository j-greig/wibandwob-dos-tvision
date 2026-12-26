// Someone came back: how long the desk was alone, and what moved meanwhile.
// Commands came_back and look_back; the "came_back" event. docs/came-back-undo-layout.md.
//
// "Seen" is the person's own key, click, wheel or mouse at the console, never a socket caller. While
// nobody is seen, the act log says who did what; when a key comes after WWDOS_AWAY_MS or more, the
// absence is closed into one return and kept in WWDOS_HOME/CAMEBACK.TXT. Across a restart the acts log
// the residents keep on disk (life::earlierActs) says when the person was last here and when the desk closed.
#define Uses_TEvent
#define Uses_TWindow
#include "core/json_utils.h"
#include "desk_arrange.h"
#include "desk_feature.h"
#include "desk_status.h"
#include "resident_life.h"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>

namespace {

using arrange::Place;
using arrange::named;
using KV = std::map<std::string, std::string>;

struct Return {
    std::string left, back;        // local time, 2026-12-25 03:10:22
    long long away = 0;            // seconds
    long long closed = 0;          // of those, seconds the desk was not running
    std::string how;               // what the person did first: a key, a click, the mouse
    std::vector<std::string> changes;
};

const size_t kReturnsMax = 20, kChangesMax = 12;
std::vector<Return> g_returns;     // oldest first
long long g_awayMs = 120000;

long long g_seenMs = -1;           // on the act log's clock; -1: not yet in this waking
std::string g_seenHow;
uint64_t g_actN = 0, g_revision = 0;
bool g_placesDue = true;

// Since the person was last seen.
std::map<std::string, Place> g_left;                            // the windows as they were left
std::map<std::string, std::string> g_opener;                    // window -> who opened it
struct Gone { std::string title, by; };
std::map<std::string, Gone> g_gone;                             // window -> who closed it
struct Others { int count = 0; std::vector<std::string> names; };
std::map<std::string, Others> g_others;                         // who -> acts that moved no window

// The waking before this one, read once when it is first needed.
struct Before {
    bool read = false, found = false, clean = false;
    std::time_t left = 0, closed = 0;
    std::vector<std::string> changes;
};
Before g_before;
std::time_t g_startWall = 0;

std::string stamp(std::time_t t) {
    std::tm tm{};
    localtime_r(&t, &tm);
    char b[24];
    std::strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S", &tm);
    return b;
}

std::time_t parseStamp(const std::string& s) {
    std::tm tm{};
    if (std::sscanf(s.c_str(), "%d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec) != 6)
        return 0;
    tm.tm_year -= 1900;
    tm.tm_mon -= 1;
    tm.tm_isdst = -1;
    return std::mktime(&tm);
}

std::string span(long long s) {
    if (s < 60) return std::to_string(s) + " s";
    if (s < 3600) return std::to_string(s / 60) + " min";
    if (s < 86400) return std::to_string(s / 3600) + " h" + (s % 3600 >= 60 ? " " + std::to_string(s % 3600 / 60) + " min" : "");
    return std::to_string(s / 86400) + " d" + (s % 86400 >= 3600 ? " " + std::to_string(s % 86400 / 3600) + " h" : "");
}

bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

// ---------------------------------------------------------------- on disk

std::string file() { return life::home() + "/CAMEBACK.TXT"; }

void load() {
    std::ifstream f(file());
    std::string l;
    while (std::getline(f, l)) {
        if (l.empty() || l[0] == ';') continue;
        std::vector<std::string> c;
        std::istringstream in(l);
        std::string cell;
        while (std::getline(in, cell, '\t')) c.push_back(cell);
        if (c.size() < 5) continue;
        Return r;
        r.left = c[0]; r.back = c[1]; r.away = std::atoll(c[2].c_str()); r.closed = std::atoll(c[3].c_str()); r.how = c[4];
        r.changes.assign(c.begin() + 5, c.end());
        g_returns.push_back(r);
    }
    if (g_returns.size() > kReturnsMax) g_returns.erase(g_returns.begin(), g_returns.end() - kReturnsMax);
}

void save() {
    std::string tmp = file() + ".TMP";
    {
        std::ofstream f(tmp, std::ios::trunc);
        f << "; WIBWOB-DOS: each time somebody came back.\n"
             "; left<TAB>back<TAB>seconds away<TAB>of those, desk closed<TAB>how<TAB>what changed, one per cell\n";
        for (auto& r : g_returns) {
            f << r.left << '\t' << r.back << '\t' << r.away << '\t' << r.closed << '\t' << r.how;
            for (std::string c : r.changes) {
                std::replace(c.begin(), c.end(), '\t', ' ');
                f << '\t' << c;
            }
            f << '\n';
        }
        if (!f) return;
    }
    std::rename(tmp.c_str(), file().c_str());
}

const Before& before() {
    Before& b = g_before;
    if (b.read) return b;
    b.read = true;
    std::vector<life::EarlierAct> acts;   // newest first
    life::earlierActs(0, 2000, acts);
    if (acts.empty()) return b;
    b.closed = parseStamp(acts[0].when);
    b.clean = starts(acts[0].what, "closed (");
    for (auto& a : acts) {
        if (a.source == "console") { b.left = parseStamp(a.when); b.found = b.left != 0; break; }
        if (a.source == "app") continue;
        if (starts(a.what, "moved ") || starts(a.what, "resized ") || starts(a.what, "opened ") || starts(a.what, "closed "))
            b.changes.insert(b.changes.begin(), a.actor + " " + a.what + (starts(a.what, "opened ") ? " as " : ": ") + a.window);
    }
    return b;
}

// ---------------------------------------------------------------- what changed

void rememberPlaces() {
    g_left.clear();
    for (TWindow* w : arrange::windows()) { Place p = arrange::placeOf(w); g_left[p.id] = p; }
    g_placesDue = false;
}

void forget() {
    g_opener.clear();
    g_gone.clear();
    g_others.clear();
    g_placesDue = true;
}

std::vector<std::string> changes() {
    std::vector<std::string> out;
    std::map<std::string, Place> now;
    for (TWindow* w : arrange::windows()) { Place p = arrange::placeOf(w); now[p.id] = p; }
    auto who = [](const std::map<std::string, std::string>& m, const std::string& id, const char* word) {
        auto it = m.find(id);
        return it != m.end() ? it->second : arrange::changerOf(id, {word}).actor;
    };
    for (auto& kv : now) {
        const Place& p = kv.second;
        auto was = g_left.find(kv.first);
        if (was == g_left.end()) {
            out.push_back(who(g_opener, kv.first, "opened ") + " opened " + named(kv.first, p.title) + " (" + p.type + ")");
            continue;
        }
        const Place& o = was->second;
        if (o == p || (o.zoomed && p.zoomed)) continue;
        std::string by = arrange::changerOf(kv.first, {"moved ", "resized "}).actor + " ";
        bool sized = !(o.normal.b - o.normal.a == p.normal.b - p.normal.a);
        if (o.zoomed != p.zoomed) out.push_back(by + (p.zoomed ? "zoomed " : "unzoomed ") + named(kv.first, p.title));
        else out.push_back(by + (sized ? "resized " : "moved ") + named(kv.first, p.title) + " from " +
                           (sized ? arrange::rectWords(o.normal) : arrange::rectWords(o.normal).substr(0, arrange::rectWords(o.normal).find(' '))) +
                           " to " + (sized ? arrange::rectWords(p.normal) : arrange::rectWords(p.normal).substr(0, arrange::rectWords(p.normal).find(' '))));
    }
    for (auto& kv : g_left)
        if (!now.count(kv.first)) {
            auto g = g_gone.find(kv.first);
            out.push_back((g != g_gone.end() ? g->second.by : who({}, kv.first, "closed ")) + " closed " + named(kv.first, kv.second.title));
        }
    for (auto& kv : g_gone)
        if (!g_left.count(kv.first) && g_opener.count(kv.first))
            out.push_back(g_opener[kv.first] + " opened " + named(kv.first, kv.second.title) + " and " +
                          (kv.second.by == g_opener[kv.first] ? "" : kv.second.by + " ") + "closed it again");
    for (auto& kv : g_others) {
        std::string names;
        for (auto& n : kv.second.names) names += (names.empty() ? "" : ", ") + n;
        out.push_back(kv.first + ": " + std::to_string(kv.second.count) + (kv.second.count == 1 ? " other act (" : " other acts (") + names + ")");
    }
    return out;
}

void cap(std::vector<std::string>& v) {
    if (v.size() <= kChangesMax) return;
    size_t more = v.size() - kChangesMax;
    v.resize(kChangesMax);
    v.push_back("and " + std::to_string(more) + " more; acts has them all");
}

void absorb(const resident::ActRecord& a) {
    if (starts(a.what, "opened menu") || starts(a.what, "closed menu")) return;
    if (starts(a.what, "opened ")) {
        g_opener[a.window] = a.actor;
    } else if (starts(a.what, "closed ") && !a.window.empty()) {
        size_t p = a.what.find('"'), e = a.what.rfind('"');
        g_gone[a.window] = Gone{p != std::string::npos && e > p ? a.what.substr(p + 1, e - p - 1) : "", a.actor};
    } else if (a.source != "app" && !starts(a.what, "moved ") && !starts(a.what, "resized ")) {
        // The commands that put windows there are told by the windows; reads and the residents' sleep are not news.
        static const char* told[] = {"move_window", "resize_window", "move_many", "create_window", "close_window", "tile", "cascade",
                                     "close_all", "open_", "came_back", "layout_check", "desk_undo", "desk_redo", "pan_state",
                                     "sprite_state", "fell asleep", "woke", "dreamt", "claimed ", "rule: ", "mode: "};
        for (auto t : told) if (starts(a.what, t)) return;
        Others& o = g_others[a.actor];
        ++o.count;
        std::string name = a.what.substr(0, a.what.find(' '));
        if (o.names.size() < 4 && std::find(o.names.begin(), o.names.end(), name) == o.names.end()) o.names.push_back(name);
    }
}

// ---------------------------------------------------------------- seen, away, back

std::string headline(const Return& r) {
    return "away " + span(r.away) + ", " + r.left + " to " + r.back +
           (r.closed > 0 ? "; the desk was closed for " + span(r.closed) + " of it" : "") + "; back with " + r.how;
}

std::string json(const Return& r) {
    std::ostringstream os;
    os << "{\"left\":" << json_quote(r.left) << ",\"back\":" << json_quote(r.back) << ",\"away_s\":" << r.away << ",\"closed_s\":" << r.closed
       << ",\"how\":" << json_quote(r.how) << ",\"text\":" << json_quote(headline(r)) << ",\"changes\":[";
    for (size_t i = 0; i < r.changes.size(); ++i) os << (i ? "," : "") << json_quote(r.changes[i]);
    os << "]}";
    return os.str();
}

void back(Return r) {
    r.changes = changes();
    if (r.closed > 0) {
        std::vector<std::string> all = before().changes;
        std::vector<resident::ActRecord> acts;
        resident::lastActs(4000, acts);
        for (auto& a : acts) if (a.source == "app" && starts(a.what, "restored ")) { all.push_back("at the start the app " + a.what); break; }
        all.insert(all.end(), r.changes.begin(), r.changes.end());
        r.changes.swap(all);
    }
    cap(r.changes);
    g_returns.push_back(r);
    if (g_returns.size() > kReturnsMax) g_returns.erase(g_returns.begin());
    save();
    deskstatus::publish("came_back", json(r));
}

void seen(long long ms, const std::string& how) {
    if (ms <= g_seenMs) return;
    std::time_t now = std::time(nullptr);
    Return r;
    r.how = how;
    r.back = stamp(now);
    bool away = false;
    if (g_seenMs >= 0) {
        long long gap = ms - g_seenMs;
        away = gap >= g_awayMs;
        r.away = gap / 1000;
        r.left = stamp(now - (std::time_t)r.away);
    } else if (before().found) {
        r.away = std::max<long long>(0, now - before().left);
        r.closed = std::max<long long>(1, g_startWall - before().closed);
        r.left = stamp(before().left);
        away = r.away * 1000 >= g_awayMs;
    }
    if (away) back(r);
    g_seenMs = ms;
    g_seenHow = how;
    forget();
}

std::string howOf(const std::string& what) {
    if (what.find("a click") != std::string::npos || starts(what, "click") || starts(what, "double-click") || starts(what, "drag")) return "a click";
    return starts(what, "scroll") ? "the wheel" : "a key";
}

// Reads the act log on from where the last look stopped.
void drain() {
    uint64_t rev = resident::actsRevision();
    if (rev == g_revision) return;
    std::vector<resident::ActRecord> acts;
    resident::lastActs((size_t)std::min<uint64_t>(4000, rev - g_revision + 8), acts);   // every new act raised the revision
    g_revision = rev;
    for (auto& a : acts) {
        if (a.source == "console") seen(a.ms, howOf(a.what));   // typing on into one act moves its ms
        else if (a.n > g_actN) absorb(a);
        g_actN = std::max(g_actN, a.n);
    }
}

void start(TWwdosApp&) {
    if (const char* v = std::getenv("WWDOS_AWAY_MS")) if (*v) g_awayMs = std::max(1L, std::atol(v));
    g_startWall = std::time(nullptr);
    load();
    std::vector<resident::ActRecord> acts;
    resident::lastActs(1, acts);
    if (!acts.empty()) g_actN = acts[0].n;   // what the app opened at the start is how the desk was left
    g_revision = resident::actsRevision();
}

void tick(TWwdosApp&) {
    drain();
    if (g_placesDue) rememberPlaces();
}

void afterEvent(TWwdosApp&, TEvent& ev) {
    if (!(ev.what & (evKeyDown | evMouse)) || resident::eventWho().source != resident::Source::Console) return;
    drain();
    seen(resident::actsClockMs(), ev.what & evKeyDown ? "a key" : ev.what == evMouseWheel ? "the wheel" : ev.what == evMouseMove ? "the mouse" : "a click");
}

// ---------------------------------------------------------------- the answer

std::string answer(std::vector<std::string>* linesOut) {
    drain();
    long long now = resident::actsClockMs();
    bool touched = g_seenMs >= 0;
    long long idle = touched ? now - g_seenMs : -1;
    bool here = touched && idle < g_awayMs;
    std::vector<std::string> text, soFar;
    std::string lastSeen = touched ? stamp(std::time(nullptr) - (std::time_t)(idle / 1000)) : before().found ? stamp(before().left) : "";
    if (here) text.push_back("The person is here: " + g_seenHow + " " + span(idle / 1000) + " ago.");
    else if (touched) text.push_back("Nobody at the console for " + span(idle / 1000) + "; last seen " + lastSeen + ".");
    else {
        text.push_back("The desk started " + span(std::time(nullptr) - g_startWall) + " ago and nobody has touched it yet.");
        if (before().found)
            text.push_back("Before that: last seen " + lastSeen + "; the desk " + (before().clean ? "closed " : "stopped without closing ") + stamp(before().closed) +
                           " and was off for " + span(std::max<long long>(0, g_startWall - before().closed)) + ".");
        else text.push_back("No earlier visit is on record.");
    }
    if (!here) {
        if (!g_placesDue) soFar = changes();
        cap(soFar);
        text.push_back(soFar.empty() ? "Nothing has changed since." : "Since then:");
        for (auto& c : soFar) text.push_back("  " + c);
    }
    if (g_returns.empty()) text.push_back("No return on record: nobody has been away for " + span(g_awayMs / 1000) + " and come back.");
    else {
        const Return& r = g_returns.back();
        text.push_back("Latest return: " + headline(r) + ".");
        if (r.changes.empty()) text.push_back("  nothing moved meanwhile");
        for (auto& c : r.changes) text.push_back("  " + c);
        if (g_returns.size() > 1) text.push_back("Before that:");
        for (size_t i = g_returns.size() - 1, n = 0; i-- > 0 && n < 5; ++n)
            text.push_back("  " + headline(g_returns[i]) + "; " + std::to_string(g_returns[i].changes.size()) + " changes");
    }
    if (linesOut) *linesOut = text;
    std::ostringstream os;
    auto strings = [&](const std::vector<std::string>& v) {
        for (size_t i = 0; i < v.size(); ++i) os << (i ? "," : "") << json_quote(v[i]);
    };
    os << "{\"here\":" << (here ? "true" : "false") << ",\"last_seen\":" << json_quote(lastSeen) << ",\"idle_ms\":" << idle
       << ",\"away_after_ms\":" << g_awayMs << ",\"since\":[";
    strings(soFar);
    os << "],\"latest\":" << (g_returns.empty() ? "null" : json(g_returns.back())) << ",\"earlier\":[";
    for (size_t i = g_returns.size(), n = 0; i-- > 0;) if (i + 1 < g_returns.size()) os << (n++ ? "," : "") << json(g_returns[i]);
    os << "],\"text\":[";
    strings(text);
    os << "]}";
    return os.str();
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    auto action = kv.find("action");
    if (name == "came_back" && action != kv.end() && action->second == "show") {
        std::vector<std::string> lines;
        answer(&lines);
        return "{\"ok\":true,\"id\":" + json_quote(arrange::showText(app, "While you were away", lines)) + "}";
    }
    return answer(nullptr);
}

}  // namespace

WW_DESK_FEATURE(came_back) {
    f.commands = {
        {"came_back", "Is the person here, when were they last seen, how long was the desk alone before they came back, and which windows were opened, closed or moved meanwhile and by whom (text is the short telling). action=show opens it as a window. A return after WWDOS_AWAY_MS (2 min) or more is also pushed as the came_back event", false},
        {"look_back", "came_back's answer as a look: reads only, logs no act", false},
    };
    f.exec = exec;
    f.menu = {{"~W~hile you were away", "came_back action=show"}};
    f.start = start;
    f.tick = tick;
    f.afterEvent = afterEvent;
}
