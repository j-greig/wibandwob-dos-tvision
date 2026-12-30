#include "tr808_play.h"

#include "sound/ears.h"
#include "sound/stream.h"
#include "sound/synth.h"
#include "tr808_audio.h"
#include "tr808_voice.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <tuple>
#include <vector>

namespace tr808 {

static const char* const kIds[S_COUNT] = {"bd", "sd", "lt", "mt", "ht", "rs", "cb", "cp", "ma", "cl", "cy", "oh", "ch", "lc", "mc", "hc"};
// How loud each drum's peak is with its knobs in the middle: the balance of the machine with every LEVEL alike.
static const double kPeak[S_COUNT] = {1, .8, .8, .75, .7, .5, .42, .62, .3, .42, .4, .4, .34, .6, .55, .5};
static const int kTakes = 4;      // the noise and the square waves never stop, so a drum has a few takes, played in turn

int soundOf(const std::string& id) {
    for (int s = 0; s < S_COUNT; ++s) if (id == kIds[s]) return s;
    return -1;
}

namespace {

struct Take { sound::Pcm narrow, wide; };
using Key = std::tuple<int, int, int, int, int, int, int>;

std::map<Key, Take>& takes() { static std::map<Key, Take> t; return t; }
int g_turn[S_COUNT] = {};

bool sameEachTime(int s) { return s == S_BD || s == S_RS || s == S_CL || s == S_LC || s == S_MC || s == S_HC; }

double peakOf(const std::vector<float>& v) {
    double p = 1e-6;
    for (float x : v) p = std::max(p, (double)std::fabs(x));
    return p;
}

double middlePeak(int s) {
    static double p[S_COUNT] = {};
    if (p[s] == 0) p[s] = peakOf(renderSound(s, 0.5, 0.5, 0, 1));
    return p[s];
}

int16_t pcm(double v) { return (int16_t)std::lrint(std::max(-1.0, std::min(1.0, v)) * 32767.0); }

Take make(int s, const Knobs& k, double accent, int turn) {
    std::vector<float> v = renderSound(s, k.a / 100.0, k.b / 100.0, accent, (uint32_t)turn + 1);
    if (k.tune != 50) {
        const double by = std::pow(2.0, (k.tune - 50) / 50.0 * 5.0 / 12.0);
        std::vector<float> o((size_t)(v.size() / by));
        for (size_t i = 0; i < o.size(); ++i) {
            const double x = i * by;
            const size_t j = (size_t)x;
            const float a = v[std::min(j, v.size() - 1)], b = v[std::min(j + 1, v.size() - 1)];
            o[i] = (float)(a + (b - a) * (x - j));
        }
        v.swap(o);
    }
    if (k.length != 50) {
        const double rate = k.length < 50 ? (k.length - 50) / 50.0 * 30.0 : (k.length - 50) / 50.0 * 5.0;
        const double most = 40.0;
        for (size_t i = 0; i < v.size(); ++i) v[i] *= (float)std::min(most, std::exp(rate * i / kVoiceRate));
        const size_t n = std::min(v.size(), (size_t)(kVoiceRate / 50));
        for (size_t i = 0; i < n; ++i) v[v.size() - 1 - i] *= (float)i / (float)n;
    }
    // Half of full scale is the drum's own peak: knobs turned up and accents have room above it.
    const double g = 0.5 / middlePeak(s);
    auto wide = std::make_shared<std::vector<int16_t>>(v.size() + (v.size() & 1));
    for (size_t i = 0; i < v.size(); ++i) (*wide)[i] = pcm(v[i] * g);
    // The same at half the rate, for what is kept and read at sound::kRate.
    static const double kHalf[8] = {0.6143 / 2, -0.1549 / 2, 0.0526 / 2, -0.0120 / 2};
    auto narrow = std::make_shared<std::vector<int16_t>>(wide->size() / 2);
    auto at = [&](long i) { return i < 0 || i >= (long)v.size() ? 0.0 : v[(size_t)i] * g; };
    for (size_t i = 0; i < narrow->size(); ++i) {
        const long c = (long)i * 2;
        double y = at(c) * 0.5;
        for (int h = 0; h < 4; ++h) y += kHalf[h] * (at(c - 2 * h - 1) + at(c + 2 * h + 1));
        (*narrow)[i] = pcm(y);
    }
    return {narrow, wide};
}

const Take& take(int s, const Knobs& k, double accent, int turn) {
    auto& t = takes();
    const Key key{s, k.a, k.b, k.tune, k.length, (int)std::lround(accent * 10), sameEachTime(s) ? 0 : turn};
    auto it = t.find(key);
    if (it != t.end()) return it->second;
    if (t.size() >= 240) t.clear();      // a knob turned for a long time: what is ringing keeps its own copy
    return t[key] = make(s, k, std::lround(accent * 10) / 10.0, sameEachTime(s) ? 0 : turn);
}

Knobs tidy(Knobs k) {
    for (int* v : {&k.a, &k.b, &k.tune, &k.length}) *v = std::max(0, std::min(100, *v));
    return k;
}

}  // namespace

void warmDrum(int s, const Knobs& k, double accent) {
    if (s >= 0 && s < S_COUNT) take(s, tidy(k), accent, g_turn[s]);
}

void playDrum(int s, const Knobs& knobs, double gain, double accent, double atMs, int machine) {
    if (s < 0 || s >= S_COUNT || gain <= 0 || !audioEnabled()) return;
    const Take t = take(s, tidy(knobs), accent, g_turn[s]);
    g_turn[s] = (g_turn[s] + 1) % kTakes;
    const double g = gain * kPeak[s] * 2;
    if (sound::streamRunning()) {
        const int first = 1 + machine * S_COUNT;
        sound::Join j{t.wide, first + s, s == S_CH ? first + S_OH : 0};
        sound::mixer().scheduleSample(t.narrow, g, sound::sampleForClock(atMs), j);
        return;
    }
    if (!playerAvailable()) return;      // no stream (WWDOS_SOUND_OUT=off): one afplay a hit, from a file of its own
    const char* dir = std::getenv("TMPDIR");
    char name[64];
    std::snprintf(name, sizeof(name), "/wwdos-808-%s-%016llx.wav", kIds[s], (unsigned long long)sound::fnv1a(*t.narrow));
    const std::string path = std::string(dir && *dir ? dir : "/tmp") + name;
    if (FILE* f = std::fopen(path.c_str(), "rb")) std::fclose(f);
    else if (!sound::writeWav(path, *t.narrow)) return;
    playFile(path, g);
}

double drumMs(int s, const Knobs& k) {
    if (s < 0 || s >= S_COUNT) return 200;
    // The bass drum's and the cymbal's decay go from a knock to a boom; the open hat's is cut at a time the knob sets.
    const double d = (s == S_OH ? k.a : k.b) / 100.0;
    if (s == S_BD) return 90 * std::pow(18.0, d);
    if (s == S_CY) return 500 * std::pow(5.0, d);
    if (s == S_OH) return 90 + 520 * d;
    return sound::drumRingMs(kIds[s]);
}

}  // namespace tr808
