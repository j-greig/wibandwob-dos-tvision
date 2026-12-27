// Arithmetic of the land parts. x is east, y is up, z is north; one unit is one block.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace land {

struct V { float x {0}, y {0}, z {0}; };
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float size(V a) { return std::sqrt(dot(a, a)); }
inline V unit(V a) { const float n = size(a); return n > 1e-9f ? a * (1 / n) : V {0, 0, 1}; }
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float clamp(float v, float lo = 0, float hi = 1) { return std::max(lo, std::min(hi, v)); }
inline float ease(float t) { t = clamp(t); return t * t * (3 - 2 * t); }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline V mix(V a, V b, float t) { return a + (b - a) * t; }          // colours are V too: 0 to 1, red green blue
inline V times(V a, V b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline V hex(uint32_t c) { return {(c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f}; }
const float kPi = 3.14159265f, kTurn = kPi / 180;

// The same number for the same place, every time and on every machine.
inline float chance(int a, int b = 0, int c = 0) {
    uint32_t h = (uint32_t) a * 374761393u + (uint32_t) b * 668265263u + (uint32_t) c * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h = (h ^ (h >> 15)) * 2246822519u;
    return ((h ^ (h >> 16)) & 0xFFFFFF) / float(0x1000000);
}
inline float noise(float x, float z, int seed) {
    const int i = (int) std::floor(x), j = (int) std::floor(z);
    const float u = ease(x - i), v = ease(z - j);
    return mix(mix(chance(i, j, seed), chance(i + 1, j, seed), u), mix(chance(i, j + 1, seed), chance(i + 1, j + 1, seed), u), v);
}

}  // namespace land
