// Quiet sounds with no instrument window (soft.h).
#include "../desk_clock.h"
#include "sound_host.h"
#include "soft.h"

#include "ears.h"
#include "stream.h"

#include <algorithm>
#include <random>

namespace sound {

double chance() {
    static std::mt19937 rng{ww::dice()};
    return std::uniform_real_distribution<double>(0, 1)(rng);
}

bool softPatch(const std::string& name, Patch& out) {
    static const std::vector<Patch> soft = {
        //  name    mod   car  index  fb    atk   dec  sus   rel   level
        {"air",    1.41, 1.0, 5.0, 1.00, 1800,  900, 0.60, 2400, 0.50},   // near noise: wind
        {"drone",  0.50, 1.0, 0.5, 0.00, 2000,  800, 0.80, 2500, 0.70},
        {"hum",    1.00, 1.0, 0.3, 0.00,  140,  300, 0.70,  450, 0.70},
        {"drop",   2.00, 1.0, 1.1, 0.00,    1,   90, 0.00,  120, 0.80},
        {"croak",  0.12, 1.0, 5.0, 0.00,   10,  160, 0.50,   70, 0.70},   // the slow modulator makes it rattle
    };
    for (const auto& p : soft) if (p.name == name) { out = p; return true; }
    const int i = patchIndex(name);
    if (i < 0) return false;
    out = fmPatches()[(size_t)i];
    return true;
}

void SoftVoice::at(double ms, const Note& n, const std::string& who, const std::string& what) {
    waiting.push_back({ms, n, who, what});
}

void SoftVoice::tick(double now) {
    ringing.erase(std::remove_if(ringing.begin(), ringing.end(), [&](const Ringing& r) { return r.endMs < now; }), ringing.end());
    for (size_t i = 0; i < waiting.size();) {
        if (waiting[i].ms > now) { ++i; continue; }
        const Waiting w = waiting[i];
        waiting.erase(waiting.begin() + (long)i);
        if (now - w.ms > 2000) continue;              // the desk was stopped for a while: it is not said late
        // Only the stream can stop a note again; without one (WWDOS_SOUND_OUT=off) the ears alone have it.
        const uint64_t id = streamRunning() && synthAudioEnabled() ? mixer().schedule(w.note, sampleForClock(now)) : 0;
        Heard h;
        h.source = "synth";
        h.who = w.who;
        h.window = window;
        h.voice = voiceId(w.note.voice);
        h.patch = w.what;
        h.midi = w.note.midi;
        h.startMs = now + leadMs();
        h.durMs = w.note.durMs;
        h.endMs = h.startMs + soundingMs(w.note);
        h.level = w.note.vel / 127.0 * w.note.patch.level;
        h.hasEnvelope = true;
        h.envPatch = w.note.patch;
        h.held = true;                                // so that stop() can end it in the ears too
        ears().hear(h);
        ringing.push_back({id, h.midi, h.startMs + h.durMs});
    }
}

void SoftVoice::stop() {
    const double now = clockMs();
    for (const auto& r : ringing) {
        if (r.endMs < now) continue;
        if (r.id) mixer().release(r.id, sampleForClock(now));
        ears().release(window, r.midi, now + leadMs());
    }
    ringing.clear();
    waiting.clear();
}

}  // namespace sound
