// Snake: arrows or WASD steer, P pauses, R starts again.
#ifndef SNAKE_VIEW_H
#define SNAKE_VIEW_H

#include "desk_clock.h"
#include "art_view.h"

#include <deque>
#include <random>

class TSnakeView : public TArtView {
public:
    explicit TSnakeView(const TRect& bounds);
    void draw() override;
    void changeBounds(const TRect& bounds) override;
    std::string describeState() const override;

private:
    enum Dir { Up, Down, Left, Right };          // a direction's opposite is d ^ 1
    struct Pos {
        int x, y;
        bool operator==(const Pos& o) const { return x == o.x && y == o.y; }
    };

    void step() override;
    void restart() override {}                   // coming back into view does not end the game
    bool press(const KeyDownEvent& key) override;
    unsigned period() const override { return (unsigned)std::max(40, (int)periodMs - eaten / 5 * 10); }
    void newGame();
    void spawnFood();
    void die();
    int boardW() const { return size.x - 18; }   // the score is on the right
    int boardH() const { return size.y; }

    std::deque<Pos> body;                        // the head first
    Dir dir {Right}, nextDir {Right};
    Pos food {0, 0};
    bool gameOver {false}, paused {false};
    int score {0}, highScore {0}, eaten {0};
    std::mt19937 rng {ww::dice()};
};

TWindow* createSnakeWindow(const TRect& bounds);

#endif // SNAKE_VIEW_H
