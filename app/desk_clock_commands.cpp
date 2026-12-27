// The desk's clock as commands (docs/desk-clock.md).
//
//   desk_clock [rate= wall= seed= catch= over= hands=]   what time the desk has, and at what pace; rate=0 stops it
//   desk_step ms= [hands=1 file=]                        moves a desk on by ms, whatever its pace, and optionally writes what it shows
#include "art_view.h"
#include "command_params.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "sound/sound_host.h"
#include "sound/stream.h"
#include "wwdos_app.h"

#include <algorithm>
#include <cstdlib>

namespace ww {

namespace {

using KV = std::map<std::string, std::string>;
const int kSliceMs = 20;             // a step runs the desk this often inside itself, as the event loop would

std::string step(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    if (clockStepping()) return "err the desk is already in a step";
    const double ms = std::atof(p.str("ms", "40").c_str());
    if (!(ms > 0 && ms <= 600000)) return "err ms goes from 1 to 600000";
    clockRun(app, ms, p.num("hands", 0) != 0);
    if (afterStep) afterStep(app);
    const std::string file = p.str("file");
    if (!file.empty()) return deskRun(app, "desk_frame", {{"file", file}, {"caret", p.str("caret", "0")}});
    return "ok";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    if (name == "desk_clock") return clockPace(kv);
    if (name == "desk_step") return step(app, kv);
    *handled = false;
    return "";
}

}  // namespace

void (*afterStep)(TWwdosApp& app) = nullptr;

void clockRun(TWwdosApp& app, double ms, bool hands) {
    clockStepping(true);
    for (double left = ms; left > 1e-6;) {
        const double slice = std::min<double>(left, kSliceMs);
        left -= slice;
        clockPass(slice, hands);
        if (!hands) sound::streamStep(sound::clockMs());
        app.idle();
    }
    clockStepping(false);
    TArtView::drawLate();
}

}  // namespace ww

WW_DESK_FEATURE(desk_clock) {
    f.commands = {
        {"desk_clock", "The desk's own clock: rate= is its pace (1 real time, 0.25 slow, 0 stopped, at most 16), wall= its time of day (03:00), seed= makes chance fall the same way each time, catch= gains that many ms (or loses, below 0) over= so many, to fall in step with another desk, hands=1 lets pointers and gliding windows go on at real pace while the rest is slow or stopped; with nothing, what they are", false},
        {"desk_step", "Move the whole desk on by ms= (40), best with the clock stopped: windows, sprites, weather and timers; hands=1 moves only pointers and gliding windows, and everything else stands still; file= also writes what it shows then, as desk_frame does (caret=1 too)", false},
    };
    f.exec = ww::exec;
}
