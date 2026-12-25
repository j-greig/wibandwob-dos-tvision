#define Uses_TKeys
#include "snake_view.h"

#include <cctype>

using art::ink;

namespace {

const TColorAttr kHead = ink(0x00FF00, 0x002000), kDead = ink(0xFF0000, 0xFFFFFF), kPaused = ink(0x000080, 0xFFFFFF);
const TColorAttr kFood[] = {ink(0xFF3030, 0x400000), ink(0xFFFF00, 0x404000)};
const TColorAttr kWall = ink(0x404040, 0x808080), kFloor = ink(0x0A0A0A, 0x1A1A1A), kBlank = ink(0x080808, 0x080808);
const TColorAttr kHud = ink(0x000000, 0xAAAAAA), kTitle = ink(0x000000, 0x00FF00);

// Bright green behind the head, fading to dark green at the tail.
TColorAttr bodyColour(int index, int length) {
    float t = length <= 1 ? 0.0f : (float)index / (float)(length - 1);
    int fade = (int)(t * 0x10);
    return TColorAttr(TColorRGB(fade, (int)(0xFF - t * 0xA0), fade), TColorRGB(0));
}

} // namespace

TSnakeView::TSnakeView(const TRect& bounds) : TArtView(bounds, "snake", 120) {
    options |= ofFirstClick;
    newGame();
}

void TSnakeView::newGame() {
    body.clear();
    int cx = std::max(4, boardW() / 2), cy = std::max(2, boardH() / 2);
    for (int i = 3; i >= 0; --i) body.push_back({cx - i, cy});
    dir = nextDir = Right;
    gameOver = paused = false;
    score = eaten = frame = 0;
    spawnFood();
}

void TSnakeView::spawnFood() {
    int attempts = 0;
    do {
        std::uniform_int_distribution<int> x(1, std::max(1, boardW() - 2)), y(1, std::max(1, boardH() - 2));
        food.x = x(rng);
        food.y = y(rng);
    } while (std::find(body.begin(), body.end(), food) != body.end() && ++attempts < 1000);
}

void TSnakeView::die() {
    gameOver = true;
    highScore = std::max(highScore, score);
    stop();
}

void TSnakeView::step() {
    if (gameOver || paused) return;
    ++frame;
    dir = nextDir;
    static const Pos moves[] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
    const Pos head {body.front().x + moves[dir].x, body.front().y + moves[dir].y};
    if (head.x <= 0 || head.x >= boardW() - 1 || head.y <= 0 || head.y >= boardH() - 1) return die();
    if (std::find(body.begin(), body.end() - 1, head) != body.end() - 1) return die();   // the tail moves out of the way

    body.push_front(head);
    if (head == food) {
        score += 10 + eaten++;
        spawnFood();
        stop();       // a new period
        start();
    } else {
        body.pop_back();
    }
}

void TSnakeView::draw() {
    art::Canvas c(*this, kBlank);
    const int bw = boardW(), bh = boardH(), length = (int)body.size();
    auto onBoard = [&](Pos p, char ch, TColorAttr a) { if (p.x < bw) c.put(p.x, p.y, ch, a); };

    if (bw > 0) {
        for (int y = 1; y < bh - 1; ++y) c.row(1, y, bw - 2, '.', kFloor);
        c.box(0, 0, bw, bh, kWall);
    }
    bool sparkle = frame / 3 % 2 == 0;
    onBoard(food, sparkle ? '*' : 'o', kFood[!sparkle]);
    for (int i = length - 1; i > 0; --i) {
        char ch = '#';
        if (i < length - 1) {
            bool across = body[i - 1].y == body[i].y && body[i + 1].y == body[i].y;
            bool down = body[i - 1].x == body[i].x && body[i + 1].x == body[i].x;
            ch = across ? '=' : down ? '#' : '+';
        }
        onBoard(body[i], ch, gameOver ? kDead : bodyColour(i, length));
    }
    onBoard(body.front(), "^v<>"[dir], gameOver ? kDead : kHead);

    const int hud = bw + 1;
    if (hud + 14 <= c.w) {
        c.text(hud, 1, " S N A K E ", kTitle);
        c.text(hud, 3, " Score: " + std::to_string(score), kHud);
        c.text(hud, 4, " Best:  " + std::to_string(highScore), kHud);
        c.text(hud, 5, " Length: " + std::to_string(length), kHud);
        c.text(hud, 6, " Eaten: " + std::to_string(eaten), kHud);
        c.text(hud, 7, " Speed: " + std::to_string(period()) + "ms", kHud);
        c.text(hud, 9, " Arrows: Move", kWall);
        c.text(hud, 10, " P: Pause", kWall);
        c.text(hud, 11, " R: Restart", kWall);
    }
    if (gameOver) {
        c.centre(0, bw, bh / 2, " GAME OVER ", kDead);
        c.centre(0, bw, bh / 2 + 1, " Score: " + std::to_string(score) + " ", kDead);
        c.centre(0, bw, bh / 2 + 2, " Press R ", kDead);
    } else if (paused) {
        c.centre(0, bw, bh / 2, " PAUSED ", kPaused);
    }
    c.show();
}

bool TSnakeView::press(const KeyDownEvent& k) {
    const int ch = std::tolower(k.charScan.charCode);
    if (ch == 'r') {
        newGame();
        stop();
        start();
        return true;
    }
    if (gameOver) return false;
    if (ch == 'p') {
        paused = !paused;
        if (paused) stop(); else start();
        return true;
    }
    if (paused) return false;
    static const ushort arrows[] = {kbUp, kbDown, kbLeft, kbRight};
    for (int d = Up; d <= Right; ++d)
        if ((k.keyCode == arrows[d] || ch == "wsad"[d]) && dir != (d ^ 1)) {   // no turning back on itself
            nextDir = (Dir)d;
            return true;
        }
    return false;
}

// The board is as big as the window, so a new size is a new game.
void TSnakeView::changeBounds(const TRect& bounds) {
    TView::changeBounds(bounds);
    newGame();
    drawView();
}

std::string TSnakeView::describeState() const {
    return std::string("Snake game, ") + (gameOver ? "game over" : paused ? "paused" : "playing") + ": length " +
           std::to_string(body.size()) + ", score " + std::to_string(score) + " (high " + std::to_string(highScore) + "), " +
           std::to_string(eaten) + " eaten";
}

TWindow* createSnakeWindow(const TRect& bounds) { return artWindow<TSnakeView>(bounds, "Snake"); }
