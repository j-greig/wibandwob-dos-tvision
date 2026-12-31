// An instrument whose sound is worked out while it plays, sample by sample, inside the mixer (Mixer::addLive): a knob that
// turns is heard at once, and one instrument can listen to another. What it should play comes as events with a time on the
// mixer's clock, so the same events give the same samples in any block size.
#pragma once

#include <algorithm>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>

#include "synth.h"

namespace sound {

constexpr double kWideRate = 2.0 * kRate;

// What else sounds on this sample. An instrument puts itself on the bus for those after it.
struct Bus { double drums = 0, acid = 0; };

class Live {
public:
    struct Event {
        int64_t at = 0;              // clock sample
        int kind = 0;                // the instrument's own
        int i = 0;
        double a = 0, b = 0;
        std::shared_ptr<const std::vector<int16_t>> pcm;
    };
    virtual ~Live() = default;
    // Two calls a clock sample (half 0 and 1), in order. Returns what is added to the mix.
    double tick(int64_t clock, int half, Bus& bus) {
        if (!half) {
            std::lock_guard<std::mutex> lk(mu_);
            while (!events_.empty() && events_.front().at <= clock) { Event e = std::move(events_.front()); events_.pop_front(); take(e); }
        }
        return next(bus);
    }
    virtual int order() const { return 0; }          // lower is worked out first
    // Events of one time keep the order they came in.
    void send(Event e) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = std::upper_bound(events_.begin(), events_.end(), e, [](const Event& a, const Event& b) { return a.at < b.at; });
        events_.insert(it, std::move(e));
        if (events_.size() > 4096) events_.pop_back();
    }
    // What waits from this time on is not played.
    void forget(int64_t from) {
        std::lock_guard<std::mutex> lk(mu_);
        events_.erase(std::remove_if(events_.begin(), events_.end(), [&](const Event& e) { return e.at >= from; }), events_.end());
    }

protected:
    virtual void take(const Event& e) = 0;
    virtual double next(Bus& bus) = 0;

private:
    std::mutex mu_;
    std::deque<Event> events_;
};

// tanh near enough, and quick: the filters take it a million times a second.
inline double bend(double x) {
    x = std::max(-3.0, std::min(3.0, x));
    const double s = x * x;
    return x * (27 + s) / (27 + 9 * s);
}

// A falling saw or a pulse with its corners rounded to what the rate can carry (polyBLEP). ph and step in turns.
inline double corner(double ph, double step) {
    if (ph < step) { const double t = ph / step; return t + t - t * t - 1; }
    if (ph > 1 - step) { const double t = (ph - 1) / step; return t * t + t + t + 1; }
    return 0;
}

}  // namespace sound
