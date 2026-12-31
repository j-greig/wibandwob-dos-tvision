// Sixteen steps of one-note-at-a-time music, as a TB-303 holds them, and their words: "C C' . Eb! G~ - Bb, .".
// A note, ' an octave up or , down (each may be doubled), ! accent, ~ slide into the next; - holds the note before; . is a rest.
#pragma once

#include <string>

namespace line {

const int kSteps = 16, kRest = -100, kTie = -101, kLow = -24, kHigh = 36;

struct Step { int note = kRest; bool accent = false, slide = false; };      // note: semitones over the low C (MIDI 36)
struct Line { std::string name; Step s[kSteps]; int last = kSteps; };

inline bool sounds(const Step& s) { return s.note > kRest; }
std::string noteWord(int note);                       // "C", "C#'", "Bb," as C# and A#: sharps only
bool readNote(const std::string& word, int& note);    // one note without flags; a MIDI number too
std::string text(const Line& l);
std::string parse(const std::string& words, Line& l); // "" or what is wrong
Line random(unsigned seed);                           // an acid line: few notes of one dark scale, octave jumps, slides

}  // namespace line
