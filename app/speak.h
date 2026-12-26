// Any window can talk (docs/voices.md): Wib and Wob's voices for the whole desk, one line at a time.
#pragma once

#include <string>
#include <vector>

namespace speak {

struct Line {
    std::string who;      // wib, wob or scramble
    std::string words;
    std::string window;   // the window that says it, "" for the desk
};

// Puts lines at the end of what is being said. "" or what is wrong (and then nothing is said).
std::string say(const std::vector<Line>& lines);

}  // namespace speak
