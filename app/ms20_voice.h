// The MS-20's voice: two oscillators, a high-pass and a low-pass that both scream when their peak is up (a Sallen-Key pair
// with diodes across the feedback, twelve decibels low, six high), two envelopes, the modulation generator, sample and hold,
// and the signal processor, which hears whatever is plugged into it and gives its pitch, its loudness and a trigger.
// Every source and every place it can go is a socket.
#pragma once

#include <atomic>
#include <vector>

#include "sound/live.h"

namespace ms20 {

enum Knob {
    PW1, PITCH2, GLIDE, TUNE, LEVEL1, LEVEL2, HCUT, HPEAK, HMG, HEG, LCUT, LPEAK, LMG, LEG, PMG, PEG, MGSHAPE, MGRATE,
    DELAY1, ATTACK1, RELEASE1, HOLD2, ATTACK2, DECAY2, SUSTAIN2, RELEASE2, INLEVEL, INLOW, INHIGH, INCV, INTHRESH, VOLUME, kKnobs
};
enum Switch { WAVE1, OCT1, WAVE2, OCT2, INPUT, kSwitches };       // INPUT: 0 what is sent to it only, 1 the drums, 2 the TB-303
enum Out { KEYCV, KEYTRIG, EG1, EG2, MGWAVE, MGPULSE, NOISE, HELD, INPITCH, INENV, INTRIG, INSOUND, kOuts };
enum In { VCOCV, PITCH, VCO2CV, WIDTH, HPF, LPF, VCA, AUDIO, TRIG, SHIN, SHCLOCK, kIns };

class Voice : public sound::Live {
public:
    enum { kNote, kOff, kKnob, kSwitch, kPlug, kHear, kDeaf };
    Voice();
    void note(int64_t at, double midi, bool accent, bool slide) { send({at, kNote, (accent ? 1 : 0) | (slide ? 2 : 0), midi, 0, nullptr}); }
    void off(int64_t at) { send({at, kOff, 0, 0, 0, nullptr}); }
    void knob(int64_t at, int k, double v) { send({at, kKnob, k, v, 0, nullptr}); }
    void turn(int64_t at, int which, int to) { send({at, kSwitch, which, (double)to, 0, nullptr}); }
    void plug(int64_t at, int in, int out) { send({at, kPlug, in, (double)out, 0, nullptr}); }       // out -1: nothing in it
    // A sound into the signal processor, heard only through what is patched from it. b: go round and round.
    void hear(int64_t at, std::shared_ptr<const std::vector<int16_t>> pcm, bool round, double gain) { send({at, kHear, round ? 1 : 0, gain, 0, std::move(pcm)}); }
    void deaf(int64_t at) { send({at, kDeaf, 0, 0, 0, nullptr}); }
    int order() const override { return 1; }                        // after the TB-303, which it can listen to
    // For the panel: the input's level and trigger, the pitch it hears (MIDI, 0 for none), the sound that leaves.
    std::atomic<float> seenLevel{0}, seenPitch{0}, seenOut{0};
    std::atomic<bool> seenTrig{false};

protected:
    void take(const Event& e) override;
    double next(sound::Bus& bus) override;

private:
    struct Filter { double a = 0, b = 0, last = 0; };
    double through(Filter& f, double x, double g, double peak, bool high);
    double k_[kKnobs], to_[kKnobs];
    int sw_[kSwitches] = {1, 1, 0, 1, 0};
    int from_[kIns];
    double out_[kOuts] = {};
    double pitch_ = 48, target_ = 48, hard_ = 0, ph1_ = 0, ph2_ = 0, mg_ = 0, kick_ = 1;
    bool gate_ = false, was_ = false, clockWas_ = false, accent_ = false, slid_ = false;
    double e1_ = 0, e1wait_ = 0, e2_ = 0, e2hold_ = 0;
    int e1stage_ = 0, e2stage_ = 0;
    Filter hp_, lp_;
    double f1_ = 0, f2_ = 0, f3_ = 0, f4_ = 0, env_ = 0, cv_ = 0, dc_ = 0;      // the signal processor
    bool up_ = false, trig_ = false;
    double since_ = 0, period_ = 0;
    std::shared_ptr<const std::vector<int16_t>> pcm_;
    double pcmGain_ = 1;
    bool round_ = false;
    size_t pcmAt_ = 0;
    int pcmHalf_ = 0;
    uint32_t rnd_ = 2463534242u;
    double show_ = 0;
    int control_ = 0;
};

// Scramble, made from nothing: a purr that breathes, a short mrrp, a meow. seed varies them.
std::shared_ptr<const std::vector<int16_t>> cat(const char* what, unsigned seed);

}  // namespace ms20
