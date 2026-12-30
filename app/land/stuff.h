// What blocks are made of: colours and marks, one line each in stuff.txt.
#pragma once
#include <string>
#include <vector>

#include "vec.h"

namespace land {

struct Stuff {
    std::string name;
    char letter {0};
    V top, side, east;                          // east: the faces that look east and west; as side when nothing is said
    std::vector<uint32_t> marks, sideMarks, eastMarks;     // characters scattered over a face; 0 is none
    bool lip {false}, glow {false}, leaf {false}, flat {false};      // flat: its own colour in any light, so one side of it looks like a drawing
    float grain {1};                            // how much one block differs from the next
};

class Stuffs {
public:
    Stuffs();                                   // the ones in stuff.txt; number 0 is air
    int find(const std::string& name) const;    // -1 when there is none
    int letter(char c) const;                   // 0 for air
    std::string add(const std::string& line);   // a line as in stuff.txt, new or in place of one; "" or what is wrong
    std::vector<std::string> names() const;
    std::vector<Stuff> all;
};

std::vector<uint32_t> glyphs(const std::string& s);     // the characters of a line of UTF-8

}  // namespace land
