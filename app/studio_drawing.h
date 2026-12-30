// What Contour Studio and the Generative Lab draw: a picture that comes in frames, worked out inside the desk, so the terminal
// and the browser run the same code. The same seed gives the same picture. No Turbo Vision here: tests/studios builds it alone.
#ifndef WW_STUDIO_DRAWING_H
#define WW_STUDIO_DRAWING_H

#include <memory>
#include <string>
#include <vector>

struct GenStamp {
    std::string path;
    int x, y;
    bool locked;                // the rules leave it alone
};

namespace ww {

class Drawing {
public:
    virtual ~Drawing() = default;
    virtual bool next() = 0;            // makes the next frame; false when there is no more
    std::vector<std::string> lines;
    std::string status;                 // about the frame
    std::string error;                  // why nothing can be drawn
    int waitMs {0};                     // from this frame to the next
};

// Maps of made-up land. terrain 0-6: archipelago, saddle pass, ridge valley, caldera, lone peak, meadow, twin peaks.
// mode 0-3: chaos, order, order-spread, hybrid; order is the hybrid's share of grids, 0 to 1.
struct ContourPlan {
    int width, height, seed, terrain, levels;
    bool grow, triptych;
    int mode;
    double order;
};
std::unique_ptr<Drawing> contourMap(const ContourPlan& plan);

// Rules that grow a picture. canvas: the first stamp is the grid, and the rules work on the drawing itself.
struct GrowthPlan {
    int width, height, seed;
    std::string preset;                 // one of the lab's names, or random
    int maxTicks;
    std::vector<GenStamp> stamps;
    bool canvas;
    std::string snapshot;               // a file for the seed and the rules, written at the end; "" for none
};
std::unique_ptr<Drawing> growth(const GrowthPlan& plan);

} // namespace ww

#endif // WW_STUDIO_DRAWING_H
