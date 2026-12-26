#include "desk_clock.h"
#include "game_of_life_view.h"

#include <random>

TGameOfLifeView::TGameOfLifeView(const TRect& bounds) : TArtView(bounds, "life", 400) {
    options &= ~ofSelectable;
    seed();
}

// 12% alive keeps patterns going longest.
void TGameOfLifeView::seed() {
    std::mt19937 gen(ww::dice());
    std::uniform_real_distribution<> chance(0.0, 1.0);
    gridW = std::max(0, size.x);
    gridH = std::max(0, size.y);
    frame = 0;
    alive.resize((size_t)gridW * gridH);
    for (auto& cell : alive) cell = chance(gen) < 0.12f;
}

void TGameOfLifeView::step() {
    std::vector<uchar> next(alive.size());
    for (int y = 0; y < gridH; ++y)
        for (int x = 0; x < gridW; ++x) {
            const bool on = alive[y * gridW + x];
            int neighbours = -on;
            for (int dy = gridH - 1; dy <= gridH + 1; ++dy)
                for (int dx = gridW - 1; dx <= gridW + 1; ++dx)
                    neighbours += alive[(y + dy) % gridH * gridW + (x + dx) % gridW];
            next[y * gridW + x] = neighbours == 3 || (on && neighbours == 2);
        }
    alive.swap(next);
    ++frame;
}

void TGameOfLifeView::draw() {
    if (size.x <= 0 || size.y <= 0) return;
    if (gridW != size.x || gridH != size.y) seed();
    std::vector<TScreenCell> row(gridW);
    for (int y = 0; y < gridH; ++y) {
        for (int x = 0; x < gridW; ++x)
            row[x] = alive[y * gridW + x] ? TScreenCell('\xDB', TColorAttr(0x0F)) : TScreenCell('\xB0', TColorAttr(0x08));
        writeLine(0, y, gridW, 1, row.data());
    }
}

void TGameOfLifeView::handleEvent(TEvent& ev) {
    TArtView::handleEvent(ev);
    if (ev.what != evMouseDown) return;
    seed();
    drawView();
    clearEvent(ev);
}

std::string TGameOfLifeView::describeState() const {
    return "Game of Life at generation " + std::to_string(frame) + ": " + std::to_string(std::count(alive.begin(), alive.end(), 1)) +
           " cells alive on a " + std::to_string(gridW) + "x" + std::to_string(gridH) + " grid" + running();
}

TWindow* createGameOfLifeWindow(const TRect& bounds) { return artWindow<TGameOfLifeView>(bounds, "Game of Life"); }
