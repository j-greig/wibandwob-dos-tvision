// See desk_clock.h.
//
//   desk_clock [rate= wall= seed=]        what time the desk has, and at what pace; rate=0 stops it
//   desk_step ms= [hands=1 file=]         moves a desk on by ms, whatever its pace, and optionally writes what it shows
#define Uses_TProgram
#define Uses_TTimerQueue
#include "desk_clock.h"

#include "art_view.h"
#include "command_params.h"
#include "desk_feature.h"
#include "wwdos_app.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <new>
#include <random>
#include <sstream>

namespace ww {

namespace {

using Real = std::chrono::steady_clock;
const int kSliceMs = 20;             // a step runs the desk this often inside itself, as the event loop would
const double kMostRate = 16;

struct State {
    std::mutex lock;                 // the sound and notes threads ask the time too
    Real::time_point desk = Real::now(), real = desk;   // at the real moment, the desk had this time
    double rate = 1, wallAhead = 0;  // wallAhead: seconds between the desk's time of day and the world's at rate 1
    double wallAt = 0;               // the desk's time of day at desk
    double handsAhead = 0;           // milliseconds: hands go on while the desk stands still
    bool handsFree = false, touched = false, seeded = false;
    std::mt19937 dice;
    State() { wallAt = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count(); }
    Real::time_point now(Real::time_point r) const {
        if (!touched) return r;
        return desk + std::chrono::duration_cast<Real::duration>((r - real) * rate);
    }
    // From here on the pace is what it is set to next; what has passed stays passed.
    void settle() {
        const auto r = Real::now(), d = now(r);
        wallAt = wall(r);
        handsAhead = hands(r);
        desk = d;
        real = r;
        touched = true;
    }
    double hands(Real::time_point r) const {
        const double gone = std::chrono::duration<double, std::milli>(r - real).count();
        return handsAhead + (handsFree && touched ? gone * std::max(0.0, 1 - rate) : 0);
    }
    double wall(Real::time_point r) const {
        if (!touched) return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
        return wallAt + std::chrono::duration<double>(now(r) - desk).count();
    }
};
State& state() { static State s; return s; }
bool g_stepping = false;

TTimePoint deskMs() {
    return (TTimePoint)std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}

// TProgram keeps its timers in a private member and gives no way to choose their clock. An explicit instantiation may
// name a private member, which is the one door the language leaves open.
template <TTimerQueue* Q> struct Timers { friend TTimerQueue* programTimers() { return Q; } };
TTimerQueue* programTimers();

void seed(unsigned n) {
    state().dice.seed(n);
    state().seeded = true;
    std::srand(n);
}

std::string say() {
    char day[32];
    const std::time_t t = wallTime();
    std::strftime(day, sizeof day, "%Y-%m-%dT%H:%M:%S", std::localtime(&t));
    std::ostringstream o;
    o << "{\"rate\":" << clockRate() << ",\"ms\":" << deskMs() << ",\"wall\":\"" << day << "\",\"seeded\":" << (state().seeded ? "true" : "false") << "}";
    return o.str();
}

// "03:00", "2026-12-26T03:00" or seconds since 1970.
bool readWall(const std::string& s, double& out) {
    int y, mo, d, h, m, sec = 0;
    std::time_t now = wallTime();
    std::tm tm = *std::localtime(&now);
    if (std::sscanf(s.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &m, &sec) >= 5) { tm.tm_year = y - 1900; tm.tm_mon = mo - 1; tm.tm_mday = d; }
    else if (std::sscanf(s.c_str(), "%d:%d:%d", &h, &m, &sec) < 2) {
        char* end = nullptr;
        out = std::strtod(s.c_str(), &end);
        return end != s.c_str() && !*end && out >= 0;
    }
    if (h < 0 || h > 23 || m < 0 || m > 59 || sec < 0 || sec > 59) return false;
    tm.tm_hour = h; tm.tm_min = m; tm.tm_sec = sec; tm.tm_isdst = -1;
    out = (double)std::mktime(&tm);
    return out >= 0;
}

using KV = std::map<std::string, std::string>;

std::string pace(const KV& kv) {
    const Params p(kv);
    State& s = state();
    if (kv.count("rate")) {
        const double r = std::atof(p.str("rate").c_str());
        if (!(r >= 0 && r <= kMostRate)) return "err rate goes from 0 (stopped) to 16; 1 is real time";
        std::lock_guard<std::mutex> g(s.lock);
        s.settle();
        s.rate = r;
    }
    if (kv.count("wall")) {
        double w = 0;
        if (!readWall(p.str("wall"), w)) return "err wall is a time like 03:00 or 2026-12-26T03:00";
        std::lock_guard<std::mutex> g(s.lock);
        s.settle();
        s.wallAt = w;
    }
    if (kv.count("hands")) {
        std::lock_guard<std::mutex> g(s.lock);
        s.settle();
        s.handsFree = p.num("hands", 0) != 0;
    }
    if (kv.count("seed")) seed((unsigned)std::strtoul(p.str("seed").c_str(), nullptr, 10));
    return say();
}

std::string step(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    if (g_stepping) return "err the desk is already in a step";
    const double ms = std::atof(p.str("ms", "40").c_str());
    if (!(ms > 0 && ms <= 600000)) return "err ms goes from 1 to 600000";
    clockRun(app, ms, p.num("hands", 0) != 0);
    if (afterStep) afterStep(app);
    const std::string file = p.str("file");
    if (!file.empty()) return deskRun(app, "desk_frame", {{"file", file}});
    return "ok";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    if (name == "desk_clock") return pace(kv);
    if (name == "desk_step") return step(app, kv);
    *handled = false;
    return "";
}

}  // namespace

template struct Timers<&TProgram::timerQueue>;

void (*afterStep)(TWwdosApp& app) = nullptr;

void clockRun(TWwdosApp& app, double ms, bool hands) {
    g_stepping = true;
    for (double left = ms; left > 1e-6;) {
        const double slice = std::min<double>(left, kSliceMs);
        left -= slice;
        {
            std::lock_guard<std::mutex> g(state().lock);
            state().settle();
            const auto by = std::chrono::duration_cast<Real::duration>(std::chrono::duration<double, std::milli>(slice));
            if (hands) state().handsAhead += slice;
            else { state().desk += by; state().wallAt += slice / 1000; }
        }
        app.idle();
    }
    g_stepping = false;
    TArtView::drawLate();
}
void clockStop() { pace({{"rate", "0"}}); }
void clockHold(bool on) { if (on) state().lock.lock(); else state().lock.unlock(); }

Clock::time_point Clock::now() noexcept {
    std::lock_guard<std::mutex> g(state().lock);
    return state().now(Real::now());
}
Clock::time_point handsNow() noexcept {
    std::lock_guard<std::mutex> g(state().lock);
    const auto r = Real::now();
    return state().now(r) + std::chrono::duration_cast<Real::duration>(std::chrono::duration<double, std::milli>(state().hands(r)));
}
double wallSeconds() {
    std::lock_guard<std::mutex> g(state().lock);
    return state().wall(Real::now());
}
std::time_t wallTime() { return (std::time_t)wallSeconds(); }
double clockRate() {
    std::lock_guard<std::mutex> g(state().lock);
    return state().rate;
}
bool clockTouched() {
    std::lock_guard<std::mutex> g(state().lock);
    return state().touched;
}
bool clockStepping() { return g_stepping; }
unsigned dice() { return state().seeded ? (unsigned)state().dice() : std::random_device{}(); }

void clockStart() {
    TTimerQueue* q = programTimers();
    q->~TTimerQueue();
    new (q) TTimerQueue(deskMs);
    if (const char* n = std::getenv("WWDOS_SEED")) seed((unsigned)std::strtoul(n, nullptr, 10));
    if (const char* r = std::getenv("WWDOS_RATE")) {
        pace({{"rate", r}});
        // A seeded desk that starts stopped starts at the same moment every time: a part of a millisecond left over
        // from the real clock would put a tick in one frame on one run and in the next on another.
        if (state().seeded && !clockRate()) state().desk = Real::time_point(std::chrono::hours(1));
    }
}

}  // namespace ww

WW_DESK_FEATURE(desk_clock) {
    f.commands = {
        {"desk_clock", "The desk's own clock: rate= is its pace (1 real time, 0.25 slow, 0 stopped, at most 16), wall= its time of day (03:00), seed= makes chance fall the same way each time, hands=1 lets pointers and gliding windows go on at real pace while the rest is slow or stopped; with nothing, what they are", false},
        {"desk_step", "Move the whole desk on by ms= (40), best with the clock stopped: windows, sprites, weather and timers; hands=1 moves only pointers and gliding windows, and everything else stands still; file= also writes what it shows then, as desk_frame does", false},
    };
    f.exec = ww::exec;
}
