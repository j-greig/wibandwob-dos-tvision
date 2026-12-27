// Blocks: rows of the sixteen colours, sliding against each other.
#include "art_view.h"
#include "art_windows.h"

using namespace art;

namespace {

// 16 classic ANSI-ish foreground colors on black background.
static const TColorAttr kAnsi16[16] = {
    TColorAttr(TColorRGB(0x00,0x00,0x00), TColorRGB(0x00,0x00,0x00)), // Black
    TColorAttr(TColorRGB(0x00,0x00,0x80), TColorRGB(0x00,0x00,0x00)), // Blue
    TColorAttr(TColorRGB(0x00,0x80,0x00), TColorRGB(0x00,0x00,0x00)), // Green
    TColorAttr(TColorRGB(0x00,0x80,0x80), TColorRGB(0x00,0x00,0x00)), // Cyan
    TColorAttr(TColorRGB(0x80,0x00,0x00), TColorRGB(0x00,0x00,0x00)), // Red
    TColorAttr(TColorRGB(0x80,0x00,0x80), TColorRGB(0x00,0x00,0x00)), // Magenta
    TColorAttr(TColorRGB(0x80,0x80,0x00), TColorRGB(0x00,0x00,0x00)), // Yellow (dark)
    TColorAttr(TColorRGB(0xC0,0xC0,0xC0), TColorRGB(0x00,0x00,0x00)), // Light gray
    TColorAttr(TColorRGB(0x80,0x80,0x80), TColorRGB(0x00,0x00,0x00)), // Dark gray
    TColorAttr(TColorRGB(0x00,0x00,0xFF), TColorRGB(0x00,0x00,0x00)), // Light blue
    TColorAttr(TColorRGB(0x00,0xFF,0x00), TColorRGB(0x00,0x00,0x00)), // Light green
    TColorAttr(TColorRGB(0x00,0xFF,0xFF), TColorRGB(0x00,0x00,0x00)), // Light cyan
    TColorAttr(TColorRGB(0xFF,0x00,0x00), TColorRGB(0x00,0x00,0x00)), // Light red
    TColorAttr(TColorRGB(0xFF,0x00,0xFF), TColorRGB(0x00,0x00,0x00)), // Light magenta
    TColorAttr(TColorRGB(0xFF,0xFF,0x00), TColorRGB(0x00,0x00,0x00)), // Yellow
    TColorAttr(TColorRGB(0xFF,0xFF,0xFF), TColorRGB(0x00,0x00,0x00)), // White
};

// Pink, cyan, light red and green: as bright as each other, within a tenth of white.
static const TColorAttr kCalm[4] = {
    TColorAttr(TColorRGB(0xFF,0x55,0xFF), TColorRGB(0x00,0x00,0x00)), TColorAttr(TColorRGB(0x00,0xAA,0xAA), TColorRGB(0x00,0x00,0x00)),
    TColorAttr(TColorRGB(0xFF,0x55,0x55), TColorRGB(0x00,0x00,0x00)), TColorAttr(TColorRGB(0x00,0xAA,0x00), TColorRGB(0x00,0x00,0x00)),
};

class TAnimatedBlocksView : public TArtView {
public:
    explicit TAnimatedBlocksView(const TRect& r) : TArtView(r, "blocks", 42) { options &= ~ofSelectable; }
    void draw() override;
    std::string describeState() const override;
    bool calm {false};                              // colours of one brightness, for a film: nothing flashes
private:
    std::vector<TScreenCell> lineBuf;
};

} // namespace

void TAnimatedBlocksView::draw() {
    const int W = size.x;
    const int H = size.y;
    if (W <= 0 || H <= 0) return;

    // Ensure line buffer fits the current width (avoids TDrawBuffer 132-col cap).
    if ((int)lineBuf.size() < W)
        lineBuf.resize(W);

    // Render H rows; even rows move right, odd rows move left.
    for (int y = 0; y < H; ++y) {
        const bool moveRight = (y % 2 == 0);
        for (int x = 0; x < W; ++x) {
            int shifted = moveRight ? (x + frame) : (x - frame);
            int idx = shifted % 16;
            if (idx < 0) idx += 16;
            lineBuf[x] = TScreenCell('\xDB', calm ? kCalm[idx / 4] : kAnsi16[idx]);
        }
        writeLine(0, y, W, 1, lineBuf.data());
    }
}

std::string TAnimatedBlocksView::describeState() const {
    return std::string(calm ? "calm " : "") + "zigzag blocks animation at phase " + std::to_string(frame) + running();
}

TWindow* createAnimatedBlocksWindow(const TRect& bounds) { return artWindow<TAnimatedBlocksView>(bounds, "Animated Blocks"); }

void calmBlocks(TWindow* w) {
    w->forEach([](TView* v, void*) { if (auto* blocks = dynamic_cast<TAnimatedBlocksView*>(v)) { blocks->calm = true; blocks->drawView(); } }, nullptr);
}
