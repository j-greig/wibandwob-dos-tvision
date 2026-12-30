// The machine's mixer: one stream of samples that every sound joins at a sample time.
// Synth notes keep their voices across calls (one PC speaker voice, nine FM channels,
// given out when a note starts), drum samples are mixed in at the sample their step is
// due. render() advances the mixer's clock; the same schedule renders the same samples
// in any block size, so the offline render (synth.cpp) and the live stream (stream.cpp)
// are one code path. No Turbo Vision and no audio device here.
#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

#include "live.h"
#include "synth.h"

namespace sound {

using Pcm = std::shared_ptr<const std::vector<int16_t>>;

// How a recorded sound joins the mix. `wide` is the same sound at twice kRate, for renderWide(): hats and cymbals live
// above what kRate can carry. A new sound cuts what still rings in its own `group` and in `cuts` (0: none), as a drum
// machine's closed hat cuts the open one.
struct Join {
    Pcm wide;
    int group = 0;
    int cuts = 0;
};

class Mixer {
public:
    // ringSamples > 0 keeps the last ringSamples of output for capture().
    explicit Mixer(size_t ringSamples = 0);

    // A synth note at sample `at` (its atMs is ignored). A time already rendered starts
    // at the next sample and counts as late.
    // Returns an id for release().
    uint64_t schedule(const Note& n, int64_t at);
    // Ends a held note at sample `at` (a key let go): its gate closes there and its release
    // follows. For a note scheduled with a long durMs, as MIDI input plays them.
    void release(uint64_t id, int64_t at);
    // Takes these notes out: one that waits is not played, one that sounds is let go now.
    void drop(const std::vector<uint64_t>& ids);
    // A recorded sound (a drum hit, 22050 Hz mono) at sample `at`, scaled by gain.
    void scheduleSample(Pcm pcm, double gain, int64_t at, Join join = {});
    // Takes a recorded sound out, waiting or sounding.
    void dropSample(const Pcm& pcm);
    // An instrument that is worked out as it sounds joins the mix, or leaves it.
    void addLive(std::shared_ptr<Live> v);
    void dropLive(const std::shared_ptr<Live>& v);
    // Renders the next n samples and advances the clock by n.
    void render(int16_t* out, size_t n) { run(out, nullptr, n); }
    // The same n samples of the clock as 2n samples at 2 x kRate; `narrow`, when given, gets them at kRate too.
    void renderWide(int16_t* wide, size_t n, int16_t* narrow = nullptr) { run(narrow, wide, n); }
    int64_t clock() const { return clock_.load(); }

    struct Stats {
        long notes = 0, hits = 0, late = 0;
        int fmBusy = 0, samples = 0;
        bool speaker = false;
        int64_t clock = 0;
    };
    Stats stats() const;
    // Pitch bend in semitones for every synth voice sounding (FM and speaker), from MIDI.
    void setBend(double semitones) { bend_.store(semitones); }
    double bend() const { return bend_.load(); }
    // The operator's mute (resident_life.cpp's panel): renders silence and keeps the clock running.
    void setMuted(bool m) { muted_.store(m); }
    bool muted() const { return muted_.load(); }
    // Rain on the desk (desk_weather.cpp), 0 to 1: a soft hiss and separate drops, gliding to what is asked.
    void setRain(double level) { rainTo_.store(level); }
    double rain() const { return rainTo_.load(); }
    // The whole mix as through a wall, 0 (off: the samples are not touched) to 1, gliding over glideMs.
    void setMuffle(double amount, double glideMs);
    double muffle() const;
    // The last n samples rendered (fewer when the ring holds fewer), and the clock at their end.
    std::vector<int16_t> capture(size_t n, int64_t& endSample) const;

private:
    struct Pending {
        int64_t at;
        uint64_t seq;
        bool isNote;
        Note note;
        Pcm pcm;
        double gain;
        Join join;
    };
    // Phases accumulate sample by sample, so a pitch bend glides without a jump.
    struct Speaker { bool on = false; int64_t a = 0, b = 0; double hz = 0, ph = 0; uint64_t id = 0; };
    struct Channel { bool on = false; Note n; int64_t a = 0, end = 0; double prev = 0, f = 0, vel = 0, phC = 0, phM = 0; uint64_t id = 0; };
    struct Playing { Pcm pcm; double gain; int64_t a; Join join; double left = 1, fade = 0; };   // fade: taken off `left` each sample, once cut

    // The rain's own noise and drops.
    struct Rain {
        struct Drop { double amp = 0, ph = 0, hz = 0, fade = 0; };
        double level = 0, low = 0, lower = 0;
        uint32_t rng = 0x2545f491u;
        Drop drops[6];
        double chance() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng / 4294967296.0; }
        double next(double to);
    };
    struct Wall { double now = 0, to = 0, step = 0, a = 0, b = 0; double through(double mix, double rate = kRate); };

    void run(int16_t* out, int16_t* wide, size_t n);
    uint64_t insert(Pending p);
    void activate(const Pending& p, int64_t s);

    std::atomic<bool> muted_{false};
    mutable std::mutex mu_;
    std::deque<Pending> pending_;
    uint64_t seq_ = 1;   // ids start at 1: 0 means "no note"
    Speaker spk_;
    Channel ch_[kFmChannels];
    std::vector<Playing> smp_;
    std::vector<std::shared_ptr<Live>> live_;
    std::atomic<int64_t> clock_{0};
    std::atomic<double> bend_{0.0};
    std::atomic<double> rainTo_{0.0};
    Rain rain_;
    Wall wall_, wideWall_;
    double past_[8] = {};     // what is not drums, for the halfway samples of renderWide
    long notes_ = 0, hits_ = 0, late_ = 0;
    std::vector<int16_t> ring_;
    size_t ringPos_ = 0, ringFill_ = 0;
};

int64_t msToSample(double ms);
double sampleToMs(int64_t s);

}  // namespace sound
