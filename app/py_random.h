// Python's random.Random, number for number: the studios' pictures were first drawn by Python scripts, and a seed people wrote
// down still gives the picture it gave them. std::mt19937 is the same generator, but it is seeded otherwise.
#ifndef WW_PY_RANDOM_H
#define WW_PY_RANDOM_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace ww {

class PyRandom {
public:
    explicit PyRandom(long long seed) {
        const uint64_t n = (uint64_t)std::llabs(seed);
        const uint32_t key[2] = {(uint32_t)n, (uint32_t)(n >> 32)};
        const int length = key[1] ? 2 : 1;
        mt[0] = 19650218u;
        for (int i = 1; i < N; ++i) mt[i] = 1812433253u * (mt[i - 1] ^ (mt[i - 1] >> 30)) + (uint32_t)i;
        int i = 1, j = 0;
        const auto wrap = [&] { if (++i >= N) { mt[0] = mt[N - 1]; i = 1; } };
        for (int k = N; k; --k) {
            mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1664525u)) + key[j] + (uint32_t)j;
            wrap();
            if (++j >= length) j = 0;
        }
        for (int k = N - 1; k; --k) {
            mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1566083941u)) - (uint32_t)i;
            wrap();
        }
        mt[0] = 0x80000000u;
    }

    double random() {
        const uint32_t a = word() >> 5, b = word() >> 6;
        return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
    }
    int below(int n) {                                       // 0 to n-1
        int bits = 0;
        while (bits < 31 && (n >> bits)) ++bits;
        if (n <= 0) return 0;
        uint32_t r;
        do r = word() >> (32 - bits); while (r >= (uint32_t)n);
        return (int)r;
    }
    int randint(int a, int b) { return b < a ? a : a + below(b - a + 1); }      // Python refuses an empty range; here it is a
    double uniform(double a, double b) { return a + (b - a) * random(); }
    template <class T> const T& choice(const std::vector<T>& from) { return from[below((int)from.size())]; }
    int weighted(const std::vector<int>& weights) {          // choices(), one of them
        double total = 0, sum = 0;
        for (int w : weights) total += w;
        const double at = random() * total;
        for (size_t i = 0; i + 1 < weights.size(); ++i) if (at < (sum += weights[i])) return (int)i;
        return (int)weights.size() - 1;
    }
    template <class T> std::vector<T> sample(std::vector<T> pool, int k) {      // as Python does it for 21 or fewer
        std::vector<T> out;
        const int n = (int)pool.size();
        for (int i = 0; i < std::min(k, n); ++i) {
            const int j = below(n - i);
            out.push_back(pool[j]);
            pool[j] = pool[n - i - 1];
        }
        return out;
    }
    double gauss(double mu, double sigma) {
        double z = spare;
        if (!hasSpare) {
            const double turn = random() * 6.283185307179586, far = std::sqrt(-2.0 * std::log(1.0 - random()));
            z = std::cos(turn) * far;
            spare = std::sin(turn) * far;
        }
        hasSpare = !hasSpare;
        return mu + z * sigma;
    }

private:
    static const int N = 624, M = 397;
    uint32_t word() {
        if (at >= N) {
            for (int k = 0; k < N; ++k) {
                const uint32_t y = (mt[k] & 0x80000000u) | (mt[(k + 1) % N] & 0x7fffffffu);
                mt[k] = mt[(k + M) % N] ^ (y >> 1) ^ (y & 1 ? 0x9908b0dfu : 0u);
            }
            at = 0;
        }
        uint32_t y = mt[at++];
        y ^= y >> 11;
        y ^= (y << 7) & 0x9d2c5680u;
        y ^= (y << 15) & 0xefc60000u;
        return y ^ (y >> 18);
    }

    uint32_t mt[N];
    int at {N};
    double spare {0};
    bool hasSpare {false};
};

} // namespace ww

#endif // WW_PY_RANDOM_H
