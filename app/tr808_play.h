// The TR-808's sounds on the machine's one stream: renders a hit as its knobs stand (tr808_voice.cpp), keeps what it
// has made, and plays it at its sample. The drum machine, the tracker's drum channel and `tr808 action=hit` all play here.
#pragma once

#include <string>

namespace tr808 {

// How a drum is set. a and b are its panel knobs, 0 to 100 (tr808_voice.h). tune and length are not on the panel: they
// bend the pitch by up to a fourth and make the sound shorter or longer; 50 leaves it as the machine has it.
struct Knobs {
    int a = 50, b = 50;
    int tune = 50, length = 50;
};

// Which drum an id names ("bd" ... "hc"), or -1. The order is that of tr808::Voice and tr808::Sound.
int soundOf(const std::string& id);

// One hit at clock time atMs. gain 1 is a drum at its full, unaccented level; accent, 0 to 1, how hard an accent it is.
// machine: a drum cuts its own last hit, and a closed hat the open one, on the same machine only.
void playDrum(int sound, const Knobs& k, double gain, double accent, double atMs, int machine = 0);
// Make the sound ready, so that the hit does not wait for it.
void warmDrum(int sound, const Knobs& k, double accent);
// How long the drum is heard, as the ears count it.
double drumMs(int sound, const Knobs& k);

}  // namespace tr808
