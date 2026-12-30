// A number that changes in time: the value at each key, and the way there.
#pragma once
#include <algorithm>
#include <vector>

#include "vec.h"

namespace land {

template <class T> class Keys {
public:
    explicit Keys(T first = T {}) : start(first) {}
    // Without over, the value is on its way from the key before and gets there at `at`.
    // With over, it stays as it was until `at` and is there `over` seconds later.
    void add(double at, T value, double over = -1) {
        Key k {at, value, over};
        keys.insert(std::upper_bound(keys.begin(), keys.end(), k, [](const Key& a, const Key& b) { return a.at < b.at; }), k);
    }
    T now(double t) const {
        T v = keys.empty() || keys[0].at > 0 ? start : keys[0].value;
        double was = 0;
        for (auto& k : keys) {
            const double from = k.over < 0 ? was : k.at, to = k.over < 0 ? k.at : k.at + k.over;
            if (t >= to) { v = k.value; was = to; continue; }
            if (t > from) return mix(v, k.value, k.over < 0 ? (float) ((t - from) / (to - from)) : ease((float) ((t - from) / (to - from))));
            break;
        }
        return v;
    }
    bool any() const { return !keys.empty(); }
    double last() const { double m = 0; for (auto& k : keys) m = std::max(m, k.at + std::max(0., k.over)); return m; }
private:
    struct Key { double at; T value; double over; };
    T start;
    std::vector<Key> keys;
};

}  // namespace land
