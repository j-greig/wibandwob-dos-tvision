#include "tb303_voice.h"

#include <cmath>

namespace tb303 {

using sound::bend;
using sound::corner;
using sound::kWideRate;

namespace {
const int kOver = 4;                               // the filter runs at four times the wide rate
const double kFast = kWideRate * kOver, kTurn = 6.283185307179586;
double fall(double seconds, double rate) { return std::exp(-1.0 / (seconds * rate)); }
}

Voice::Voice() : line_((size_t)(kWideRate * 1.6), 0.f) {
    const double at[kKnobs] = {.5, .35, .6, .5, .4, .6, .7, .15, 0, .5};
    for (int i = 0; i < kKnobs; ++i) k_[i] = to_[i] = at[i];
    echo_ = echoTo_ = 0.36 * kWideRate;
}

void Voice::take(const Event& e) {
    switch (e.kind) {
        case kNote:
            target_ = e.a;
            accent_ = e.i & 1;
            if (!(e.i & 2) || !gate_) {           // struck: both envelopes begin; a slide leaves them to fall
                if (!gate_ && loud_ < 1e-3) pitch_ = target_;
                pitch_ = target_;
                main_ = 1;
                loud_ = 1;
            }
            gate_ = true;
            break;
        case kOff: gate_ = false; break;
        case kKnob: if (e.i >= 0 && e.i < kKnobs) to_[e.i] = std::max(0.0, std::min(1.0, e.a)); break;
        case kWave: square_ = e.i != 0; break;
        case kEchoMs: echoTo_ = std::max(200.0, std::min((double)line_.size() - 4, e.a * kWideRate / 1000)); break;
    }
}

double Voice::next(sound::Bus& bus) {
    static const double kGlide = 1 - fall(0.022, kWideRate);        // 100k into 0.22 uF
    static const double kKnobGlide = 1 - fall(0.006, kWideRate / 8);
    static const double kLoudFall = fall(1.1, kWideRate), kShut = 1 - fall(0.003, kWideRate), kOpen = 1 - fall(0.0009, kWideRate);
    static const double kSoft = 1 - fall(0.00155, kWideRate);       // 47k and 0.033 uF take the edge off a loud accent

    pitch_ += (target_ - pitch_) * kGlide;
    open_ += ((gate_ ? 1.0 : 0.0) - open_) * (gate_ ? kOpen : kShut);
    loud_ *= kLoudFall;

    // The accent's store: 47k and a diode in, 1 uF, the resonance knob's second half between, 100k out to the filter.
    const double knob = k_[RESONANCE], drive = accent_ ? main_ * k_[ACCENT] : 0;
    const double toStore = 1e3 + 50e3 * (1 - knob), toIn = 47e3 + 1e3 + 50e3 * knob;
    double tap = (store_ / toStore + drive / toIn) / (1 / toStore + 1 / toIn + 1 / 100e3);
    if (drive <= tap) tap = (store_ / toStore) / (1 / toStore + 1 / 100e3);
    store_ += (tap - store_) / toStore / 1e-6 / kWideRate;
    sweep_ = tap;
    soft_ += (drive - soft_) * kSoft;

    if (control_-- <= 0) {
        control_ = 7;
        for (int i = 0; i < kKnobs; ++i) k_[i] += (to_[i] - k_[i]) * kKnobGlide;
        // 1 uF through 68k, and the decay knob's 1M on top; an accent shorts the knob out.
        gain_ = fall(accent_ ? 0.068 : 0.068 + 0.95 * k_[DECAY] * k_[DECAY], kWideRate);
        const double hz = 440 * std::pow(2.0, (pitch_ + (k_[TUNING] - .5) * 24 - 69) / 12);
        step_ = hz / kFast;
        const double oct = 3.1 * k_[CUTOFF] + main_ * (0.35 + 3.4 * k_[ENVMOD]) - 0.9 * k_[ENVMOD] + 3.0 * sweep_;
        const double f = std::min(9500.0, 230 * std::pow(2.0, oct));
        w_ = kTurn * f / (1.41377 * kFast);
        res_ = 16.6 * (1 - std::exp(-2.6 * k_[RESONANCE])) / (1 - std::exp(-2.6));
    }
    main_ *= gain_;

    double sum = 0;
    for (int n = 0; n < kOver; ++n) {
        ph_ += step_;
        if (ph_ >= 1) ph_ -= 1;
        double osc;
        if (square_) {
            const double half = ph_ + 0.54 >= 1 ? ph_ - 0.46 : ph_ + 0.54;   // the square is not quite even
            osc = (ph_ < 0.46 ? 0.9 : -0.9) + 0.9 * (corner(ph_, step_) - corner(half, step_));
        } else osc = 1 - 2 * ph_ + corner(ph_, step_);
        inLow_ += (osc - inLow_) * (kTurn * 30 / kFast);             // coupling capacitors
        back_ += (v_[3] - back_) * (kTurn * 150 / kFast);
        in_ = bend(0.42 * (osc - inLow_) - res_ * (v_[3] - back_));
        // Four capacitors, a pair of diodes between each and the next: they lean on each other, which is the 303's slope.
        const double a = bend(1.2 * (v_[0] - v_[1])) / 1.2, b = bend(1.2 * (v_[1] - v_[2])) / 1.2,
                     c = bend(1.2 * (v_[2] - v_[3])) / 1.2, d = bend(1.2 * v_[3]) / 1.2;
        v_[0] += w_ * 2 * (in_ - a);
        v_[1] += w_ * (a - b);
        v_[2] += w_ * (b - c);
        v_[3] += w_ * (c - d);
        sum += v_[3];
    }
    double s = sum / kOver * (1 + 0.16 * res_);
    s *= open_ * loud_ * (0.62 + 0.75 * soft_);
    // What leaves: a high-pass, the drive, the echo.
    out_ += (s - out_) * (kTurn * 28 / kWideRate);
    s -= out_;
    const double push = 1 + 14 * k_[DRIVE] * k_[DRIVE];
    s = bend(s * push) / std::pow(push, 0.62);
    double r = 0;
    echo_ += (echoTo_ - echo_) * 0.0003;
    const double level = k_[ECHO];
    {
        double from = (double)at_ - echo_;
        while (from < 0) from += (double)line_.size();
        const size_t i = (size_t)from % line_.size(), j = (i + 1) % line_.size();
        r = line_[i] + (line_[j] - line_[i]) * (from - std::floor(from));
        dark_ += (r - dark_) * 0.25;
        line_[at_] = (float)(s + dark_ * 0.72 * level + 1e-20);
        at_ = (at_ + 1) % line_.size();
    }
    s = (s + dark_ * 0.6 * level) * k_[VOLUME] * k_[VOLUME] * 2.6;
    bus.acid += s;
    return s;
}

}  // namespace tb303
