// Text with colours in it (SGR codes) as cells: how text films and tapes are read. 30-37, 90-97, 40-47, 100-107,
// 38;5;n, 48;5;n, 38;2;r;g;b, 48;2;r;g;b, 39, 49 and 0 are understood; any other escape is dropped with its numbers.
#pragma once

#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "row_view.h"

namespace ww {

struct SgrCell {
    std::string glyph;            // "" is the right half of a wide character
    uint32_t fg, bg;
    bool operator==(const SgrCell& o) const { return glyph == o.glyph && fg == o.fg && bg == o.bg; }
};
const uint32_t kSgrInk = 0xaaaaaa, kSgrPaper = 0x000000;

inline uint32_t sgrColour(int n) {   // one of the 256
    static const uint32_t dos[16] = {0x000000, 0xaa0000, 0x00aa00, 0xaa5500, 0x0000aa, 0xaa00aa, 0x00aaaa, 0xaaaaaa,
                                     0x555555, 0xff5555, 0x55ff55, 0xffff55, 0x5555ff, 0xff55ff, 0x55ffff, 0xffffff};
    if (n < 16) return dos[n & 15];
    if (n >= 232) return (uint32_t)(8 + (n - 232) * 10) * 0x010101;
    auto level = [](int k) { return (uint32_t)(k ? 55 + k * 40 : 0); };
    n -= 16;
    return level(n / 36) << 16 | level(n / 6 % 6) << 8 | level(n % 6);
}

// The numbers of one SGR code, applied to the two colours.
inline void sgrApply(const std::string& code, uint32_t& fg, uint32_t& bg) {
    std::vector<int> n;
    std::istringstream in(code);
    for (std::string part; std::getline(in, part, ';');) n.push_back(std::atoi(part.c_str()));
    if (n.empty()) n.push_back(0);
    for (size_t i = 0; i < n.size(); ++i) {
        const int v = n[i];
        if (v == 0) { fg = kSgrInk; bg = kSgrPaper; }
        else if (v >= 30 && v <= 37) fg = sgrColour(v - 30);
        else if (v >= 90 && v <= 97) fg = sgrColour(v - 90 + 8);
        else if (v >= 40 && v <= 47) bg = sgrColour(v - 40);
        else if (v >= 100 && v <= 107) bg = sgrColour(v - 100 + 8);
        else if (v == 39) fg = kSgrInk;
        else if (v == 49) bg = kSgrPaper;
        else if ((v == 38 || v == 48) && i + 2 < n.size() && n[i + 1] == 5) { (v == 38 ? fg : bg) = sgrColour(n[i + 2] & 255); i += 2; }
        else if ((v == 38 || v == 48) && i + 4 < n.size() && n[i + 1] == 2) {
            (v == 38 ? fg : bg) = (uint32_t)(n[i + 2] & 255) << 16 | (uint32_t)(n[i + 3] & 255) << 8 | (uint32_t)(n[i + 4] & 255);
            i += 4;
        }
    }
}

// Reads text from p on, one line of it, onto the end of row. Stops at a line end, or at a cursor move (ESC [ y ; x H),
// which it reads into *y and *x when they are given. Returns where it stopped.
inline size_t sgrRead(const std::string& s, size_t p, std::vector<SgrCell>& row, uint32_t& fg, uint32_t& bg, int* y = nullptr, int* x = nullptr) {
    while (p < s.size() && s[p] != '\n') {
        const size_t esc = s.find_first_of("\x1b\n", p), end = esc == std::string::npos ? s.size() : esc;
        for (auto& c : cellsOf(s.substr(p, end - p))) {
            if ((unsigned char)c[0] < 0x20) continue;
            const int wide = strwidth(c.c_str());
            row.push_back({wide < 1 || c == "\xc2\xa0" ? " " : c, fg, bg});
            if (wide == 2) row.push_back({"", fg, bg});
        }
        if (end >= s.size() || s[end] == '\n') return end;
        p = end + 1;
        if (p >= s.size() || s[p] != '[') continue;
        const size_t from = ++p;
        while (p < s.size() && !std::isalpha((unsigned char)s[p])) ++p;
        const std::string code = s.substr(from, p - from);
        const char what = p < s.size() ? s[p] : 0;
        ++p;
        if (what == 'm') sgrApply(code, fg, bg);
        else if (what == 'H' && y && x) {
            *y = std::atoi(code.c_str()) - 1;
            *x = code.find(';') == std::string::npos ? 0 : std::atoi(code.c_str() + code.find(';') + 1) - 1;
            return p;
        }
    }
    return p;
}

}  // namespace ww
