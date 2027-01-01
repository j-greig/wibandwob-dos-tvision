// Floors that come and go over the desktop's own (TWibWobBackground::floor): the last one laid is on top, and a row it
// does not paint is painted by the one below. Each is in the pile once, so two laid in turns do not call each other.
#pragma once

#include "wibwob_background.h"

#include <algorithm>
#include <vector>

namespace ww {

using Floor = bool (*)(int y, TScreenCell* row, int width);

inline std::vector<Floor>& floors()
{
    static std::vector<Floor> pile;   // from the bottom up; the first is the desktop's own
    return pile;
}

inline void layFloor(Floor f)
{
    std::vector<Floor>& pile = floors();
    if (pile.empty()) {
        if (TWibWobBackground::floor) pile.push_back(TWibWobBackground::floor);
        TWibWobBackground::floor = [](int y, TScreenCell* row, int width) {
            return std::any_of(floors().rbegin(), floors().rend(), [&](Floor one) { return one(y, row, width); });
        };
    }
    pile.erase(std::remove(pile.begin(), pile.end(), f), pile.end());
    pile.push_back(f);
}

// What is laid over the finished floor, in turn: desk shadows first, then the strings between windows.
using Over = void (*)(int y, TScreenCell* row, int width);

inline std::vector<Over>& overs()
{
    static std::vector<Over> pile;
    return pile;
}

inline void setOver(Over f, bool on, bool lowest)
{
    std::vector<Over>& pile = overs();
    pile.erase(std::remove(pile.begin(), pile.end(), f), pile.end());
    if (on) pile.insert(lowest ? pile.begin() : pile.end(), f);
    TWibWobBackground::over = pile.empty() ? nullptr : +[](int y, TScreenCell* row, int width) { for (Over one : overs()) one(y, row, width); };
}
inline void layOver(Over f, bool on) { setOver(f, on, false); }
inline void underOver(Over f, bool on) { setOver(f, on, true); }

}  // namespace ww
