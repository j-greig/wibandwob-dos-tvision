// A block world in text cells (docs/land.md). It knows nothing of Turbo Vision: a world, a camera and an hour in, cells out.
//
// A world is a list of lines, each one piece and where it stands ("tree x=20 y=31 turn=1"), played in order onto a grid of
// blocks. x is east, y is away, z is up; a block is one of each. A piece is a drawing in pieces.inc or a maker in world.cpp.
//
// Colour works as it did before 1993. The tracer writes the numbers of 256 colours: a ramp of eight shades for each
// material, a sky, and a few that take turns. An hour of the day is only another set of 256. The poorer modes make each of the
// 256 from what they have, with two colours and a shade glyph.
#ifndef WW_LAND_H
#define WW_LAND_H

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace land {

struct Vec { float x {0}, y {0}, z {0}; };
struct RGB { uint8_t r, g, b; bool operator==(const RGB& o) const { return r == o.r && g == o.g && b == o.b; } };

// ---------------------------------------------------------------- the world (world.cpp)

enum Block : uint8_t { air, grass, moss, dirt, stone, ore, wood, leaves, pine, brick, plank, glass, sand, snow, path, cloth, words, lamp, cloud, water, kBlocks };
int blockOf(const std::string& name);                       // -1 for none
const char* blockName(int b);

struct Label { Vec at; std::string text; };

struct World {
    int X {0}, Y {0}, Z {0};
    int sea {-1};                                           // water to the horizon, its top at this height; -1 is none
    std::vector<uint8_t> grid;
    std::vector<Vec> lamps;
    std::vector<Label> labels;
    std::string text;                                       // what the blocks called words say
    std::vector<std::string> lines;                         // how it was made
    std::string name;

    uint8_t at(int x, int y, int z) const { return x < 0 || y < 0 || z < 0 || x >= X || y >= Y || z >= Z ? (uint8_t)air : grid[((size_t)z * Y + y) * X + x]; }
    void set(int x, int y, int z, int b) { if (x >= 0 && y >= 0 && z >= 0 && x < X && y < Y && z < Z) grid[((size_t)z * Y + y) * X + x] = (uint8_t)b; }
    int top(int x, int y) const;                            // the height of the ground there: trees and clouds are not ground
    float stand(float x, float y, float z) const;           // where feet come down for somebody who is at z
    std::string add(const std::string& line);               // "" or what is wrong with it; a line with something wrong changes nothing
    std::string load(const std::string& text);              // a whole world, a line each; # begins a remark
    bool take(int n);                                       // the nth line out, and the rest played again
};

std::vector<std::string> pieceNames();
std::string pieceHelp(const std::string& name);             // the words it takes
std::vector<std::string> worldNames();                      // the ones that come with the desk
const char* worldText(const std::string& name);             // nullptr for none

// ---------------------------------------------------------------- the picture (picture.cpp)

struct Camera {                                             // looks at a point from dist away; angles in degrees
    Vec at {}; float yaw {0}, pitch {25}, dist {40}, fov {45};    // yaw 0 looks north (away), 90 east
    Vec eye() const;
};

struct Being { std::string who; Vec at; bool lamp {false}, walking {false}, talking {false}; float beat {0}; };

enum class Mode { mono, cga, ega, ega64, vga };
bool modeOf(const std::string& name, Mode& out);
const char* modeName(Mode m);

struct Cell { char g[5] {' ', 0}; uint8_t ink {0}, paper {0}; };
struct Seen { bool shown {false}; int x {0}, y {0}, h {0}; float hidden {1}; };        // where a being's head is in the picture

struct Picture {
    int W {0}, H {0};
    std::vector<Cell> cells;
    std::vector<RGB> colours;                               // of ink and paper; never more than the mode had
    std::map<std::string, Seen> seen;
    bool inside {false};                                    // the camera is in a block
};

struct Look { Mode mode {Mode::vga}; float hour {15}; double seconds {0}; RGB ink {255, 176, 0}; bool lines {true}; float haze {120}; };

class Painter {
public:
    void paint(Picture& out, int W, int H, const World& w, const Camera& c, const Look& look, const std::vector<Being>& beings);
private:
    struct Mix { uint8_t a {0}, b {0}, shade {0}, solid {0}; };    // paper a, ink b, glyph 0..3; and the nearest single colour
    void colours(const World& w, const Look& look);
    std::array<RGB, 256> full {};
    std::array<Mix, 256> way {};
    std::array<std::array<uint8_t, 256>, 4> haze {};
    std::vector<RGB> own;
    float hour {-1};
    Mode mode {Mode::vga};
    RGB ink {0, 0, 0};
    int turn {-1};
    std::string made;
};

}  // namespace land

#endif
