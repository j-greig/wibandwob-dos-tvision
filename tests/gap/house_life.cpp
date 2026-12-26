// The twelve houses by themselves, with no desk (docs/house.md): what is lit, what has opened and where she is, for sales made up at random.
// usage: python3 tests/gap/house.py runs it; it prints what is wrong and ends with the number of things that are.
#include "../../app/house.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>

using namespace house;
static int bad = 0;
static void check(bool ok, const char* what) { if (!ok && bad++ < 20) std::printf("wrong: %s\n", what); }

int main() {
    std::mt19937 dice(12);
    long long looks = 0, kept = 0, cold = 0, everywhere = 0;
    for (int n = 0; n < 300; ++n) {
        std::vector<outside::Event> all;
        double t = 1766700000 + n * 7777;
        const int houses = n % (kHouses + 1);
        bool lamp[kHouses + 1] = {}, open[kHouses + 1] = {};           // kept by hand beside it
        for (int sold = 0; sold < houses || dice() % 10; ) {
            t += 1 + dice() % 40000;
            outside::Event e;
            e.at = (long long)t; e.n = (long long)all.size() + 1;
            int of;
            if (sold < houses && (!sold || dice() % 2)) { e.what = "woke"; of = ++sold; lamp[of] = true; }
            else if (!sold) break;
            else { of = 1 + dice() % sold; const bool out = dice() % 3 == 0; e.what = "room"; e.value = out ? "01000000" : "00ffffff"; lamp[of] = !out; }
            e.of = std::to_string(of);
            all.push_back(e);
            for (int k = 1; k <= kHouses; ++k) if (lamp[k] && lamp[before(k)]) open[k] = true;
            const Houses h = at(all, t);
            check(h.sold == sold, "sold in order");
            for (int k = 1; k <= kHouses; ++k) { check(h.lamp[k] == lamp[k], "a lamp is as its holder left it"); check(h.open[k] == open[k], "a wall opens when both sides are lit, and stays open"); }
            for (int look = 0; look < 20; ++look) {
                const double when = t + dice() % 200000;
                int here = 0;
                bool taken[13] = {};
                ++looks;
                for (int k = 1; k <= kHouses; ++k) {
                    const Stage s = stage(h, k, when);
                    here += s == kHere; kept += s == kKept; cold += s == kCold;
                    if (s == kCold) check(!h.lamp[before(k)] && !h.lamp[after(k)], "a lamp next door keeps the cold out");
                    if (s == kKept) check(h.lamp[before(k)] || h.lamp[after(k)], "a house is never kept warm by its own lamp");
                    const int m = minding(h, k, when);
                    check(m >= -1 && m < 13, "one of thirteen things");
                    if (m >= 0) { check(!taken[m], "a thing is in one house at a time"); taken[m] = true; }
                }
                check(here == (h.all() ? kHouses : 1), "she is in one house, or in all of them");
                everywhere += h.all();
                check(stage(h, catIn(when), when) == kHere && since(catIn(when), when) < 120, "and it is the one the clock says");
            }
        }
        if (!all.empty()) {
            const double early = (double)all[all.size() / 2].at;
            const std::vector<outside::Event> half(all.begin(), all.begin() + all.size() / 2 + 1);
            const Houses a = at(all, early), b = at(half, early);
            check(a.sold == b.sold && std::equal(a.lamp, a.lamp + kHouses + 1, b.lamp) && std::equal(a.open, a.open + kHouses + 1, b.open), "what comes later is not known before");
        }
    }
    const Houses none = at({}, 1766700000);
    check(!none.sold && visits(none, 1766700000) == 0 && minding(none, 3, 1766700000) == -1, "with nothing sold she still sleeps, and leaves no hair");
    std::printf("%lld looks, %lld kept warm, %lld cold, %lld with her in every house\n", looks, kept, cold, everywhere);
    check(kept > 1000 && cold > 1000 && everywhere > 100, "enough happened");
    return std::min(bad, 100);
}
