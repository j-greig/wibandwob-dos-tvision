// The ASCII Grid demo: a face with wide eyes, to see how a terminal lines up what is not ASCII.
#include "art_view.h"

namespace {

const char* const kFace[] = {
    "    ,=''=.   ",
    "  ,'     ',  ",
    " /  👁  👁 \\ ",
    "(     ∆     )",
    " \\   ___   / ",
    "  '. ___ .'  ",
    "    '.,.'    ",
};

// The face stays where it was put, in the middle of the window as it opened.
class TFaceView : public TView {
public:
    TFaceView(const TRect& r) : TView(r), first(size) {
        options |= ofSelectable;
        growMode = gfGrowHiX | gfGrowHiY;
    }
    void draw() override {
        const int top = std::max(0, (first.y - 7) / 2);
        for (int y = 0; y < size.y; ++y) {
            TDrawBuffer b;
            b.moveChar(0, ' ', TColorAttr(0x07), size.x);
            if (y >= top && y < top + 7) {
                const std::string line = kFace[y - top];
                b.moveStr(std::max(0, (first.x - (int)line.size()) / 2), line, TColorAttr(0x07));
            }
            writeLine(0, y, size.x, 1, b);
        }
    }
private:
    const TPoint first;
};

} // namespace

TWindow* createAsciiGridDemoWindow(const TRect& bounds) {
    auto* w = new TWindow(bounds, "ASCII Grid Demo", wnNoNumber);
    w->options |= ofTileable;
    TRect r = w->getExtent();
    r.grow(-1, -1);
    w->insert(new TFaceView(r));
    return w;
}
