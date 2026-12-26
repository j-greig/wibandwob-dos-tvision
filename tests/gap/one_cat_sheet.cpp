// Prints sheets of "One cat" as the desk puts them together, for tests/gap/one_cat.py. usage: one_cat_sheet DRAWINGS < "house state visits gift minding tick" lines
#include "../../app/one_cat.h"

#include <iostream>

int main(int argc, char** argv) {
    onecat::Set s;
    const std::string bad = onecat::load(argc > 1 ? argv[1] : "", s);
    if (!bad.empty()) { std::cerr << bad << "\n"; return 1; }
    int n, visits, given, minding, tick;
    std::string state;
    while (std::cin >> n >> state >> visits >> given >> minding >> tick) {
        onecat::Look look;
        look.state = state; look.visits = visits; look.given = given; look.minding = minding;
        const auto o = onecat::sheet(s, n, look, tick);
        for (int y = 0; y < s.H; ++y) {
            std::string text, ink;
            for (int x = 0; x < s.W; ++x) { text += onecat::utf8(o[(size_t)y * s.W + x].ch); ink += o[(size_t)y * s.W + x].ink; }
            std::cout << text << '\t' << ink << '\n';
        }
    }
}
