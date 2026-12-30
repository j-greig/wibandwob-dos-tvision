#include "note_line.h"

#include <cctype>
#include <cstdlib>
#include <sstream>

namespace line {

static const char* const kNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

std::string noteWord(int n) {
    int oct = 0;
    while (n < 0) { n += 12; --oct; }
    while (n >= 12) { n -= 12; ++oct; }
    return kNames[n] + std::string((size_t)std::abs(oct), oct < 0 ? ',' : '\'');
}

bool readNote(const std::string& w, int& note) {
    if (w.empty()) return false;
    if (std::isdigit((unsigned char)w[0])) {
        note = std::atoi(w.c_str()) - 36;
        return w.find_first_not_of("0123456789") == std::string::npos && note >= kLow && note <= kHigh;
    }
    static const int at[7] = {9, 11, 0, 2, 4, 5, 7};
    const int c = std::toupper((unsigned char)w[0]);
    if (c < 'A' || c > 'G') return false;
    int n = at[c - 'A'];
    for (size_t i = 1; i < w.size(); ++i) {
        if (w[i] == '#') ++n;
        else if (w[i] == 'b') --n;
        else if (w[i] == '\'') n += 12;
        else if (w[i] == ',') n -= 12;
        else return false;
    }
    note = n;
    return n >= kLow && n <= kHigh;
}

std::string text(const Line& l) {
    std::string out;
    for (int i = 0; i < l.last; ++i) {
        const Step& s = l.s[i];
        if (i) out += " ";
        if (s.note == kRest) out += ".";
        else if (s.note == kTie) out += "-";
        else out += noteWord(s.note) + (s.accent ? "!" : "") + (s.slide ? "~" : "");
    }
    return out;
}

std::string parse(const std::string& words, Line& l) {
    Line made;
    made.name = l.name;
    std::istringstream in(words);
    int i = 0;
    for (std::string w; in >> w; ++i) {
        if (w == "|") { --i; continue; }
        if (i >= kSteps) return "a line has at most 16 steps";
        Step& s = made.s[i];
        if (w == "." || w == "r") continue;
        if (w == "-" || w == "_") { s.note = kTie; continue; }
        const std::string was = w;
        while (!w.empty() && (w.back() == '!' || w.back() == '~')) { (w.back() == '!' ? s.accent : s.slide) = true; w.pop_back(); }
        if (!readNote(w, s.note)) return "'" + was + "' is not a step: a note such as C, F# or Bb with ' up , down ! accent ~ slide, - to hold, . to rest";
    }
    if (!i) return "text is up to 16 steps, such as C C' . Eb! G~ - . C";
    made.last = i;
    l = made;
    return "";
}

Line random(unsigned seed) {
    unsigned x = seed * 2654435761u + 12345u;
    auto die = [&](int n) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (int)(x % (unsigned)n); };
    for (int i = 0; i < 5; ++i) die(2);
    static const int scales[4][7] = {{0, 3, 5, 7, 10, 0, 12}, {0, 1, 3, 7, 10, 0, 12}, {0, 3, 6, 7, 10, 0, 0}, {0, 2, 3, 7, 8, 0, 12}};
    const int* scale = scales[die(4)];
    const int root = die(3) ? 0 : die(5);
    int pool[4];                                      // a line of three or four notes, the first of them home
    pool[0] = 0;
    for (int i = 1; i < 4; ++i) pool[i] = scale[1 + die(6)];
    Line l;
    l.name = "found " + std::to_string(seed);
    for (int i = 0; i < kSteps; ++i) {
        Step& s = l.s[i];
        if (i && die(100) < 24) { if (i > 1 && sounds(l.s[i - 1]) && die(4) == 0) s.note = kTie; continue; }
        s.note = root + pool[die(3) ? die(4) : 0];
        const int jump = die(10);
        if (jump < 2) s.note += 12; else if (jump < 3) s.note -= 12;
        s.accent = die(100) < 32;
        s.slide = die(100) < 26;
    }
    if (!sounds(l.s[0])) l.s[0].note = root;
    l.s[kSteps - 1].slide = l.s[kSteps - 1].slide && sounds(l.s[0]);
    return l;
}

}  // namespace line
