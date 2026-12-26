// The house by itself, with no desk: a cat that is always in one room, however and whenever the house is asked (docs/house.md).
// usage: python3 tests/gap/house.py runs it; it prints what is wrong and ends with the number of things that are.
#include "../../app/house.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace house;
static int bad = 0;
static void check(bool ok, const char* what) { if (!ok && bad++ < 20) std::printf("wrong: %s\n", what); }

static std::vector<outside::Event> story(std::mt19937& dice, int rooms, double start) {
    std::vector<outside::Event> out;
    double t = start;
    unsigned char calls[kRooms + 1] = {};
    for (int lit = 0; lit < rooms || dice() % 12; ) {
        t += 1 + dice() % 900;
        outside::Event e;
        e.from = "house"; e.at = (long long)t; e.n = (long long)out.size() + 1;
        if (lit < rooms && (!lit || dice() % 3 == 0)) { e.what = "woke"; e.of = std::to_string(++lit); }
        else {
            const int r = 1 + dice() % lit;
            char v[9];
            std::snprintf(v, sizeof v, "%02x%02x%02x%02x", (unsigned)(dice() % 3 ? 0 : dice() % 16), (unsigned)dice() % 16, (unsigned)dice() % 16, (unsigned)(calls[r] += dice() % 4 == 0));
            e.what = "room"; e.of = std::to_string(r); e.value = v;
        }
        out.push_back(e);
    }
    return out;
}
static bool same(const House& a, const House& b, double t) {
    bool rooms = true;
    for (int r = 1; r <= kRooms; ++r) rooms = rooms && a.rooms[r].brought == b.rooms[r].brought && std::equal(a.rooms[r].is, a.rooms[r].is + 4, b.rooms[r].is);
    return rooms && a.lit == b.lit && catIn(a, t) == catIn(b, t) && marbleIn(a, t) == marbleIn(b, t);
}

int main() {
    std::mt19937 dice(12);
    long long asked = 0, walked = 0, out = 0, rolled = 0;
    for (int n = 0; n < 60; ++n) {
        const double start = 1766700000 + n * 1234;
        const auto all = story(dice, 1 + n % kRooms, start);
        const double end = (double)all.back().at + 60000;
        Life watched, late;
        int cat = 0, marble = 0;
        unsigned told = 0;
        std::vector<outside::Event> heard;
        for (double t = start - 50; t < end; t += 3 + dice() % 15) {
            // One desk is told everything at once, one hears each thing up to a minute late and is told in lumps.
            const House h = watched.at(all, 1, t);
            const int at = catIn(h, t);
            ++asked;
            check(h.lit == (int)std::count_if(all.begin(), all.end(), [&](const outside::Event& e) { return e.what == "woke" && e.at <= t; }), "a room is lit from when it was lit");
            check(h.lit ? at >= 1 && at <= (h.lit == kRooms ? kOut : h.lit) : !at, "she is in a room that is lit, or out");
            if (cat && at != cat) {
                ++walked;
                check(std::abs(at - cat) == 1, "she goes through one door at a time");
                const Room* a = &h.rooms[at == kOut ? kRooms : at]; const Room* b = &h.rooms[cat == kOut ? kRooms : cat];
                bool changed = false;                  // somebody may have shut it behind her in the last seconds
                for (const auto& e : all) changed = changed || (e.at > h.moved && e.at <= t);
                check(changed || (!a->has(kShut) && !b->has(kShut)), "not through a door that is shut");
            }
            out += at == kOut;
            cat = at;
            const int m = marbleIn(h, t);
            check(h.lit < kMarble ? !m : m >= 1 && m <= h.lit, "the marble is in the house");
            rolled += marble && m != marble; marble = m;
            const int ring = rings(h, t), up = answers(h, t);
            check(!(ring && up) && ring <= h.lit && up <= h.lit, "it rings in one room and then is answered in another");
            if (h.lit < kTelephone) check(!ring && !up, "no telephone yet");
            check(sings(h, t) <= h.lit && (sings(h, t) == 0 || !h.rooms[sings(h, t)].has(kSilent)), "a dark room has no part in the tune");
            if (dice() % 4 == 0) {
                size_t k = heard.size();
                while (k < all.size() && all[k].at <= t - (double)(dice() % 60)) heard.push_back(all[k++]);
                late.at(heard, ++told, t);
            }
            if (dice() % 40 == 0) { Life fresh; check(same(fresh.at(all, 1, t), h, t), "a desk that has just come agrees with one that was there all along"); }
        }
        heard = all;
        check(same(late.at(heard, ++told, end), watched.at(all, 1, end), end), "a desk that heard late agrees in the end");
        const double back = start + (end - start) / 3;
        Life fresh;
        check(same(watched.at(all, 1, back), fresh.at(all, 1, back), back), "turned back, it is as it was");
        auto less = all; less.pop_back();              // a block that was replaced: told again without its last
        Life other;
        check(same(watched.at(less, 2, end), other.at(less, 1, end), end), "what was taken back never happened");
    }
    std::printf("%lld looks, %lld walks, %lld times out, %lld rolls\n", asked, walked, out, rolled);
    check(walked > 500 && out > 20 && rolled > 20, "enough happened");
    return std::min(bad, 100);
}
