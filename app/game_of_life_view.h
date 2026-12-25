// Conway's Game of Life on a grid that wraps, as big as the window. A click seeds it again.
#ifndef GAME_OF_LIFE_VIEW_H
#define GAME_OF_LIFE_VIEW_H

#include "art_view.h"

class TGameOfLifeView : public TArtView {
public:
    explicit TGameOfLifeView(const TRect& bounds);
    void draw() override;
    void handleEvent(TEvent& ev) override;
    std::string describeState() const override;

private:
    void step() override;
    void restart() override {}      // coming back into view keeps the generation
    bool press(const KeyDownEvent&) override { return false; }
    void seed();

    int gridW {0}, gridH {0};
    std::vector<uchar> alive;       // gridW * gridH, 0 or 1
};

TWindow* createGameOfLifeWindow(const TRect& bounds);

#endif // GAME_OF_LIFE_VIEW_H
