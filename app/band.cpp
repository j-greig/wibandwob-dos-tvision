#include "band.h"

#define Uses_TProgram
#define Uses_TDeskTop
#include <tvision/tv.h>

#include <algorithm>
#include <cmath>
#include <map>

#include "command_params.h"
#include "desk_feature.h"
#include "sound/midi.h"
#include "sound/sound_host.h"
#include "tr808_view.h"

namespace band {
namespace {

std::vector<Player*> on_, due_;                       // sounding; waiting for the bar
std::vector<std::pair<const void*, std::function<void(double)>>> drums_;   // drum machines waiting for it
const void* leader_ = nullptr;                        // the drum machine that keeps the time
bool leads_ = false;                                  // its steps are ours
int step_ = -1, bpm_ = 120;
double nextAt_ = 0, lastMidi_ = 0;
TTimerId timer_ = nullptr;

double sixteenth() { return 15000.0 / bpm_; }

void rest() {
    if (timer_ && TProgram::application) TProgram::application->killTimer(timer_);
    timer_ = nullptr;
}

void wake() {
    rest();
    if (leads_ || (on_.empty() && due_.empty() && drums_.empty()) || !TProgram::application) return;
    timer_ = TProgram::application->setTimer((uint)std::max(1.0, nextAt_ - sound::clockMs() + 0.5), -1);
}

void play(int step, double atMs, double gapMs) {
    step_ = step;
    nextAt_ = atMs + gapMs;
    if (step % kBar == 0) {
        for (Player* p : due_) on_.push_back(p);
        due_.clear();
    }
    const auto now = on_;                             // a player may leave as it plays
    for (Player* p : now) if (std::find(on_.begin(), on_.end(), p) != on_.end()) p->bandStep(step % kBar, atMs, gapMs);
    jamStep(step % kBar);
}

// The band's own step, with no drum machine to follow. MIDI clock goes out from here then.
void own(double atMs) {
    const int step = (step_ + 1) % kBar;
    if (step == 0 && !drums_.empty()) {
        auto go = std::move(drums_);
        drums_.clear();
        for (auto& d : go) d.second(atMs);            // fires its first step, which is ours too
        if (leads_) return;
    }
    if (on_.empty() && due_.empty()) { step_ = -1; return; }
    if (sound::midi::clockOut()) {
        if (step_ < 0) sound::midi::send({0xFA}, atMs, "band");
        for (int k = 0; k < 6; ++k) sound::midi::send({0xF8}, atMs + k * sixteenth() / 6, "band");
        lastMidi_ = atMs + sixteenth();
    }
    play(step, atMs, sixteenth());
}

void poll() {
    const double now = sound::clockMs();
    if (leads_) return;
    if (now - nextAt_ > std::max(40.0, sixteenth())) nextAt_ = now;          // far behind: one step, and on from here
    for (int guard = 0; !leads_ && now + 0.5 >= nextAt_ && guard < 4 && !(on_.empty() && due_.empty() && drums_.empty()); ++guard) own(nextAt_);
    wake();
}

void quiet() {                                        // the last one has stopped
    if (!on_.empty() || leader_) return;
    if (!due_.empty() || !drums_.empty()) {           // nobody is left to wait for
        step_ = -1;
        nextAt_ = std::max(sound::clockMs(), nextAt_);
        wake();
        return;
    }
    if (step_ >= 0 && lastMidi_ > 0 && sound::midi::clockOut()) sound::midi::send({0xFC}, std::max(sound::clockMs(), lastMidi_), "band");
    lastMidi_ = 0;
    step_ = -1;
    rest();
}

}  // namespace

Player::~Player() { leave(this); }

bool playing(const Player* p) { return std::find(on_.begin(), on_.end(), p) != on_.end(); }
bool waiting(const Player* p) { return std::find(due_.begin(), due_.end(), p) != due_.end(); }
bool running() { return leader_ || !on_.empty(); }
bool anyone() { return running() || !due_.empty() || !drums_.empty(); }
int tempo() { return bpm_; }
int step() { return step_ < 0 ? -1 : step_ % kBar; }
std::vector<Player*> players() { auto all = on_; all.insert(all.end(), due_.begin(), due_.end()); return all; }

void join(Player* p, double atMs) {
    if (playing(p) || waiting(p)) return;
    const bool alone = !running();
    due_.push_back(p);
    if (!alone) return;
    const double now = sound::clockMs();
    step_ = -1;
    nextAt_ = atMs >= 0 && atMs <= now && now - atMs < sixteenth() ? atMs : now;
    poll();
}

void leave(Player* p) {
    const bool was = playing(p) || waiting(p);
    on_.erase(std::remove(on_.begin(), on_.end(), p), on_.end());
    due_.erase(std::remove(due_.begin(), due_.end(), p), due_.end());
    if (was) quiet();
}

void setTempo(int bpm) {
    bpm = std::max(35, std::min(300, bpm));
    bpm_ = bpm;
    if (TDeskTop* d = TProgram::deskTop)
        if (TView* v = d->first()) do {
            if (auto* w = dynamic_cast<TTR808Window*>(v)) if (w->view()->engine().tempo() != bpm) w->view()->apiAction("tempo", {{"bpm", std::to_string(bpm)}});
            v = v->next;
        } while (v != d->first());
    for (Player* p : players()) p->bandTempo();
}

void drumTempo(int bpm) {
    if (bpm == bpm_) return;
    bpm_ = bpm;
    for (Player* p : players()) p->bandTempo();
}

void drumFired(const void* drums, int step, double atMs, double gapMs, int bpm, bool sixteenths) {
    if (leader_ && leader_ != drums) return;
    const bool began = !leader_;
    leader_ = drums;
    bpm_ = bpm;
    if (began && !on_.empty() && step != 0 && !sixteenths) return;
    if (sixteenths) {
        leads_ = true;
        rest();
        play(step, atMs, gapMs);
    } else {                                          // triplets or thirty-seconds: the band keeps its own sixteenths from the bar
        const bool was = leads_;
        leads_ = false;
        if (began || was) { step_ = -1; nextAt_ = atMs; poll(); }
    }
}

void drumStopped(const void* drums) {
    if (leader_ != drums) return;
    leader_ = nullptr;
    leads_ = false;
    if (on_.empty()) { quiet(); return; }
    wake();
}

bool drumWaits(const void* drums, std::function<void(double)> go) {
    if (leader_ || on_.empty()) return false;         // nothing plays, or another drum machine does: that one may start when it likes
    drumGone(drums);
    drums_.push_back({drums, std::move(go)});
    return true;
}

bool drumWaiting(const void* drums) {
    for (auto& d : drums_) if (d.first == drums) return true;
    return false;
}

void drumGone(const void* drums) {
    drums_.erase(std::remove_if(drums_.begin(), drums_.end(), [&](const auto& d) { return d.first == drums; }), drums_.end());
    if (leader_ == drums) drumStopped(drums);
}

bool expired(void* timer) {
    if (!timer_ || timer != timer_) return false;
    timer_ = nullptr;
    poll();
    return true;
}

}  // namespace band
