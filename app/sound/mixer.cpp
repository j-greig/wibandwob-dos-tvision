#include "mixer.h"

#include <algorithm>
#include <cmath>

namespace sound {

static const double kPi = 3.14159265358979323846;

int64_t msToSample(double ms) { return (int64_t)std::floor(ms * kRate / 1000.0 + 0.5); }
double sampleToMs(int64_t s) { return (double)s * 1000.0 / kRate; }

Mixer::Mixer(size_t ringSamples) : ring_(ringSamples, 0) {}

uint64_t Mixer::insert(Pending p) {
    std::lock_guard<std::mutex> lk(mu_);
    const int64_t now = clock_.load();
    if (p.at < now) { p.at = now; ++late_; }
    p.seq = seq_++;
    // Sorted by time, then by arrival: notes at one time keep the caller's order.
    auto it = std::upper_bound(pending_.begin(), pending_.end(), p, [](const Pending& a, const Pending& b) {
        return a.at < b.at || (a.at == b.at && a.seq < b.seq);
    });
    const uint64_t id = p.seq;
    pending_.insert(it, std::move(p));
    if (pending_.size() > 8192) pending_.pop_back();   // runaway: drop the latest
    return id;
}

uint64_t Mixer::schedule(const Note& n, int64_t at) {
    Pending p{at, 0, true, n, nullptr, 0, {}};
    return insert(std::move(p));
}

void Mixer::release(uint64_t id, int64_t at) {
    std::lock_guard<std::mutex> lk(mu_);
    at = std::max(at, clock_.load());
    for (auto& p : pending_)
        if (p.isNote && p.seq == id) { p.note.durMs = std::max(1.0, sampleToMs(at - p.at)); return; }
    if (spk_.on && spk_.id == id) { spk_.b = std::min(spk_.b, at); return; }
    for (auto& ch : ch_)
        if (ch.on && ch.id == id) {
            const double gate = std::max(0.0, sampleToMs(at - ch.a));
            if (gate < ch.n.durMs) {
                ch.n.durMs = gate;
                ch.end = at + msToSample(ch.n.patch.releaseMs);
            }
            return;
        }
}

void Mixer::drop(const std::vector<uint64_t>& ids) {
    {
        std::lock_guard<std::mutex> lk(mu_);
        pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [&](const Pending& p) { return p.isNote && std::count(ids.begin(), ids.end(), p.seq); }), pending_.end());
    }
    for (uint64_t id : ids) release(id, 0);
}

void Mixer::scheduleSample(Pcm pcm, double gain, int64_t at, Join join) {
    if (!pcm || pcm->empty()) return;
    Pending p{at, 0, false, Note(), std::move(pcm), gain, std::move(join)};
    insert(std::move(p));
}

void Mixer::dropSample(const Pcm& pcm) {
    std::lock_guard<std::mutex> lk(mu_);
    pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [&](const Pending& p) { return p.pcm && p.pcm == pcm; }), pending_.end());
    smp_.erase(std::remove_if(smp_.begin(), smp_.end(), [&](const Playing& p) { return p.pcm == pcm; }), smp_.end());
}

void Mixer::addLive(std::shared_ptr<Live> v) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = std::upper_bound(live_.begin(), live_.end(), v, [](const auto& a, const auto& b) { return a->order() < b->order(); });
    live_.insert(it, std::move(v));
}

void Mixer::dropLive(const std::shared_ptr<Live>& v) {
    std::lock_guard<std::mutex> lk(mu_);
    live_.erase(std::remove(live_.begin(), live_.end(), v), live_.end());
}

void Mixer::activate(const Pending& p, int64_t s) {
    if (!p.isNote) {
        ++hits_;
        if (smp_.size() >= 64) smp_.erase(smp_.begin());   // too many ringing: drop the oldest
        for (auto& q : smp_)
            if (q.fade == 0 && q.join.group && (q.join.group == p.join.group || q.join.group == p.join.cuts)) q.fade = 1.0 / (0.004 * kRate);
        smp_.push_back({p.pcm, p.gain, s, p.join});
        return;
    }
    ++notes_;
    const Note& n = p.note;
    if (n.voice == Voice::PcSpeaker) {
        // One speaker: this note replaces the one sounding.
        spk_.on = true;
        spk_.a = s;
        spk_.b = s + msToSample(n.durMs);
        spk_.hz = speakerHz(n.midi);
        spk_.ph = 0;
        spk_.id = p.seq;
        return;
    }
    int c = -1;
    for (int i = 0; i < kFmChannels; ++i) if (!ch_[i].on || ch_[i].end <= s) { c = i; break; }
    if (c < 0) {   // nine sounding: take the channel that started first
        c = 0;
        for (int i = 1; i < kFmChannels; ++i) if (ch_[i].a < ch_[c].a) c = i;
    }
    Channel& ch = ch_[c];
    ch.on = true;
    ch.n = n;
    ch.a = s;
    ch.end = s + msToSample(soundingMs(n));
    ch.prev = 0;
    ch.f = noteHz(n.midi);
    ch.vel = std::max(1, std::min(127, n.vel)) / 127.0;
    ch.phC = ch.phM = 0;
    ch.id = p.seq;
}

double Mixer::Rain::next(double to) {
    if (to <= 0 && level < 1e-3) {                       // it is over: nothing is added, and the next rain begins the same way
        if (level > 0) *this = Rain();
        return 0;
    }
    level += (to - level) / (0.12 * kRate);
    // The hiss: noise with its top and its bottom taken off. Hard rain is a little brighter.
    const double white = chance() * 2 - 1;
    low += (white - low) * (0.35 + 0.25 * level);
    lower += (low - lower) * 0.06;
    double out = (low - lower) * 0.16 * level;
    // Drops near by, each a short falling blip.
    if (chance() < level * 45.0 / kRate)
        for (auto& d : drops) if (d.amp < 1e-3) {
            d = {0.02 + 0.05 * chance() * chance(), 0, 700 + 2200 * chance(), std::exp(-1.0 / ((0.004 + 0.012 * chance()) * kRate))};
            break;
        }
    for (auto& d : drops) {
        if (d.amp < 1e-3) continue;
        out += std::sin(2 * kPi * d.ph) * d.amp;
        d.ph = std::fmod(d.ph + d.hz / kRate, 1.0);
        d.hz *= 0.9998;
        d.amp *= d.fade;
    }
    return out;
}

double Mixer::Wall::through(double mix, double rate) {
    if (now == 0 && to == 0) { a = b = mix; return mix; }
    if (now != to) {
        now += step * kRate / rate;
        if ((step > 0) == (now >= to)) now = to;
    }
    // A wall lets the low through: 8 kHz down to 260 Hz, twice over, and less of it.
    const double k = 1 - std::exp(-2 * kPi * 8000.0 * std::pow(260.0 / 8000.0, now) / rate);
    a += (mix - a) * k;
    b += (a - b) * k;
    const double wet = std::min(1.0, now * 5);           // so that it leaves and comes back without a click
    return mix * (1 - wet) + b * wet * (1 - 0.4 * now);
}

void Mixer::setMuffle(double amount, double glideMs) {
    std::lock_guard<std::mutex> lk(mu_);
    for (Wall* w : {&wall_, &wideWall_}) {
        w->to = std::max(0.0, std::min(1.0, amount));
        w->step = (w->to - w->now) / (double)std::max<int64_t>(1, msToSample(std::max(10.0, glideMs)));
    }
}

double Mixer::muffle() const {
    std::lock_guard<std::mutex> lk(mu_);
    return wall_.now;
}

// Drums on top of each other lean on the output as they do on the machine's own, and do not break against it.
static double lean(double v) {
    const double a = std::fabs(v);
    return a <= 0.6 ? v : std::copysign(0.6 + 0.4 * std::tanh((a - 0.6) / 0.4), v);
}

static int16_t toPcm(double v) { return (int16_t)std::lrint(std::max(-1.0, std::min(1.0, v)) * 32767.0); }

void Mixer::run(int16_t* out, int16_t* wide, size_t n) {
    std::lock_guard<std::mutex> lk(mu_);
    const int64_t base = clock_.load();
    const double bendMul = std::pow(2.0, bend_.load() / 12.0), rainTo = rainTo_.load();
    for (size_t i = 0; i < n; ++i) {
        const int64_t s = base + (int64_t)i;
        while (!pending_.empty() && pending_.front().at <= s) {
            activate(pending_.front(), s);
            pending_.pop_front();
        }
        double mix = 0;
        if (spk_.on) {
            if (s >= spk_.b) spk_.on = false;
            else {
                const double amp = speakerPatch().level * 0.5;
                mix += spk_.ph < 0.5 ? amp : -amp;
                spk_.ph = std::fmod(spk_.ph + spk_.hz * bendMul / kRate, 1.0);
            }
        }
        for (auto& ch : ch_) {
            if (!ch.on) continue;
            if (s >= ch.end) { ch.on = false; continue; }
            const Patch& p = ch.n.patch;
            const double t = (double)(s - ch.a) / kRate;
            const double env = envelope(p, t * 1000.0, ch.n.durMs);
            const double mod = std::sin(2 * kPi * ch.phM + p.feedback * ch.prev) * p.index * (0.4 + 0.6 * env);
            ch.prev = mod;
            mix += std::sin(2 * kPi * ch.phC + mod) * env * ch.vel * p.level * 0.35;
            ch.phM = std::fmod(ch.phM + ch.f * bendMul * p.modRatio / kRate, 1.0);
            ch.phC = std::fmod(ch.phC + ch.f * bendMul * p.carRatio / kRate, 1.0);
        }
        double drums = 0, hi[2] = {0, 0};
        for (size_t k = 0; k < smp_.size();) {
            Playing& q = smp_[k];
            const int64_t idx = s - q.a;
            if (idx >= (int64_t)q.pcm->size() || q.left <= 0) { smp_.erase(smp_.begin() + (long)k); continue; }
            const double g = q.gain * q.left, v = (*q.pcm)[(size_t)idx] / 32768.0 * g;
            if (q.join.group) drums += v; else mix += v;
            if (wide && q.join.wide)
                for (size_t h = 0; h < 2; ++h) {
                    const size_t at = (size_t)idx * 2 + h;
                    if (at < q.join.wide->size()) hi[h] += (*q.join.wide)[at] / 32768.0 * g;
                }
            q.left -= q.fade;
            ++k;
        }
        mix += rain_.next(rainTo);
        double live[2] = {0, 0};
        if (!live_.empty())
            for (int h = 0; h < 2; ++h) {
                Bus bus;
                bus.drums = wide ? hi[h] : drums;
                for (auto& v : live_) live[h] += v->tick(s, h, bus);
            }
        if (wide) {
            // The rest is made at kRate. The sample halfway between two comes from the eight around it.
            for (int h = 0; h < 7; ++h) past_[h] = past_[h + 1];
            past_[7] = mix;
            const double* p = past_;
            const double half = 0.6143 * (p[3] + p[4]) - 0.1549 * (p[2] + p[5]) + 0.0526 * (p[1] + p[6]) - 0.0120 * (p[0] + p[7]);
            const double two[2] = {p[3], half};
            for (int h = 0; h < 2; ++h) {
                const int16_t v = toPcm(wideWall_.through(std::max(-1.0, std::min(1.0, two[h] + lean(hi[h] + live[h]))), 2.0 * kRate));
                wide[i * 2 + (size_t)h] = muted_.load() ? 0 : v;
            }
        }
        mix += lean(drums + (live[0] + live[1]) / 2);
        if (mix > 1.0) mix = 1.0;
        if (mix < -1.0) mix = -1.0;
        mix = wall_.through(mix);
        const int16_t v = toPcm(mix);
        if (out) out[i] = muted_.load() ? 0 : v;
        if (!ring_.empty()) {
            ring_[ringPos_] = v;
            ringPos_ = (ringPos_ + 1) % ring_.size();
            ringFill_ = std::min(ring_.size(), ringFill_ + 1);
        }
    }
    clock_.store(base + (int64_t)n);
}

Mixer::Stats Mixer::stats() const {
    std::lock_guard<std::mutex> lk(mu_);
    Stats st;
    st.notes = notes_;
    st.hits = hits_;
    st.late = late_;
    st.clock = clock_.load();
    for (const auto& c : ch_) if (c.on && c.end > st.clock) ++st.fmBusy;
    st.speaker = spk_.on && spk_.b > st.clock;
    st.samples = (int)smp_.size();
    return st;
}

std::vector<int16_t> Mixer::capture(size_t n, int64_t& endSample) const {
    std::lock_guard<std::mutex> lk(mu_);
    endSample = clock_.load();
    n = std::min(n, ringFill_);
    std::vector<int16_t> out(n);
    for (size_t i = 0; i < n; ++i) out[i] = ring_[(ringPos_ + ring_.size() - n + i) % ring_.size()];
    return out;
}

}  // namespace sound
