// A tune with no window (tune.h).
#include "sound_host.h"
#include "tune.h"

#include "ears.h"
#include "stream.h"
#include "tracker.h"

#include <algorithm>
#include <cmath>

namespace sound {

namespace {

struct Tune {
    Song song;
    std::string who;
    double loudness = 1.0;
    size_t pos = 0;      // in the order
    int row = 0;
    double nextAt = 0;   // when the row sounds, on the clock
    bool on = false;
} g_tune;

void soundRow(const Tune& t, int pat, double rowLen) {
    for (const RowSound& r : rowSounds(t.song, pat, t.row, rowLen)) {
        if (r.drum || r.sing) continue;
        Note n = r.note;
        n.vel = std::max(1, std::min(127, (int)std::lround(n.vel * t.loudness)));
        n.atMs = r.atMs;
        sendToSpeakers({n}, t.nextAt);
        Heard h;
        h.source = "synth";
        h.who = t.who;
        h.voice = voiceId(n.voice);
        h.patch = n.voice == Voice::Fm ? n.patch.name : "square";
        h.midi = n.midi;
        h.startMs = t.nextAt + leadMs() + r.atMs;
        h.durMs = n.durMs;
        h.endMs = h.startMs + soundingMs(n);
        h.level = n.voice == Voice::Fm ? (n.vel / 127.0) * n.patch.level : speakerPatch().level;
        h.hasEnvelope = n.voice == Voice::Fm;
        h.envPatch = n.patch;
        ears().hear(h);
    }
}

}  // namespace

bool playTune(const std::string& name, const std::string& who, double loudness) {
    if (g_tune.on) return false;
    std::string text, err;
    Tune t;
    if (!trackText(name, text) || !parseSong(text, t.song, err)) return false;
    t.who = who;
    t.loudness = std::max(0.0, std::min(1.0, loudness));
    t.nextAt = clockMs();
    t.on = true;
    g_tune = t;
    return true;
}

bool tunePlaying() { return g_tune.on; }

void tuneTick() {
    Tune& t = g_tune;
    const double now = clockMs();
    if (t.on && std::fabs(now - t.nextAt) > 5000) t.on = false;   // the clock jumped (the stream stopped): let it go
    while (t.on && t.nextAt <= now + 0.5) {
        const int pat = t.song.order[t.pos];
        if (t.row >= t.song.rows(pat)) {
            t.row = 0;
            if (++t.pos >= t.song.order.size()) t.on = false;
            continue;
        }
        const double len = rowMs(t.song);
        soundRow(t, pat, len);
        ++t.row;
        t.nextAt += len;
    }
}

}  // namespace sound
