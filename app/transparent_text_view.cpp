#define Uses_TKeys
#include "transparent_text_view.h"

#include "core/files.h"
#include "text_wrap.h"

TTransparentTextView::TTransparentTextView(const TRect& bounds, TScrollBar* bar, const std::string& filePath)
    : TScroller(bounds, nullptr, bar), fileName(filePath) {
    growMode = gfGrowHiX | gfGrowHiY;
    options |= ofSelectable;
    if (!ww::readLines(filePath, fileLines)) fileLines = {"Error: Could not open file", filePath};
    if (fileLines.empty()) fileLines.push_back("");
    wrap();
}

void TTransparentTextView::wrap() {
    shown.clear();
    for (const auto& line : fileLines)
        for (auto& s : wrapText(line, size.x > 0 ? size.x : 80)) shown.push_back(std::move(s));
    setLimit(size.x, (int)shown.size());
    if (vScrollBar) vScrollBar->drawView();
}

void TTransparentTextView::changeBounds(const TRect& bounds) {
    TScroller::changeBounds(bounds);
    wrap();
}

void TTransparentTextView::draw() {
    TColorAttr colour;
    char fill = ' ';
    if (!ww::contentAttr(this, 15, colour)) {      // neither a window colour (API) nor the EGA theme's: see-through
        TBackground* bg = TProgram::deskTop ? TProgram::deskTop->background : nullptr;
        colour = bg ? bg->getColor(0x01) : TAttrPair(TColorAttr(TColor {}, TColor {}));
        if (bg) fill = bg->pattern;
    }
    for (int y = 0; y < size.y; ++y) {
        TDrawBuffer b;
        b.moveChar(0, fill, colour, size.x);
        if (delta.y + y < (int)shown.size()) b.moveStr(0, shown[delta.y + y], colour);
        writeLine(0, y, size.x, 1, b);
    }
}

void TTransparentTextView::handleEvent(TEvent& event) {
    TScroller::handleEvent(event);
    if (event.what != evKeyDown) return;
    int y = delta.y;
    switch (event.keyDown.keyCode) {
        case kbUp:   --y; break;
        case kbDown: ++y; break;
        case kbPgUp: y -= size.y; break;
        case kbPgDn: y += size.y; break;
        case kbHome: y = 0; break;
        case kbEnd:  y = std::max(0, (int)shown.size() - size.y); break;
        case kbLeft: case kbRight: break;
        default: return;
    }
    scrollTo(delta.x, y);
    clearEvent(event);
}

std::string TTransparentTextView::describeState() const {
    return "text view of " + fileName + ", " + std::to_string(fileLines.size()) + " lines, word wrap on" +
           ", scrolled to line " + std::to_string(delta.y + 1);
}
bool TTransparentTextView::describeText(std::vector<std::string>& out) const {
    out = fileLines;
    return true;
}

TTransparentTextWindow::TTransparentTextWindow(const TRect& bounds, const std::string& title, const std::string& filePath)
    : TWindowInit(&TWindow::initFrame), TTileWindow(bounds, title.c_str()) {
    TRect r = inside();
    TScrollBar* bar = sideBar(r);
    insert(textView = new TTransparentTextView(r, bar, filePath));
}
