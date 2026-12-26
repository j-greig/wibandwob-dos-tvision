// How the twelve houses stand: house.h, docs/house.md. No views and no clock in here.
#include "house.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace house {

bool Houses::all() const { return std::all_of(lamp + 1, lamp + kHouses + 1, [](bool lit) { return lit; }); }

Houses at(const std::vector<outside::Event>& told, double time) {
    Houses h;
    for (const outside::Event& e : told) {
        if ((double)e.at > time) break;
        const int n = std::atoi(e.of.c_str());
        if (n < 1 || n > kHouses) continue;
        if (e.what == "woke" && n == h.sold + 1) {
            h.sold = n;
            h.lamp[n] = true;
            if (n == 1) h.first = (double)e.at;
        } else if (e.what == "room" && n <= h.sold && e.value.size() == 8 && e.value.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) {
            h.lamp[n] = !(std::strtoul(e.value.substr(0, 2).c_str(), nullptr, 16) & kOut);
        }
        // Two neighbours lit at once, and what is in one of them comes through.
        for (int k : {n, after(n)}) if (h.lamp[k] && h.lamp[before(k)]) h.open[k] = true;
    }
    return h;
}

namespace {
long long minutes(double t) { return (long long)std::floor(t / 60); }
int ofDay(double t) { return (int)(((minutes(t) % 1440) + 1440) % 1440); }
}  // namespace

int catIn(double t) { return ofDay(t) / 120 + 1; }
int since(int n, double t) { return (ofDay(t) - (n - 1) * 120 + 1440) % 1440; }

Stage stage(const Houses& h, int n, double t) {
    const int hours = since(n, t) / 120;
    return hours == 0 || h.all() ? kHere : hours < 3 ? kWarm : h.lamp[before(n)] || h.lamp[after(n)] ? kKept : kCold;
}

int visits(const Houses& h, double t) { return h.sold ? (int)(minutes(t) / 1440 - minutes(h.first) / 1440) + 1 : 0; }

int minding(const Houses& h, int n, double t) {
    const int days = visits(h, t) - 1 - (n > catIn(t) ? 1 : 0);      // where she has not been today, yesterday's is still there
    return days < 0 ? -1 : ((n - 1 - days) % 13 + 13) % 13;
}

}  // namespace house
