// Cards: drawings that stand in the world and face us (cards/*.card), at every size from a dot up.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include "vec.h"

namespace land {

enum Pose { kStand, kStep, kOther, kSit };

struct Drawing {
    long mouths {0};                            // how many %: a solid drawing with more than one has leaves there, and no mouth
    int rows {0}, cols {0}, head {0}, face {0}; // head: rows from the top that are filled; face: how wide the head is
    std::vector<std::vector<uint32_t>> poses[4];
    std::vector<uint8_t> inside;                // rows * cols: belongs to the filled part
};
struct Card {
    std::string name;
    V colour {1, 1, 1}, ega {-1, 0, 0};         // ega: with only 16 colours; below 0, the same one
    float tall {3};
    bool solid {false}, full {false};
    bool flag {false};                          // every W is a piece of a flag in the wind
    V foot {-1, 0, 0};                          // the colour of its lowest part: a trunk, a pole
    float footPart {0};
    bool glow {false};                          // o and O in it are lit at dusk, and light what is near
    std::vector<Drawing> sizes;                 // small first
};

class Cards {
public:
    Cards();
    const Card* find(const std::string& name) const;
    std::string add(const std::string& text);   // a .card file; "" or what is wrong
    std::string draw(const Card& looks, const std::vector<std::string>& rows);       // a world's own drawing, one size of it; "" or what is wrong
    std::vector<std::string> names() const;
private:
    std::map<std::string, Card> all;
    std::set<std::string> brought;              // drawn by the world itself
};

// Which drawing to show when it should be `rows` tall: a, and as rows grows more and more cells of b.
struct Pick { int a, b; float into; };
Pick fitting(const Card& c, float rows);

}  // namespace land
