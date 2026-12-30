// Prints a studio's frames, for tests/studios/test_studios.py: each line, then 0x1E after a frame.
//   frames contour W H SEED TERRAIN LEVELS GROW TRIPTYCH MODE ORDER
//   frames growth W H SEED PRESET TICKS CANVAS [FILE X Y LOCKED]...
#include "../../app/studio_drawing.h"

#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    const auto n = [&](int i) { return i < argc ? std::atoi(argv[i]) : 0; };
    std::unique_ptr<ww::Drawing> d;
    if (argc > 1 && argv[1][0] == 'c')
        d = ww::contourMap({n(2), n(3), n(4), n(5), n(6), n(7) != 0, n(8) != 0, n(9), argc > 10 ? std::atof(argv[10]) : 0.5});
    else {
        ww::GrowthPlan plan {n(2), n(3), n(4), argc > 5 ? argv[5] : "random", n(6), {}, n(7) != 0, ""};
        for (int i = 8; i + 3 < argc; i += 4) plan.stamps.push_back({argv[i], n(i + 1), n(i + 2), n(i + 3) != 0});
        d = ww::growth(plan);
    }
    while (d->next()) {
        printf("STATUS:%s\n", d->status.c_str());
        for (const auto& line : d->lines) puts(line.c_str());
        putchar(0x1E);
    }
    fputs(d->error.c_str(), stderr);
}
