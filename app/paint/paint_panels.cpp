#include "paint_panels.h"

#include <cctype>
#include <cstring>

void TPaintPanel::line(int y, const char* text, TColorAttr colour) {
    TDrawBuffer b;
    b.moveChar(0, ' ', colour, size.x);
    b.moveStr(1, text, colour);
    writeLine(0, y, size.x, 1, b);
}

// The tools, in the order of PaintTool; the first letter picks one.
static const char* const kTools[] = {"P Pencil", "E Eraser", "L Line", "R Rect", "T Text"};

TPaintToolPanel::TPaintToolPanel(const TRect& r, TPaintCanvasView* canvas) : TPaintPanel(r, canvas) {
    options |= ofFramed | ofSelectable;
    eventMask |= evMouseDown | evMouseMove | evKeyboard;
}

void TPaintToolPanel::draw() {
    for (int y = 0; y < size.y; ++y) line(y, "");
    line(0, "Tools");
    for (int i = 0; i < 5; ++i) {
        TDrawBuffer b;
        const TColorAttr plain = 0x07;
        b.moveChar(0, ' ', plain, size.x);
        b.moveStr(1, kTools[i], i == (int)canvas->tool ? plain.reversed() : plain);
        writeLine(0, i + 1, size.x, 1, b);
    }
    line(6, "[Tab] Y-sub, [,] X-sub");
}

void TPaintToolPanel::pick(int tool) {
    canvas->tool = (PaintTool)tool;
    drawView();
    if (canvas->statusView) canvas->statusView->drawView();
}

void TPaintToolPanel::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);
    if (ev.what == evMouseDown) {
        const int row = makeLocal(ev.mouse.where).y - 1;
        if (row >= 0 && row < 5) { pick(row); canvas->select(); }
        clearEvent(ev);
    } else if (ev.what == evKeyDown && canvas->tool != PaintTool::Text) {   // the text tool takes every letter
        const int ch = std::toupper(ev.keyDown.charScan.charCode);
        for (int i = 0; i < 5; ++i)
            if (kTools[i][0] == ch) { pick(i); clearEvent(ev); return; }
    }
}

// Sixteen colours, four to a row, each four columns by two rows, below the two inks.
static const int kLeft = 1, kTop = 6, kWide = 4, kTall = 2;

// A blank of a colour, with an ink that would show on it.
static TColorAttr swatch(int colour, bool dark) { return TColorAttr((uint8_t)(colour << 4 | (dark ? 0x0F : 0))); }

TPaintPaletteView::TPaintPaletteView(const TRect& r, TPaintCanvasView* canvas) : TPaintPanel(r, canvas) {
    options |= ofFramed | ofSelectable;
    eventMask |= evMouseDown | evKeyboard;
}

void TPaintPaletteView::draw() {
    line(0, "Palette");
    // The inks, one square over the other: the ink in front, the background behind it.
    const TColorAttr fg = swatch(canvas->getFg(), canvas->getFg() < 8), bg = swatch(canvas->getBg(), canvas->getBg() < 8);
    for (int y = 1; y < kTop; ++y) {
        TDrawBuffer b;
        b.moveChar(0, ' ', 0x07, size.x);
        if (y <= 3) b.moveChar(1, ' ', fg, 3);
        if (y == 2 || y == 3) b.moveChar(4, ' ', bg, 2);
        if (y == 4) b.moveChar(3, ' ', bg, 3);
        if (y == 1) b.moveStr(5, "FG", 0x07);
        if (y == 4) b.moveStr(7, "BG", 0x07);
        writeLine(0, y, size.x, 1, b);
    }
    for (int y = 0; y < 4 * kTall; ++y) {
        TDrawBuffer b;
        b.moveChar(0, ' ', 0x07, size.x);
        for (int c = 0; c < 4; ++c) b.moveChar(kLeft + c * kWide, ' ', swatch(y / kTall * 4 + c, 0x157 >> (y / kTall * 4 + c) & 1), kWide);
        writeLine(0, kTop + y, size.x, 1, b);
    }
    const int hint = kTop + 4 * kTall + 1;
    for (int y = hint - 1; y < size.y; ++y) line(y, y == hint ? "Left:FG Right:BG" : "");
}

void TPaintPaletteView::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);
    if (ev.what != evMouseDown) return;
    const TPoint p = makeLocal(ev.mouse.where);
    const int c = (p.x - kLeft) / kWide, r = (p.y - kTop) / kTall;
    if (p.x >= kLeft && p.y >= kTop && c < 4 && r < 4) {
        if (ev.mouse.buttons & mbRightButton) canvas->setBg(r * 4 + c);
        else canvas->setFg(r * 4 + c);
        canvas->drawView();
        drawView();
    }
    clearEvent(ev);
}

void TPaintStatusView::draw() {
    const int x = canvas->getXSub(), y = canvas->getYSub();
    std::string mode = "F";
    switch (canvas->getPixelMode()) {
        case PixelMode::Full:    break;
        case PixelMode::HalfY:   mode = y ? "HY:L" : "HY:U"; break;
        case PixelMode::HalfX:   mode = x ? "HX:R" : "HX:L"; break;
        case PixelMode::Quarter: mode = "Q:" + std::to_string(x) + std::to_string(y); break;
        case PixelMode::Text:    mode = "TXT"; break;
    }
    line(0, ("x:" + std::to_string(canvas->getX()) + " y:" + std::to_string(canvas->getY()) + " mode:" + mode +
             " tool:" + "PELRT"[(int)canvas->tool] + " FG:" + std::to_string(canvas->getFg()) +
             " BG:" + std::to_string(canvas->getBg())).c_str(), 0x70);
}
