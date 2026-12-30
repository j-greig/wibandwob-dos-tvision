#include "tr808_voice.h"

#include <algorithm>
#include <cmath>

namespace tr808 {

namespace {

const double kR = kVoiceRate, kTau = 6.283185307179586;

double clamp01(double v) { return std::max(0.0, std::min(1.0, v)); }

// Five numbers, for a knob at 0, 2.5, 5, 7.5 and 10, and the line between them.
double knob5(const double* p, double k) {
    const double x = clamp01(k) * 4;
    const int i = std::min(3, (int)x);
    return p[i] + (p[i + 1] - p[i]) * (x - i);
}

struct Rand {
    uint32_t s;
    explicit Rand(uint32_t seed) : s(seed * 2654435761u + 0x9E3779B9u) { if (!s) s = 1; for (int i = 0; i < 4; ++i) next(); }
    double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s / 2147483648.0 - 1.0; }   // -1 to 1
    double unit() { return (next() + 1) / 2; }
};

// Second-order filter; the three shapes the circuits use.
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set(double B0, double B1, double B2, double A0, double A1, double A2) {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    static Biquad band(double f, double q) {
        Biquad r; const double w = kTau * std::min(f, kR * 0.45) / kR, al = std::sin(w) / (2 * std::max(0.1, q)), c = std::cos(w);
        r.set(al, 0, -al, 1 + al, -2 * c, 1 - al); return r;
    }
    static Biquad high(double f, double q) {
        Biquad r; const double w = kTau * std::min(f, kR * 0.45) / kR, al = std::sin(w) / (2 * std::max(0.1, q)), c = std::cos(w);
        r.set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al); return r;
    }
    static Biquad low(double f, double q) {
        Biquad r; const double w = kTau * std::min(f, kR * 0.45) / kR, al = std::sin(w) / (2 * std::max(0.1, q)), c = std::cos(w);
        r.set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al); return r;
    }
    double run(double x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

double fall(double t, double tau) { return std::exp(-t / std::max(1e-5, tau)); }

// A square wave with its corners rounded to the sample rate, so that it does not fold back down as wrong notes.
struct Square {
    double ph, inc, duty;
    static double blep(double t, double dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1; }
        if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
        return 0;
    }
    double run() {
        double y = ph < duty ? 1 : -1;
        y += blep(ph, inc);
        double p2 = ph - duty; if (p2 < 0) p2 += 1;
        y -= blep(p2, inc);
        ph += inc; if (ph >= 1) ph -= 1;
        return y - (2 * duty - 1);
    }
};

// The six square waves the cymbal and both hats share. The cowbell is the two that have trimmers.
const double kMetal[6] = {823.9, 558.5, 852.0, 690.9, 630.6, 486.2};

size_t samples(double seconds) { return (size_t)(seconds * kR); }

void bassDrum(std::vector<float>& o, const double* k, double tone, double decay, double accent) {
    const double tau = std::exp(knob5(k + 8, decay));
    o.resize(samples(std::min(3.2, tau * 7 + 0.05)));
    double ph = k[13] * kTau, lp = 0;
    const double cut = 1 - std::exp(-kTau * std::exp(k[16] + k[17] * tone) / kR);
    const double click = k[14] * (1 + 0.6 * accent);
    for (size_t i = 0; i < o.size(); ++i) {
        const double t = i / kR;
        // The attack: the resonator is held more than an octave up for a few milliseconds, then sighs down to its note.
        const double f = k[0] + k[1] * fall(t, k[2]) + k[3] * fall(t, k[4]) * (1 + 0.2 * accent);
        ph += kTau * f / kR;
        const double body = std::sin(ph) * (fall(t, tau) + k[6] * fall(t, k[7]));
        lp += (click * fall(t, k[15]) - lp) * cut;
        o[i] = (float)(body * k[5] + lp);
    }
}

void snare(std::vector<float>& o, const double* k, double tone, double snappy, double accent, uint32_t seed) {
    o.resize(samples(0.5));
    Rand r(seed);
    Biquad hp = Biquad::high(k[14], k[15]), lp = Biquad::low(k[16], 0.6);
    const double low = std::exp(knob5(k + 0, tone)), high = std::exp(knob5(k + 5, tone));
    const double sn = snappy <= 0.001 ? 0 : k[10] * std::pow(snappy, k[11]) * (1 + 0.25 * accent);
    double p1 = k[17] * kTau, p2 = k[18] * kTau, ck = 0;
    for (size_t i = 0; i < o.size(); ++i) {
        const double t = i / kR;
        p1 += kTau * 171.9 / kR;
        p2 += kTau * (339.4 + k[20] * fall(t, 0.002)) / kR;
        double y = low * std::sin(p1) * fall(t, 0.0283) + high * std::sin(p2) * fall(t, 0.0088);
        y += sn * lp.run(hp.run(r.next())) * (fall(t, k[12]) + k[21] * fall(t, k[13]));
        ck += (k[19] * fall(t, 0.0004) - ck) * 0.5;
        o[i] = (float)(y + ck);
    }
}

// Toms and congas are one circuit: a switch takes out the noise and moves the note.
void tom(std::vector<float>& o, const double* k, double tune, bool conga, double accent, uint32_t seed) {
    const double f0 = knob5(k + 0, tune), tau = k[5];
    o.resize(samples(std::min(1.2, tau * 8 + (conga ? 0.02 : 0.25))));
    Rand r(seed);
    Biquad lp = Biquad::low(k[12], 0.6);
    double ph = k[13] * kTau, ck = 0, pink = 0;
    const double drive = k[14] * (1 + 0.5 * accent);
    for (size_t i = 0; i < o.size(); ++i) {
        const double t = i / kR;
        ph += kTau * f0 * (1 + k[6] * fall(t, k[7])) / kR;
        double y = std::sin(ph) * fall(t, tau);
        if (!conga) {   // the low rumble that stands in for a room
            pink += (r.next() - pink) * 0.12;
            y += lp.run(pink) * k[10] * (fall(t, k[11]) - fall(t, 0.004));
        }
        ck += (k[8] * (1 + 0.6 * accent) * fall(t, k[9]) - ck) * k[15];
        y += ck;
        o[i] = (float)(drive > 0.01 ? std::tanh(y * drive) / std::tanh(std::max(0.2, drive)) : y);
    }
}

void rimshot(std::vector<float>& o, const double* k) {
    o.resize(samples(0.06));
    Biquad hp = Biquad::high(k[8], 0.7);
    double p1 = k[4] * kTau, p2 = k[5] * kTau;
    for (size_t i = 0; i < o.size(); ++i) {
        const double t = i / kR;
        p1 += kTau * k[0] / kR;
        p2 += kTau * k[1] / kR;
        double y = std::sin(p1) * fall(t, k[2]) * k[6] + std::sin(p2) * fall(t, k[3]) * k[7];
        y = std::tanh(y * k[9] + k[10]) - std::tanh(k[10]);      // the gate it goes through bends it
        o[i] = (float)(hp.run(y * std::min(1.0, t * 5000)) * k[11]);
    }
}

void claves(std::vector<float>& o, const double* k) {
    o.resize(samples(0.09));
    double ph = k[2] * kTau, ck = 0;
    for (size_t i = 0; i < o.size(); ++i) {
        const double t = i / kR;
        ph += kTau * k[0] / kR;
        ck += (k[3] * fall(t, k[4]) - ck) * 0.6;
        o[i] = (float)((std::sin(ph) * fall(t, k[1]) + ck) * k[5]);
    }
}

// Four hands, not quite together: three short saws of noise, then the clap that rings.
void clap(std::vector<float>& o, const double* k, uint32_t seed) {
    o.resize(samples(0.7));
    Rand r(seed);
    Biquad bp = Biquad::band(k[0], k[1]), hp = Biquad::high(k[2], 0.7), lp = Biquad::low(k[3], 0.6);
    for (size_t i = 0; i < o.size(); ++i) {
        const double t = i / kR;
        double e = 0;
        for (int c = 0; c < 3; ++c) if (t >= c * k[4]) e = std::max(e, fall(t - c * k[4], k[5]) * (c ? 1.0 : k[6]));
        const double ring = 3 * k[4];
        if (t >= ring) e = std::max(e, std::min(1.0, (t - ring) / 0.004) * fall(t - ring, k[7]) * k[8]);
        const double room = t < 0.004 ? 0 : k[9] * fall(t, k[10]);
        const double n = r.next();
        o[i] = (float)(lp.run(hp.run(bp.run(n) + k[12] * n)) * (e + room) * k[11]);
    }
}

void maracas(std::vector<float>& o, const double* k, uint32_t seed) {
    o.resize(samples(0.06));
    Rand r(seed);
    Biquad hp = Biquad::high(k[0], k[1]), h2 = Biquad::high(k[2], 0.7);
    for (size_t i = 0; i < o.size(); ++i) {
        const double t = i / kR;
        const double e = t < k[3] ? k[4] + (1 - k[4]) * std::pow(t / k[3], k[5]) : fall(t - k[3], k[6]);
        o[i] = (float)(h2.run(hp.run(r.next())) * e * k[7]);
    }
}

void cowbell(std::vector<float>& o, const double* k, uint32_t seed) {
    o.resize(samples(1.0));
    Rand r(seed);
    Square a{r.unit(), kMetal[0] / kR, k[0]}, b{r.unit(), kMetal[1] / kR, k[0]};
    Biquad bp = Biquad::band(k[1], k[2]), lp = Biquad::low(k[3], 0.7);
    for (size_t i = 0; i < o.size(); ++i) {
        const double t = i / kR;
        const double e = fall(t, k[4]) + k[5] * fall(t, k[6]) + k[7] * fall(t, k[8]);
        const double x = a.run() + b.run() * k[9];
        o[i] = (float)((bp.run(x) + k[10] * lp.run(x)) * e * std::min(1.0, t * 1500) * k[11]);
    }
}

struct Metal {
    Square q[6];
    Metal(uint32_t seed, double duty) {
        Rand r(seed);
        for (int i = 0; i < 6; ++i) q[i] = Square{r.unit(), kMetal[i] / kR, duty};
    }
    double run() { double s = 0; for (auto& v : q) s += v.run(); return s / 6; }
};

void hat(std::vector<float>& o, const double* k, bool open, double decay, uint32_t seed) {
    const double tau = open ? k[8] : k[8], cut = open ? knob5(k + 10, decay) : 1.0;
    o.resize(samples(open ? cut + 0.12 : 0.2));
    Metal m(seed, k[0]);
    Biquad bp = Biquad::band(k[1], k[2]), b2 = Biquad::band(k[1], k[3]), hp = Biquad::high(k[4], k[5]), h2 = Biquad::high(k[6], 0.7);
    for (size_t i = 0; i < o.size(); ++i) {
        const double t = i / kR;
        double e = fall(t, tau) + k[15] * fall(t, k[16]);
        if (open && t > cut) e *= fall(t - cut, k[9]);
        const double x = m.run();
        const double y = bp.run(x) + k[17] * b2.run(x);
        o[i] = (float)(h2.run(hp.run(y) * (1 - k[18]) + y * k[18]) * e * std::min(1.0, t * 3000) * k[7]);
    }
}

// Three bands of the same six waves, each with a way of its own to die: the low one rings, the high ones hiss and go.
void cymbal(std::vector<float>& o, const double* k, double tone, double decay, uint32_t seed) {
    const double ring = std::exp(knob5(k + 0, decay));
    o.resize(samples(std::min(4.0, ring * 6 + 0.3)));
    Metal m(seed, k[5]);
    Biquad low = Biquad::band(3440, k[6]), mid = Biquad::band(7100, k[7]), hp = Biquad::high(k[8], 0.8), top = Biquad::high(1500, 0.7);
    const double gl = k[9] * std::exp(-k[10] * tone), gm = k[11] * std::exp(-k[12] * tone), gh = k[13] * std::exp(k[14] * tone);
    for (size_t i = 0; i < o.size(); ++i) {
        const double t = i / kR, x = m.run(), up = std::min(1.0, 0.5 + t * k[21]);
        const double y1 = low.run(x), y2 = mid.run(x);
        const double long1 = std::max(0.0, fall(t, ring * k[15]) - k[16]) / (1 - k[16]);
        const double long2 = fall(t, ring * k[17]), quick = fall(t, k[18]);
        o[i] = (float)(top.run(y1 * gl * long1 + y2 * gm * (k[19] * long2 + (1 - k[19]) * quick) * up
                               + hp.run(y2) * gh * (k[20] * long2 + (1 - k[20]) * fall(t, k[22]))) * std::min(1.0, t * 3000));
    }
}

}  // namespace

double kFit[S_COUNT][kFitSize] = {
    /* BD */ {49.408, 189.94, 0.0029563, 14.378, 0.02589, 0.51332, -0.081353, 0.0036705, -4.1689, -3.0365, -1.7961, -1.264, -0.68779, 0, 0.53566, 0.00047112, 4.2265, 4.1262},
    /* SD */ {-1.0715, -0.87042, -1.3357, -1.7204, -2.0941, -2.6533, -1.6043, -1.3368, -0.68791, -0.60455, 1.0499, 2.4161, 0.034468, 0.028133, 1848, 0.94803, 8319, 0.79883, 0.34292, -0.20602, 117.94, 0.46498},
    /* LT */ {81.558, 83.728, 89.819, 94.062, 99.62, 0.081012, 0.42667, 0.005489, 2.1467, 0.00083376, 0.11394, 0.2908, 696.71, 0, 0.63922, 0.052093},
    /* MT */ {125.16, 128.98, 135.1, 144.53, 154.02, 0.05277, 0.79054, 0.0025371, 0.98685, 0.00036685, 0.099364, 0.23115, 886.3, 0, 0.92858, 0.12952},
    /* HT */ {168.67, 175.86, 187.93, 200.83, 215.07, 0.041793, 0.87541, 0.0023123, 0.66567, 0.00014585, 0.060526, 0.33662, 1785.9, 0, 0.76582, 0.15046},
    /* RS */ {1699.8, 446.55, 0.0028285, 0.0049554, 0, 0, 1.4675, 0.53859, 375.66, 5.4551, 0.25627, -0.010121},
    /* CB */ {0.56995, 1052.6, 4.8219, 16456, 0.015425, 0.52848, 0.083204, 0.20786, 0.14238, 0.41114, 0.058213, 2.6727},
    /* CP */ {1131, 1.5275, 265.35, 9868, 0.010769, 0.0063664, 0.86846, 0.019837, 1.2923, 0.078784, 0.21121, -0.020242, 0.13936},
    /* MA */ {3089, 0.21732, 2822.9, 0.019458, 0.036951, 1.1025, 0.0020933, -0.0061752},
    /* CL */ {2500.8, 0.0099908, 0, -0.18287, 0.00034439, 0.011621},
    /* CY */ {-1.0855, -0.6585, -0.2847, -0.03462, 0.084506, 1.1096, 5.2726, 1.2232, 6094.7, 0.24407, 0.046393, 0.75536, 1.0094, 1.5526, 1.114, 1.38, 0.10717, 0.608, -0.027347, 0.64767, 0.00716, 3.1094, 0.07263},
    /* OH */ {0.37266, 8114.2, 2.3592, 1.34, 5466.3, 0.53349, 5934.9, 24.074, 0.27676, 0.01259, 0.053552, 0.16779, 0.31644, 0.46537, 0.54796, 0, 0.05, 0.69163, 0.40426},
    /* CH */ {0.40716, 6827.9, 2.8345, 1.3411, 9785, 0.50318, 10109, 0.32474, 0.015418, 0.01, 0, 0, 0, 0, 0, 0.032864, 0.027612, 1.0302, 0.1913},
    /* LC */ {185.17, 189.47, 200.34, 211.73, 226.74, 0.077832, 0.21885, 0.0035785, 0.25822, 0.0002882, 0, 0.1, 1500, 0, 0.36925, 0.20952},
    /* MC */ {257.65, 271.41, 286.41, 302.62, 317.14, 0.044628, 0.21885, 0.0037904, 0.49347, 0.00012682, 0, 0.1, 1500, 0, 0.37927, 0.23959},
    /* HC */ {377.98, 386.78, 452.35, 463.37, 483.84, 0.039936, 0.21885, 0.0032018, 0.28084, 8.5124e-05, 0, 0.1, 1500, 0, 0.42148, 0.50202},
};

std::vector<float> renderSound(int s, double a, double b, double accent, uint32_t seed) {
    std::vector<float> o;
    if (s < 0 || s >= S_COUNT) return o;
    const double* k = kFit[s];
    switch (s) {
        case S_BD: bassDrum(o, k, a, b, accent); break;
        case S_SD: snare(o, k, a, b, accent, seed); break;
        case S_LT: case S_MT: case S_HT: tom(o, k, a, false, accent, seed); break;
        case S_LC: case S_MC: case S_HC: tom(o, k, a, true, accent, seed); break;
        case S_RS: rimshot(o, k); break;
        case S_CB: cowbell(o, k, seed); break;
        case S_CP: clap(o, k, seed); break;
        case S_MA: maracas(o, k, seed); break;
        case S_CL: claves(o, k); break;
        case S_CY: cymbal(o, k, a, b, seed); break;
        case S_OH: hat(o, k, true, a, seed); break;
        case S_CH: hat(o, k, false, a, seed); break;
    }
    // The last few milliseconds go to nothing, so the end is not a click.
    const size_t n = std::min(o.size(), samples(0.006));
    for (size_t i = 0; i < n; ++i) o[o.size() - 1 - i] *= (float)i / (float)n;
    return o;
}

}  // namespace tr808

#ifdef TR808_FIT_LIB
extern "C" {
double* tr808_fit(int s) { return tr808::kFit[s]; }
int tr808_render(int s, double a, double b, double accent, unsigned seed, float* out, int cap) {
    const auto v = tr808::renderSound(s, a, b, accent, seed);
    const int n = std::min((int)v.size(), cap);
    std::copy(v.begin(), v.begin() + n, out);
    return n;
}
}
#endif
