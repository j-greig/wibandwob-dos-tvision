#define Uses_TKeys
#include "quadra_view.h"

#include <cctype>

using art::ink;

namespace {

// Each piece, each quarter turn, its four cells in a 4x4 box.
const int kShapes[7][4][4][2] = {
    // I
    {{{0,1},{1,1},{2,1},{3,1}},
     {{2,0},{2,1},{2,2},{2,3}},
     {{0,2},{1,2},{2,2},{3,2}},
     {{1,0},{1,1},{1,2},{1,3}}},
    // O
    {{{1,0},{2,0},{1,1},{2,1}},
     {{1,0},{2,0},{1,1},{2,1}},
     {{1,0},{2,0},{1,1},{2,1}},
     {{1,0},{2,0},{1,1},{2,1}}},
    // T
    {{{1,0},{0,1},{1,1},{2,1}},
     {{1,0},{1,1},{2,1},{1,2}},
     {{0,1},{1,1},{2,1},{1,2}},
     {{1,0},{0,1},{1,1},{1,2}}},
    // S
    {{{1,0},{2,0},{0,1},{1,1}},
     {{1,0},{1,1},{2,1},{2,2}},
     {{1,1},{2,1},{0,2},{1,2}},
     {{0,0},{0,1},{1,1},{1,2}}},
    // Z
    {{{0,0},{1,0},{1,1},{2,1}},
     {{2,0},{1,1},{2,1},{1,2}},
     {{0,1},{1,1},{1,2},{2,2}},
     {{1,0},{0,1},{1,1},{0,2}}},
    // J
    {{{0,0},{0,1},{1,1},{2,1}},
     {{1,0},{2,0},{1,1},{1,2}},
     {{0,1},{1,1},{2,1},{2,2}},
     {{1,0},{1,1},{0,2},{1,2}}},
    // L
    {{{2,0},{0,1},{1,1},{2,1}},
     {{1,0},{1,1},{1,2},{2,2}},
     {{0,1},{1,1},{2,1},{0,2}},
     {{0,0},{1,0},{1,1},{1,2}}},
};

const TColorAttr kPieces[7] = {ink(0x00FFFF, 0), ink(0xFFFF00, 0), ink(0xAA00FF, 0), ink(0x00FF00, 0),
                               ink(0xFF0000, 0), ink(0x0000FF, 0xFFFFFF), ink(0xFFAA00, 0)};
const TColorAttr kBoard = ink(0x181818, 0x303030), kBorder = ink(0, 0x606060), kHud = ink(0, 0xAAAAAA);
const TColorAttr kGhost = ink(0x303030, 0x505050), kTitle = ink(0, 0xFFFF00), kOver = ink(0xFF0000, 0xFFFFFF);

} // namespace

TQuadraView::TQuadraView(const TRect& bounds) : TArtView(bounds, "quadra", 500) {
    options |= ofFirstClick;
    newGame();
}

std::array<TQuadraView::Cell, 4> TQuadraView::Piece::cells() const {
    std::array<Cell, 4> out;
    for (int i = 0; i < 4; ++i) out[i] = {x + kShapes[type][rotation][i][0], y + kShapes[type][rotation][i][1]};
    return out;
}

void TQuadraView::newGame() {
    board = {};
    score = lines = chain = 0;
    level = 1;
    gameOver = paused = false;
    bag.clear();
    next = {nextFromBag(), 0, 0, 0};
    spawnPiece();
}

int TQuadraView::nextFromBag() {
    if (bag.empty()) {
        for (int i = 0; i < 7; ++i) bag.push_back(i);
        std::shuffle(bag.begin(), bag.end(), rng);
    }
    int type = bag.back();
    bag.pop_back();
    return type;
}

void TQuadraView::spawnPiece() {
    current = {next.type, 0, BOARD_W / 2 - 2, -1};
    next.type = nextFromBag();
    if (collides(current)) {
        gameOver = true;
        stop();
    }
}

bool TQuadraView::collides(const Piece& p) const {
    for (Cell c : p.cells())
        if (c.x < 0 || c.x >= BOARD_W || c.y >= BOARD_H || (c.y >= 0 && board[c.y][c.x])) return true;
    return false;
}

// A turn that does not fit is tried one cell to the left, then one to the right.
bool TQuadraView::tryMove(int dx, int dy, int turn) {
    for (int kick : {0, -1, 1}) {
        Piece p = current;
        p.x += dx + kick;
        p.y += dy;
        p.rotation = (p.rotation + turn + 4) % 4;
        if (!collides(p)) { current = p; return true; }
        if (!turn) break;
    }
    return false;
}

void TQuadraView::lockPiece() {
    for (Cell c : current.cells())
        if (c.y >= 0) board[c.y][c.x] = (uchar)(current.type + 1);
    chain = 0;
    if (int cleared = clearLines()) {
        for (settle(); int extra = clearLines(); settle()) {
            ++chain;
            cleared += extra;
        }
        static const int points[] = {100, 300, 500, 800};
        score += points[std::min(cleared, 4) - 1] * level * (1 + chain);
        lines += cleared;
        level = 1 + lines / 10;
        stop();       // a new period
        start();
    }
    spawnPiece();
}

int TQuadraView::clearLines() {
    int cleared = 0;
    for (int y = BOARD_H - 1; y >= 0; --y) {
        if (std::find(board[y].begin(), board[y].end(), 0) != board[y].end()) continue;
        std::copy_backward(board.begin(), board.begin() + y, board.begin() + y + 1);
        board[0].fill(0);
        ++cleared;
        ++y;          // the row that came down may be full too
    }
    return cleared;
}

// Every cell falls until it lands.
void TQuadraView::settle() {
    for (int x = 0; x < BOARD_W; ++x)
        for (int y = BOARD_H - 1, to = y; y >= 0; --y)
            if (board[y][x]) std::swap(board[to--][x], board[y][x]);
}

void TQuadraView::step() {
    if (!gameOver && !paused && !tryMove(0, 1)) lockPiece();
}

void TQuadraView::draw() {
    art::Canvas c(*this, ink(0x101010, 0x101010));
    const int boardW = BOARD_W * 2 + 2, boardH = BOARD_H + 2;
    const int left = std::max(0, (c.w - boardW - 16) / 2), top = std::max(0, (c.h - boardH) / 2);
    // A cell is two columns, drawn only when both fit.
    auto block = [&](int x, int y, const char* s, TColorAttr a) { if (x + 1 < c.w) c.text(x, y, s, a); };
    auto piece = [&](const Piece& p, TColorAttr a) {
        for (Cell cell : p.cells()) if (cell.y >= 0) block(left + 1 + cell.x * 2, top + 1 + cell.y, "[]", a);
    };

    c.box(left, top, boardW, boardH, kBorder);
    for (int y = 0; y < BOARD_H; ++y)
        for (int x = 0; x < BOARD_W; ++x) {
            uchar v = board[y][x];
            block(left + 1 + x * 2, top + 1 + y, v ? "[]" : ". ", v ? kPieces[v - 1] : kBoard);
        }
    if (!gameOver) {
        Piece ghost = current;               // where it would land
        while (!collides(ghost)) ++ghost.y;
        --ghost.y;
        if (!paused) piece(ghost, kGhost);
        piece(current, kPieces[current.type]);
    }

    const int hud = left + boardW + 2;
    if (hud + 14 < c.w) {
        c.text(hud, top + 1, "Q U A D R A", kTitle);
        c.text(hud, top + 3, "Score: " + std::to_string(score), kHud);
        c.text(hud, top + 4, "Lines: " + std::to_string(lines), kHud);
        c.text(hud, top + 5, "Level: " + std::to_string(level), kHud);
        c.text(hud, top + 7, "Next:", kHud);
        for (Cell cell : next.cells()) block(hud + cell.x * 2, top + 8 + cell.y, "[]", kPieces[next.type]);
        if (chain) c.text(hud, top + 13, "Chain x" + std::to_string(chain) + "!", kTitle);
        c.text(hud, top + 15, "Arrows/ZX/Space", kBorder);
        c.text(hud, top + 16, "P=Pause R=Reset", kBorder);
    }
    const int middle = top + boardH / 2;
    if (gameOver) {
        c.centre(left, boardW, middle, " GAME OVER ", kOver);
        c.centre(left, boardW, middle + 1, " Press R ", kOver);
    } else if (paused) {
        c.centre(left, boardW, middle, " PAUSED ", kTitle);
    }
    c.show();
}

bool TQuadraView::press(const KeyDownEvent& k) {
    const int ch = std::tolower(k.charScan.charCode);
    if (ch == 'p' && !gameOver) {
        paused = !paused;
        if (paused) stop(); else start();
        return true;
    }
    if (paused) return false;
    if (ch == 'r') {
        newGame();
        stop();
        start();
        return true;
    }
    if (gameOver) return false;
    if (k.keyCode == kbLeft) tryMove(-1, 0);
    else if (k.keyCode == kbRight) tryMove(1, 0);
    else if (k.keyCode == kbDown) tryMove(0, 1);
    else if (k.keyCode == kbUp || ch == 'x') tryMove(0, 0, 1);
    else if (ch == 'z') tryMove(0, 0, -1);
    else if (ch == ' ') { while (tryMove(0, 1)) {} lockPiece(); }
    else return false;
    return true;
}

std::string TQuadraView::describeState() const {
    return std::string("Quadra falling-block game, ") + (gameOver ? "game over" : paused ? "paused" : "playing") + ": score " +
           std::to_string(score) + ", " + std::to_string(lines) + " lines, level " + std::to_string(level);
}

TWindow* createQuadraWindow(const TRect& bounds) { return artWindow<TQuadraView>(bounds, "Quadra"); }
