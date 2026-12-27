// Pieces: small drawings of blocks (pieces/*.piece), and words built of blocks (letters.txt).
#pragma once
#include <map>
#include <string>

#include "grid.h"
#include "stuff.h"

namespace land {

class Pieces {
public:
    explicit Pieces(const Stuffs& stuffs);
    const Grid* find(const std::string& name) const;
    std::string add(const std::string& text, const Stuffs& stuffs);     // a .piece file; "" or what is wrong
    std::vector<std::string> names() const;
    // The same letters as marks: five rows of columns, and for each column the character it belongs to (0 between letters).
    static void marks(const std::string& text, std::vector<uint8_t> (&rows)[5], std::vector<uint32_t>& whose);
    static Grid word(const std::string& text, int stuff, int thick);    // capital letters five blocks tall
private:
    std::map<std::string, Grid> all;
};

Grid turned(const Grid& g, int quarters);                               // clockwise, seen from above
void stamp(Grid& onto, const Grid& piece, int x, int y, int z, int who);

}  // namespace land
