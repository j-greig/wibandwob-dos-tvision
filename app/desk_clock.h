// The desk's one clock. Everything on the desk that moves by itself (timers, sprites, weather, sun, tapes, the drum
// machine when no speaker is playing) asks here what time it is, so the whole desk can be stopped, stepped a frame at
// a time, or run at another pace. docs/desk-clock.md.
//
// Use ww::Clock where you would write std::chrono::steady_clock: its time points are the same type. Keep the real clock
// for what the desk does not own: sockets, terminals' programs, models, and stamps on records that are kept.
#pragma once

#include <chrono>
#include <map>
#include <random>
#include <string>
#include <ctime>

class TWwdosApp;

namespace ww {

struct Clock {
    using duration = std::chrono::steady_clock::duration;
    using rep = duration::rep;
    using period = duration::period;
    using time_point = std::chrono::steady_clock::time_point;
    static constexpr bool is_steady = true;
    static time_point now() noexcept;
};

Clock::time_point handsNow() noexcept;   // what moves windows for somebody: goes on when the desk is stopped, if asked
double deskMillis();         // ms that the desk has lived since it opened
double wallSeconds();        // the time of day as the desk has it, seconds since 1970
std::time_t wallTime();
double clockRate();          // 1 is real time, 0 is stopped
bool clockTouched();         // true once somebody has changed the pace or stepped it
bool clockStepping();
void clockStepping(bool on);        // true inside desk_step: the event loop is not running
bool clockSeeded();
unsigned dice();             // a seed for a generator: from chance, or the next of a row that a seed fixed
unsigned diceRow();          // goes up each time somebody sets a seed
// A generator that lives as long as the desk, and begins again when the desk is given a seed.
class Dice {
public:
    std::mt19937& operator()() { if (const unsigned r = diceRow() + 1; r != row) { row = r; rng.seed(dice()); } return rng; }
private:
    std::mt19937 rng;
    unsigned row = 0;
};

void clockRun(TWwdosApp& app, double ms, bool hands = false);   // what desk_step does: the desk lives through ms at once
void clockStop();            // rate 0 from here on
void clockHold(bool on);     // held, no thread can be reading the clock: for the moment of a fork
extern void (*afterStep)(TWwdosApp& app);   // called when a desk_step is over and before its frame is written

void clockStart();           // before the first timer: Turbo Vision's timers follow this clock too
std::string clockPace(const std::map<std::string, std::string>& kv);   // the desk_clock command
void clockPass(double ms, bool hands);                                 // time passes: for the desk, or for hands alone

}  // namespace ww
