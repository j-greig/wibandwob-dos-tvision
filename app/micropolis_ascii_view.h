// WibWobCity: the Micropolis engine as a map of letters, with its tools down the right side.
#ifndef MICROPOLIS_ASCII_VIEW_H
#define MICROPOLIS_ASCII_VIEW_H

#include "art_view.h"
#include "micropolis/micropolis_bridge.h"

class TMicropolisAsciiView : public TArtView {
public:
    explicit TMicropolisAsciiView(const TRect& bounds);
    std::string describeState() const override;
    void draw() override;
    void drawTools(TView& panel) const;

protected:
    void step() override;
    void restart() override { follow(0); }
    bool press(const KeyDownEvent& key) override;

private:
    void follow(int margin);            // moves the camera so that it stays on the map, and near the cursor
    void say(const std::string& text) { result = text; resultTicks = 25; }

    MicropolisBridge city;
    int camX {0}, camY {0}, curX {60}, curY {50};
    int tool {5};                       // EditingTool of the engine's tool.h; 5 is TOOL_QUERY
    int speed {1};                      // 0 paused to 4
    int slot {1};                       // the save slot, 1 to 3
    std::string result;                 // what the last tool or save said, shown while resultTicks lasts
    int resultTicks {0};
};

TWindow* createMicropolisAsciiWindow(const TRect& bounds);

#endif // MICROPOLIS_ASCII_VIEW_H
