#include "stuff.h"

#include <cstdlib>
#include <sstream>

namespace land {

extern const char* const kStuffText;

std::vector<uint32_t> glyphs(const std::string& s) {
    std::vector<uint32_t> out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = (unsigned char) s[i];
        const int n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 4;
        uint32_t v = n == 1 ? c : c & (0xFF >> (n + 1));
        for (int k = 1; k < n && i + k < s.size(); ++k) v = v << 6 | ((unsigned char) s[i + k] & 0x3F);
        out.push_back(v);
        i += n;
    }
    return out;
}

Stuffs::Stuffs() {
    all.push_back({"air", ' ', {}, {}, {}, {}});
    std::istringstream in(kStuffText);
    for (std::string line; std::getline(in, line);) if (!line.empty() && line[0] != '#') add(line);
}

std::string Stuffs::add(const std::string& line) {
    std::istringstream in(line);
    Stuff s;
    std::string letter, top, side, marks, sideMarks, extra;
    if (!(in >> s.name >> letter >> top >> side)) return "a stuff is: name letter #top #side marks sidemarks extras";
    in >> marks >> sideMarks;
    if (top.size() != 7 || side.size() != 7 || top[0] != '#' || side[0] != '#') return "a colour is written #RRGGBB";
    s.letter = letter[0];
    s.top = hex((uint32_t) std::strtoul(top.c_str() + 1, nullptr, 16));
    s.side = hex((uint32_t) std::strtoul(side.c_str() + 1, nullptr, 16));
    s.east = s.side;
    auto read = [](const std::string& m) { auto g = glyphs(m); for (auto& c : g) if (c == '_') c = 0; if (g.empty()) g.push_back(0); return g; };
    s.marks = read(marks);
    s.eastMarks = s.sideMarks = read(sideMarks);
    while (in >> extra) { s.lip |= extra == "lip"; s.glow |= extra == "glow"; s.leaf |= extra == "leaf"; s.flat |= extra == "flat"; if (!extra.compare(0, 5, "east=")) { if (extra.size() != 12 || extra[5] != '#') return "a colour is written #RRGGBB"; s.east = hex((uint32_t) std::strtoul(extra.c_str() + 6, nullptr, 16)); } if (!extra.compare(0, 10, "eastmarks=")) s.eastMarks = read(extra.substr(10)); if (!extra.compare(0, 6, "grain=")) s.grain = (float) std::atof(extra.c_str() + 6); }
    const int k = find(s.name);
    if (k > 0) all[k] = s; else if (all.size() < 255) all.push_back(s); else return "no room for more than 254 stuffs";
    return "";
}

int Stuffs::find(const std::string& name) const {
    for (size_t i = 0; i < all.size(); ++i) if (all[i].name == name) return (int) i;
    return -1;
}
int Stuffs::letter(char c) const {
    if (c == ' ') return 0;
    if (c == '.') return 0;
    for (size_t i = 1; i < all.size(); ++i) if (all[i].letter == c) return (int) i;
    return 0;
}
std::vector<std::string> Stuffs::names() const {
    std::vector<std::string> out;
    for (size_t i = 1; i < all.size(); ++i) out.push_back(all[i].name);
    return out;
}

}  // namespace land
