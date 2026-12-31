// The TB-303's one voice, worked out from its circuit: a saw or square, the diode ladder with half a capacitor where the
// sound goes in, two envelopes, and the accent's own store of charge, which is not empty yet when accents come close
// together, so the filter climbs. Values of the parts: Roland's service notes (19 February 1982) as read by Robin
// Whittle (firstpr.com.au/rwi/dfish/303-unique.html) and Prismal Labs' TB-303 research. Drive and echo are Roland's TB-03's.
#pragma once

#include <vector>

#include "sound/live.h"

namespace tb303 {

enum Knob { TUNING, CUTOFF, RESONANCE, ENVMOD, DECAY, ACCENT, VOLUME, DRIVE, ECHO, TIME, kKnobs };

class Voice : public sound::Live {
public:
    enum { kNote, kOff, kKnob, kWave, kEchoMs };
    Voice();
    // midi 36 is the low C. slide: glide there from the note before, whose gate is still open, and strike nothing.
    void note(int64_t at, double midi, bool accent, bool slide) { send({at, kNote, (accent ? 1 : 0) | (slide ? 2 : 0), midi, 0, nullptr}); }
    void off(int64_t at) { send({at, kOff, 0, 0, 0, nullptr}); }
    void knob(int64_t at, int k, double v) { send({at, kKnob, k, v, 0, nullptr}); }      // v 0 to 1
    void wave(int64_t at, bool square) { send({at, kWave, square ? 1 : 0, 0, 0, nullptr}); }
    void echoMs(int64_t at, double ms) { send({at, kEchoMs, 0, ms, 0, nullptr}); }

protected:
    void take(const Event& e) override;
    double next(sound::Bus& bus) override;

private:
    double k_[kKnobs], to_[kKnobs];     // knobs glide to where they are put: no steps to be heard
    bool square_ = false, gate_ = false, accent_ = false;
    double pitch_ = 36, target_ = 36, ph_ = 0;
    double main_ = 0, loud_ = 0, open_ = 0, store_ = 0, sweep_ = 0, soft_ = 0;
    double v_[4] = {}, back_ = 0, in_ = 0, inLow_ = 0, out_ = 0, last_ = 0;
    double w_ = 0.01, step_ = 0, res_ = 0, gain_ = 0;
    int control_ = 0;
    std::vector<float> line_;
    size_t at_ = 0;
    double echo_ = 0, echoTo_ = 0, dark_ = 0;
};

}  // namespace tb303
