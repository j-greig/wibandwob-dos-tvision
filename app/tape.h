// The tape: what happened on the desk, kept in one file (docs/tape.md).
//
// A tape is an asciinema film (any player of those shows it) with more lines in it, which players pass over:
//   "o"  the screen's changed rows          "m"  a moment somebody named
//   "c"  a command that changed something: {"by":,"source":,"name":,"id": the window it made or used,"ok":,"kv":{...}}
//   "p"  the person's key or mouse, for playing a tape back into an empty desk
//   "s"  the desk as a workspace: a place to start again from
#pragma once

#include <map>
#include <string>
#include <vector>

#include "sgr_cells.h"
#include "shelf.h"

class TWwdosApp;
struct TEvent;

namespace tape {

const ww::Shelf& shelf();   // WWDOS_HOME/TAPES/NAME.cast

struct Act {
    double t;
    std::string by, source, name, id;
    bool ok;
    std::map<std::string, std::string> kv;
    size_t n = 0;                          // its place in the file: with the clock stopped, many things happen in one moment
};
struct Moment { double t; std::string text; size_t n = 0; };
struct Input { double t; std::string text; };

class Tape {
public:
    bool load(const std::string& name);     // from the shelf
    using Screen = std::vector<std::vector<ww::SgrCell>>;
    // The screen at a time. Going forward is quick; going back starts from a kept picture nearby.
    const Screen& at(double t);
    int actBefore(double t) const;          // index in acts of the last one, -1 for none

    std::string name, title;
    int width = 80, height = 25;
    double length = 0;
    std::vector<Act> acts;
    std::vector<Moment> marks, desks;       // desks: the "s" lines
    std::vector<Input> inputs;
private:
    std::vector<Moment> frames;
    struct Kept { size_t next; Screen screen; };
    std::vector<Kept> kept;
    Screen screen;
    size_t next = 0;                        // frames[0, next) are on the screen
};

std::string says(const Act& a);             // "wib: open_snake"
std::string clock(double seconds);          // 1:04
bool recording();

// Makes the desk what it was at a time: the last workspace on the tape before it, then the desk commands since. The
// present is saved first. Commands that reach past the desk are left out and named in the answer.
std::string fork(TWwdosApp& app, Tape& tape, double at);
std::string exportTo(Tape& tape, const std::string& as, double from, double to, int fps);

}  // namespace tape
