// The TR-808's sounds, made from the way its circuits work: rung resonators for the drums, six free-running
// square waves for the metal, shaped noise for the snare, clap and maracas. Every knob on the panel is heard.
// The numbers in kFit were fitted to recordings of a real machine at known knob positions
// (tools/tr808_fit.py; the recordings are not in this repository). No Turbo Vision and no audio device here.
#pragma once

#include <cstdint>
#include <vector>

namespace tr808 {

enum Sound { S_BD, S_SD, S_LT, S_MT, S_HT, S_RS, S_CB, S_CP, S_MA, S_CL, S_CY, S_OH, S_CH, S_LC, S_MC, S_HC, S_COUNT };

constexpr int kVoiceRate = 44100;
constexpr int kFitSize = 24;

// One hit, mono at kVoiceRate, peak near 1. a and b are the panel's two knobs from 0 to 1, in the panel's order:
// tone and decay (bass drum, cymbal), tone and snappy (snare), tuning (toms, congas), decay (open hat).
// accent, 0 to 1, is how much harder the trigger is than a plain one: more click, not only more level.
// seed moves the noise and the phase of the square waves, which never stop on the machine: no two hits are the same.
std::vector<float> renderSound(int sound, double a, double b, double accent, uint32_t seed);

extern double kFit[S_COUNT][kFitSize];

}  // namespace tr808
