// Deep Signal: a probe with a cone of sight looks for five signals in the dark, on a tank of fuel.
#ifndef DEEP_SIGNAL_VIEW_H
#define DEEP_SIGNAL_VIEW_H

#include "desk_clock.h"
#include "art_view.h"

#include <deque>
#include <random>

// Asks the app to open a terminal on a find: infoInt 0-4 a signal, 10-12 an anomaly.
extern const ushort cmDeepSignalTerminal;

class TDeepSignalView : public TArtView {
public:
    explicit TDeepSignalView(const TRect& bounds);
    void draw() override;
    void changeBounds(const TRect& bounds) override;
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;

private:
    static constexpr int MAP_W = 80, MAP_H = 40, LOG_LINES = 4;
    enum Tile : uchar { Empty, Star, BrightStar, LargeStar, Nebula, Asteroid, FuelDepot, Signal, Anomaly };
    enum Facing { North, East, South, West };
    enum Tone { Good, Bad, Info, Found };
    struct Cell { Tile tile; char art; uint32_t colour; int scanned; };   // scanned: the turn it was last seen, 0 never
    struct Thing { Tile kind; int x, y, id; bool done; };                 // a signal, a depot or an anomaly
    struct Probe { int x {40}, y {20}, fuel {150}; int facing {East}; };
    struct Message { std::string text; Tone tone; };

    bool press(const KeyDownEvent& key) override;
    void generateMap();
    void asteroids(int x, int y, int count);
    void place(Tile kind, std::initializer_list<TPoint> near);
    static bool onMap(int x, int y) { return x >= 0 && x < MAP_W && y >= 0 && y < MAP_H; }
    Cell& at(int x, int y) { return map[y * MAP_W + x]; }
    const Cell& at(int x, int y) const { return map[y * MAP_W + x]; }
    bool blocked(int x, int y) const { return !onMap(x, y) || at(x, y).tile == Asteroid; }
    int roll(int low, int high) { return std::uniform_int_distribution<int>(low, high)(rng); }

    bool inCone(int x, int y, int range) const;
    void look(int range = kRange);
    void tryMove(int dx, int dy);
    void turnScanner(int by);
    void deepScan();
    void checkDiscoveries();
    void say(const std::string& text, Tone tone);
    void updateCamera();

    static constexpr int kRange = 12, kDeepRange = 20, kTank = 200;
    std::vector<Cell> map;
    std::vector<Thing> things;
    Probe probe;
    int decoded {0}, turn {1};
    bool gameOver {false}, victory {false};
    std::deque<Message> log;                     // the newest last
    int camX {0}, camY {0};
    std::mt19937 rng {ww::dice()};
};

TWindow* createDeepSignalWindow(const TRect& bounds);

#endif // DEEP_SIGNAL_VIEW_H
