// What happens in the house: house.h, docs/house.md. No views and no clock in here.
#include "house.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace house {
namespace {

const double kStay = 600;                    // she stays where she was called this long, and changes her mind this often

// A number that looks thrown, the same on every desk.
unsigned dice(long long a, int b) {
    uint64_t x = (uint64_t)a * 0x9E3779B97F4A7C15ull + (uint64_t)b * 0xBF58476D1CE4E5B9ull;
    x ^= x >> 31; x *= 0x94D049BB133111EBull; x ^= x >> 29;
    return (unsigned)(x >> 16);
}
bool open(const House& h, int a, int b) {    // the way between two rooms next to each other
    auto shut = [&](int r) { return r >= 1 && r <= kRooms && h.rooms[r].has(kShut); };
    return h.gives(kDoor) && !shut(a) && !shut(b) && std::max(a, b) <= (h.gives(kFrontDoor) ? kOut : h.lit);
}
int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

}  // namespace

void Life::hear(const outside::Event& e) {
    const int r = std::atoi(e.of.c_str());
    if (r < 1 || r > kRooms) return;
    Room& room = h.rooms[r];
    if (e.what == "woke" && r == h.lit + 1) {
        room.woke = (double)e.at;
        h.lit = r;
        if (r == 1) h.cat = h.from = 1;
        if (r == kMarble) h.marble = h.rolledFrom = r;
        target = r; called = (double)e.at;   // a new room: she goes to see it
    } else if (e.what == "room" && r <= h.lit && e.value.size() == 8) {
        unsigned char is[4];
        for (int i = 0; i < 4; ++i) {
            const int a = hex(e.value[i * 2]), b = hex(e.value[i * 2 + 1]);
            if (a < 0 || b < 0) return;
            is[i] = (unsigned char)(a * 16 + b);
        }
        is[kPaper] &= 15; is[kTable] &= 15;  // a newer contract may say more than this desk knows
        if (is[kCalls] != room.is[kCalls]) { target = r; called = (double)e.at; }
        std::copy(is, is + 4, room.is);
    }
}

void Life::step(double t) {
    h.from = h.cat;
    if (!h.lit) return;
    if (t - called >= kStay) {
        const long long k = (long long)std::floor((t - called) / kStay);
        target = 1 + (int)(dice((long long)called + k * 7919, 1) % (unsigned)(h.gives(kFrontDoor) ? kOut : h.lit));
    }
    const int to = h.cat + (target > h.cat) - (target < h.cat);
    if (to != h.cat && open(h, h.cat, to)) {
        const int left = h.cat;
        h.cat = to; h.moved = t;
        if (h.gives(kLetterbox) && to <= kRooms && left <= kRooms && h.rooms[left].is[kTable]) h.rooms[to].brought = h.rooms[left].is[kTable];
        if (h.gives(kLetterbox) && left == kOut) h.rooms[to].brought = 1 + (int)(dice((long long)t, 2) % 15);   // from outside
    }
    if (h.gives(kMarble)) {
        // She pushes it when it is where she has just walked in, the way she was going, or off the wall and back.
        h.rolledFrom = h.marble;
        if (h.cat == h.marble && h.from != h.cat) {
            const auto free = [&](int way) { const int to = h.marble + way; return to >= 1 && to <= h.lit && open(h, h.marble, to); };
            int way = h.cat > h.from ? 1 : -1;
            if (!free(way)) way = -way;
            while (free(way)) h.marble += way;
            h.rolled = t + kWalk / 2;
        }
    }
}

const House& Life::at(const std::vector<outside::Event>& told, unsigned rev, double time) {
    // Something was told late or taken back, or the clock was turned back: from the beginning.
    if (rev != revision) {
        const double seen = first + steps * kStep;
        if (next > told.size() || (next < told.size() && steps >= 0 && told[next].at <= seen)) fresh = true;
        if (next && next <= told.size() && steps >= 0 && told[0].at != (long long)first) fresh = true;
        if (told.empty() || told.back().n < (long long)told.size()) fresh = true;
        revision = rev;
    }
    if (fresh || (steps >= 0 && time < first + steps * kStep)) { *this = Life(); revision = rev; fresh = false; }
    if (told.empty()) return h;
    if (steps < 0) { first = (double)told[0].at; steps = 0; }
    // Everything in order of its time: what was told, and a step of hers every kStep.
    for (;;) {
        const double s = first + (steps + 1) * kStep;
        const double e = next < told.size() ? (double)told[next].at : 1e18;
        if (std::min(s, e) > time) break;
        if (e <= s) hear(told[next++]);
        else { ++steps; step(s); }
    }
    return h;
}

int catIn(const House& h, double t) { return h.from != h.cat && t < h.moved + kWalk / 2 ? h.from : h.cat; }

int marbleIn(const House& h, double t, double* across) {
    if (!h.gives(kMarble)) return 0;
    if (across) *across = 0.5;
    const int way = h.marble > h.rolledFrom ? 1 : -1, rooms = std::abs(h.marble - h.rolledFrom);
    if (!rooms || t >= h.rolled + 1.0 * rooms) return h.marble;
    if (t < h.rolled) return h.rolledFrom;
    const double gone = 0.5 + (t - h.rolled);                   // a room a second
    if (across) *across = way > 0 ? gone - std::floor(gone) : 1 - (gone - std::floor(gone));
    return h.rolledFrom + way * (int)std::floor(gone);
}

namespace {
// Every six minutes it rings somewhere, and is answered somewhere else.
int telephone(const House& h, double t, bool answered) {
    if (!h.gives(kTelephone)) return 0;
    const long long k = (long long)std::floor(t / 360);
    const double in = t - k * 360.0;
    const int a = 1 + (int)(dice(k, 3) % (unsigned)h.lit), b = 1 + (a - 1 + 1 + (int)(dice(k, 4) % (unsigned)(h.lit - 1))) % h.lit;
    return !answered && in < 9 ? a : answered && in >= 9 && in < 60 ? b : 0;
}
}  // namespace
int rings(const House& h, double t) { return telephone(h, t, false); }
int answers(const House& h, double t) { return telephone(h, t, true); }

int sings(const House& h, double t) {
    if (!h.gives(kRadio)) return 0;
    const int part = 1 + (int)((long long)std::floor(t / 0.75) % 16);  // twelve parts and a rest of four; a part whose room is not lit is not heard
    return part <= h.lit && !h.rooms[part].has(kSilent) ? part : 0;
}

double drips(const House& h, double t) {
    if (!h.gives(kTap)) return 0;
    const double at = std::fmod(t / 1.5, h.lit + 2.0);          // down through one room, then the next, then nothing for a breath
    return at < h.lit ? 1 + at : 0;
}

bool night(const House& h, double t) {
    if (!h.gives(kClock)) return false;
    const int hour = (int)((long long)std::floor(t / 3600) % 24);
    return hour >= 21 || hour < 6;
}

}  // namespace house
