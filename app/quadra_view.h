// Quadra: falling blocks. After a line clears every cell above falls on its own, and may clear more.
#ifndef QUADRA_VIEW_H
#define QUADRA_VIEW_H

#include "desk_clock.h"
#include "art_view.h"

#include <array>
#include <random>

class TQuadraView : public TArtView {
public:
    explicit TQuadraView(const TRect& bounds);
    void draw() override;
    std::string describeState() const override;

private:
    static constexpr int BOARD_W = 10, BOARD_H = 20;
    struct Cell { int x, y; };
    struct Piece {
        int type, rotation, x, y;                // x, y: the top left of its 4x4 box
        std::array<Cell, 4> cells() const;
    };

    void step() override;
    void restart() override {}                   // coming back into view does not end the game
    bool press(const KeyDownEvent& key) override;
    unsigned period() const override { return (unsigned)std::max(50, (int)periodMs - (level - 1) * 40); }
    void newGame();
    int nextFromBag();
    void spawnPiece();
    bool tryMove(int dx, int dy, int turn = 0);
    void lockPiece();
    int clearLines();
    void settle();
    bool collides(const Piece& p) const;

    std::array<std::array<uchar, BOARD_W>, BOARD_H> board {};   // 0 is empty, else the piece's type + 1
    Piece current {}, next {};
    bool gameOver {false}, paused {false};
    int score {0}, lines {0}, level {1}, chain {0};
    std::vector<int> bag;                        // the seven pieces, shuffled, dealt from the back
    std::mt19937 rng {ww::dice()};
};

TWindow* createQuadraWindow(const TRect& bounds);

#endif // QUADRA_VIEW_H
