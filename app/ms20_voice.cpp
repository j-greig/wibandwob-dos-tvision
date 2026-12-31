#include "ms20_voice.h"

#include <cmath>
#include <cstring>

namespace ms20 {

using sound::bend;
using sound::corner;
using sound::kWideRate;

namespace {
const int kOver = 4;
const double kFast = kWideRate * kOver, kTurn = 6.283185307179586;
double fall(double seconds) { return std::exp(-1.0 / (std::max(1e-4, seconds) * kWideRate)); }
double seconds(double v, double least, double most) { return least * std::pow(most / least, v); }      // a knob that sweeps times or rates evenly to the ear
}

Voice::Voice() {
    for (int i = 0; i < kKnobs; ++i) k_[i] = to_[i] = 0.5;
    for (int& f : from_) f = -1;
}

void Voice::take(const Event& e) {
    switch (e.kind) {
        case kNote:
            target_ = e.a;
            accent_ = e.i & 1;
            slid_ = (e.i & 2) != 0;
            if (!slid_ || !gate_) was_ = false;            // struck again: the envelopes begin
            gate_ = true;
            break;
        case kOff: gate_ = false; break;
        case kKnob: if (e.i >= 0 && e.i < kKnobs) to_[e.i] = std::max(0.0, std::min(1.0, e.a)); break;
        case kSwitch: if (e.i >= 0 && e.i < kSwitches) sw_[e.i] = (int)e.a; break;
        case kPlug: if (e.i >= 0 && e.i < kIns) from_[e.i] = (int)e.a; break;
        case kHear: pcm_ = e.pcm; pcmAt_ = 0; pcmHalf_ = 0; round_ = e.i != 0; pcmGain_ = e.a; break;
        case kDeaf: pcm_ = nullptr; break;
    }
}

// s2 + (2 - K) s + 1: at K = 2 it rings for ever, and the diodes hold the ringing where they conduct.
double Voice::through(Filter& f, double x, double g, double peak, bool high) {
    const double K = 2.28 * peak;
    const double back = 0.62 * bend(f.last / 0.62) * K;
    const double hp = (x + back - (2 + g) * f.a - f.b) / (1 + 2 * g + g * g);
    const double bp = f.a + g * hp;
    f.a = bp + g * hp;
    const double lp = f.b + g * bp;
    f.b = lp + g * bp;
    f.last = bp;
    return high ? hp + bp : lp;
}

double Voice::next(sound::Bus& bus) {
    auto plugged = [&](int in) { return from_[in] >= 0; };
    auto at = [&](int in) { return from_[in] >= 0 ? out_[from_[in]] : 0.0; };
    if (control_-- <= 0) {
        control_ = 7;
        for (int i = 0; i < kKnobs; ++i) k_[i] += (to_[i] - k_[i]) * 0.03;
    }

    // ── What is plugged into the signal processor ──
    double heard = sw_[INPUT] == 1 ? bus.drums : sw_[INPUT] == 2 ? bus.acid * 1.4 : 0;
    if (pcm_ && !pcm_->empty()) {
        const double a = (*pcm_)[pcmAt_] / 32768.0, b = (*pcm_)[std::min(pcm_->size() - 1, pcmAt_ + 1)] / 32768.0;
        heard += (pcmHalf_ ? (a + b) / 2 : a) * pcmGain_;
        if ((pcmHalf_ ^= 1) == 0 && ++pcmAt_ >= pcm_->size()) { pcmAt_ = 0; if (!round_) pcm_ = nullptr; }
    }
    heard = bend(heard * k_[INLEVEL] * k_[INLEVEL] * 9);
    const double low = kTurn * seconds(k_[INLOW], 20, 2500) / kWideRate, top = std::min(0.9, kTurn * seconds(k_[INHIGH], 80, 9000) / kWideRate);
    f1_ += (heard - f1_) * std::min(0.9, low);
    f2_ += (heard - f1_ - f2_) * std::min(0.9, low);
    f3_ += (heard - f1_ - f2_ - f3_) * top;
    f4_ += (f3_ - f4_) * top;
    out_[INSOUND] = f4_;
    const double size = std::fabs(f4_);
    env_ += (size - env_) * (size > env_ ? 0.02 : 0.00035);
    out_[INENV] = std::min(1.0, env_ * 1.8);
    const double level = 0.005 + 0.4 * k_[INTHRESH] * k_[INTHRESH];
    trig_ = trig_ ? env_ > level * 0.6 : env_ > level;
    out_[INTRIG] = trig_ ? 1 : 0;
    ++since_;
    const double edge = 0.25 * env_;                         // a crossing counts when it has been well below since the last
    if (up_ && f4_ < -edge) up_ = false;
    else if (!up_ && f4_ > edge) {
        up_ = true;
        if (trig_ && since_ > kWideRate / 2000 && since_ < kWideRate / 18) {
            period_ += (since_ - period_) * (std::fabs(since_ - period_) > period_ * 0.3 ? 0.35 : 0.5);
            cv_ = 69 + 12 * std::log2(kWideRate / std::max(8.0, period_) / 440.0);
        }
        since_ = 0;
    }
    out_[INPITCH] = (cv_ - 48) / 12;                         // octaves over the C below middle C

    // ── Noise, the modulation generator, sample and hold ──
    rnd_ ^= rnd_ << 13; rnd_ ^= rnd_ >> 17; rnd_ ^= rnd_ << 5;
    const double white = (int32_t)rnd_ / 2147483648.0;
    out_[NOISE] = white;
    mg_ += seconds(k_[MGRATE], 0.08, 24) / kWideRate;
    if (mg_ >= 1) mg_ -= 1;
    const double lean = std::max(0.01, std::min(0.99, k_[MGSHAPE]));      // a saw, a triangle, a ramp
    out_[MGWAVE] = 2 * (mg_ < lean ? mg_ / lean : (1 - mg_) / (1 - lean)) - 1;
    out_[MGPULSE] = mg_ < lean ? 1 : 0;
    const bool clock = (plugged(SHCLOCK) ? at(SHCLOCK) : out_[MGPULSE]) > 0.5;
    if (clock && !clockWas_) out_[HELD] = plugged(SHIN) ? at(SHIN) : white;
    clockWas_ = clock;

    // ── The gate and the two envelopes ──
    const bool gate = gate_ || (plugged(TRIG) && at(TRIG) > 0.5);
    out_[KEYTRIG] = gate_ ? 1 : 0;
    if (gate && !was_) { e1stage_ = 1; e1wait_ = seconds(k_[DELAY1], 0.001, 4) * (k_[DELAY1] < 0.02 ? 0 : 1); e2stage_ = 1; e2hold_ = k_[HOLD2] < 0.02 ? 0 : seconds(k_[HOLD2], 0.01, 6); }
    was_ = gate;
    if (e1stage_ == 1) {
        if ((e1wait_ -= 1 / kWideRate) <= 0) { e1_ += (1.2 - e1_) * (1 - fall(seconds(k_[ATTACK1], 0.001, 4))); if (e1_ >= 1) { e1_ = 1; e1stage_ = 2; } }
        if (!gate && e1wait_ <= 0 && e1_ < 1) e1stage_ = 2;
    } else if (e1stage_ == 2 && !gate) e1_ *= fall(seconds(k_[RELEASE1], 0.004, 5));
    if (e2stage_ == 1) {
        e2_ += (1.25 - e2_) * (1 - fall(seconds(k_[ATTACK2], 0.0012, 3)));
        if (e2_ >= 1) { e2_ = 1; e2stage_ = 2; }
    } else if (e2stage_ == 2) e2_ += (k_[SUSTAIN2] - e2_) * (1 - fall(seconds(k_[DECAY2], 0.01, 5)));
    if (!gate) {
        if (e2hold_ > 0) e2hold_ -= 1 / kWideRate;
        else e2stage_ = 3;
    }
    if (e2stage_ == 3) e2_ *= fall(seconds(k_[RELEASE2], 0.004, 6));
    out_[EG1] = e1_;
    out_[EG2] = e2_;

    // ── Pitch ──
    const double glide = slid_ ? std::max(0.022, seconds(k_[GLIDE], 0.004, 1.2)) : k_[GLIDE] < 0.03 ? 0 : seconds(k_[GLIDE], 0.004, 1.2);
    if (glide <= 0) pitch_ = target_; else pitch_ += (target_ - pitch_) * (1 - fall(glide));
    out_[KEYCV] = (pitch_ - 48) / 12;
    hard_ += ((accent_ ? 1.0 : 0.0) - hard_) * 0.002;
    const double key = plugged(VCOCV) ? 48 + at(VCOCV) * 12 * (from_[VCOCV] == INPITCH ? 2 * k_[INCV] : 1) : pitch_;
    const double wob = out_[MGWAVE] * k_[PMG] * k_[PMG] * 12 + e1_ * k_[PEG] * k_[PEG] * 36 + at(PITCH) * 12;
    const double p1 = key + (k_[TUNE] - .5) * 24 + wob;
    static const int octave[4] = {-24, -12, 0, 12};
    auto hz = [](double midi) { return std::min(9000.0, 440 * std::pow(2.0, (midi - 69) / 12)); };
    const double s1 = hz(p1 + octave[sw_[OCT1] & 3]) / kWideRate, s2 = hz(p1 + octave[sw_[OCT2] & 3] + (k_[PITCH2] - .5) * 24 + at(VCO2CV) * 12) / kWideRate;
    ph1_ += s1; if (ph1_ >= 1) ph1_ -= std::floor(ph1_);
    ph2_ += s2; if (ph2_ >= 1) ph2_ -= std::floor(ph2_);
    auto saw = [](double ph, double st) { return 1 - 2 * ph + corner(ph, st); };
    auto pulse = [](double ph, double st, double w) { const double o = ph + 1 - w >= 1 ? ph - w : ph + 1 - w; return (ph < w ? 1 : -1) + corner(ph, st) - corner(o, st) - (2 * w - 1); };
    const double width = std::max(0.03, std::min(0.97, 0.5 - 0.47 * k_[PW1] + 0.4 * at(WIDTH)));
    const double sq1 = pulse(ph1_, s1, 0.5), sq2 = pulse(ph2_, s2, 0.5);
    const double o1 = sw_[WAVE1] == 0 ? 1 - 4 * std::fabs(ph1_ - .5) : sw_[WAVE1] == 1 ? saw(ph1_, s1) : sw_[WAVE1] == 2 ? pulse(ph1_, s1, width) : white;
    const double o2 = sw_[WAVE2] == 0 ? saw(ph2_, s2) : sw_[WAVE2] == 1 ? sq2 : sw_[WAVE2] == 2 ? pulse(ph2_, s2, 0.12) : sq1 * sq2;
    double x = 0.55 * (o1 * k_[LEVEL1] + o2 * k_[LEVEL2]) + at(AUDIO) * 1.3;

    // ── High pass, low pass, out ──
    auto cut = [&](int c, int mg, int eg, int in) {
        const double oct = 9.6 * k_[c] + out_[MGWAVE] * k_[mg] * k_[mg] * 4 + e2_ * k_[eg] * k_[eg] * 8 * (1 + 0.35 * hard_) + at(in) * 3.2;
        return std::tan(3.14159265 * std::min(17000.0, 22 * std::pow(2.0, oct)) / kFast);
    };
    const double gh = cut(HCUT, HMG, HEG, HPF), gl = cut(LCUT, LMG, LEG, LPF);
    double sum = 0;
    for (int n = 0; n < kOver; ++n) {
        const double h = through(hp_, x, gh, k_[HPEAK], true);
        sum += through(lp_, bend(h * 1.15), gl, k_[LPEAK], false);
    }
    double s = sum / kOver;
    s *= (plugged(VCA) ? std::max(0.0, std::min(1.2, at(VCA))) : e2_) * (0.8 + 0.45 * hard_);
    dc_ += (s - dc_) * 0.002;
    s = bend((s - dc_) * 1.5) * k_[VOLUME] * k_[VOLUME] * 1.1;
    if (s != s) { s = 0; hp_ = lp_ = Filter(); }
    show_ = std::max(std::fabs(s), show_ * 0.9997);
    seenOut.store((float)show_, std::memory_order_relaxed);
    seenLevel.store((float)env_, std::memory_order_relaxed);
    seenTrig.store(trig_, std::memory_order_relaxed);
    seenPitch.store(trig_ ? (float)cv_ : 0.f, std::memory_order_relaxed);
    return s;
}

std::shared_ptr<const std::vector<int16_t>> cat(const char* what, unsigned seed) {
    const double rate = sound::kRate;
    uint32_t r = seed * 2654435761u + 77u;
    auto die = [&] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r / 4294967296.0; };
    for (int i = 0; i < 4; ++i) die();
    auto out = std::make_shared<std::vector<int16_t>>();
    const bool purr = !std::strcmp(what, "purr"), mrrp = !std::strcmp(what, "mrrp");
    const double length = purr ? 2.6 : mrrp ? 0.34 + 0.1 * die() : 0.7 + 0.3 * die();
    const double base = mrrp ? 330 + 60 * die() : 480 + 120 * die();
    double ph = 0, beat = 0, a1 = 0, a2 = 0, thud = 0;
    for (size_t n = 0; n < (size_t)(length * rate); ++n) {
        const double t = n / rate, u = t / length;
        double s;
        if (purr) {                                          // in, then out: the out-breath lower and longer; it goes round
            const bool in = u < 0.42;
            const double v = in ? u / 0.42 : (u - 0.42) / 0.58, swell = std::pow(std::sin(3.14159 * v), 0.5);
            beat += (in ? 27.5 : 23.3) / rate;
            if (beat >= 1) { beat -= 1; thud = 1; }
            thud *= std::exp(-1.0 / (0.0085 * rate));
            const double raw = thud * (std::sin(kTurn * 92 * beat / 25) + 0.7 * (2 * die() - 1));
            a1 += (raw - a1) * 0.12;
            s = a1 * swell * 1.1;
        } else {
            const double lift = mrrp ? 1 + 0.75 * u * u + 0.1 * std::sin(kTurn * 27 * t) * (u < 0.6) : 1 + 0.55 * std::sin(3.14159 * std::pow(u, 0.7)) - 0.25 * u;
            ph += base * lift / rate;
            ph -= std::floor(ph);
            const double glottis = 1 - 2 * ph, mouth = kTurn * (mrrp ? 900 : 700 + 1500 * std::sin(3.14159 * u)) / rate;
            a1 += (glottis - a1) * std::min(0.9, mouth);
            a2 += (a1 - a2) * std::min(0.9, mouth);
            s = a2 * std::pow(std::sin(3.14159 * std::min(1.0, std::pow(u, 0.6))), 0.8) * (mrrp ? 0.75 + 0.25 * std::sin(kTurn * 27 * t) : 1);
        }
        out->push_back((int16_t)std::lround(std::max(-1.0, std::min(1.0, s * 0.8)) * 32767));
    }
    return out;
}

}  // namespace ms20
