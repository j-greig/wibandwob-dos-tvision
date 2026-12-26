// Inks that can be read on their paper, for the desktop's own views. Not in ega_theme.cpp: the film engine compiles that
// file too, and its films must go on looking as they were made.
#pragma once

#include "ega_theme.h"
#include "screen_text.h"

#include <algorithm>

namespace ww {

// How far two of the sixteen colours are apart: 1 is not at all, 21 is black and white.
inline double contrast(int a, int b) {
    static const double bright[] = {0, .029, .287, .316, .086, .115, .151, .402, .091, .147, .752, .797, .264, .320, .930, 1};
    const double x = bright[a & 15] + .05, y = bright[b & 15] + .05;
    return std::max(x, y) / std::min(x, y);
}

// The same colours with a quieter ink, for what matters less: dark grey where that can be read on this paper, else grey.
inline TColorAttr dimmed(TColorAttr a) {
    if (a.getForeground().isBIOS()) { a.setForeground(TColorBIOS(8)); return a; }
    const int ink = ega(a.getForeground(), true), paper = ega(a.getBackground(), false);
    for (int n : {8, 7})
        if (contrast(n, paper) >= 2.2 && contrast(n, paper) < contrast(ink, paper)) { a.setForeground(egaRGB(n)); return a; }
    return a;
}

}  // namespace ww
