#define Uses_MsgBox
#include "ascii_image_view.h"

#include "art_view.h"
#include "image_to_text.h"

#include <stdexcept>

class TAsciiImageView : public TView, public ww::Describable {
public:
    TAsciiImageView(const TRect& r, const std::string& path) : TView(r), image(path) {
        growMode = gfGrowHiX | gfGrowHiY;
        options |= ofSelectable;
    }
    std::string describeState() const override {
        static const char* const ramps[] = {"blocks", "unicode", "ascii"};
        return std::string("still image drawn in characters (") + ramps[image.ramp] + "), " + std::to_string(size.x) + "x" +
               std::to_string(size.y) + ", dither " + ww::onOff(image.dither);
    }
    void draw() override {
        if (size.x <= 0 || size.y <= 0) return;
        if (size != drawn) { cells = image.cells(size.x, size.y); drawn = size; }
        for (int y = 0; y < size.y; ++y) {
            TDrawBuffer b;
            for (int x = 0; x < size.x; ++x) {
                const TextImage::Cell& c = cells[(size_t)y * size.x + x];
                b.moveStr(x, c.glyph, TColorAttr(c.colour));
            }
            writeLine(0, y, size.x, 1, b);
        }
    }
    void handleEvent(TEvent& ev) override {
        TView::handleEvent(ev);
        if (ev.what != evKeyDown) return;
        switch (ev.keyDown.keyCode) {
            case '+': case '=': scale(0.9f); break;
            case '-': case '_': scale(1.1f); break;
            case 'g': case 'G': image.ramp = TextImage::Ramp((image.ramp + 1) % 3); break;
            case 'd': case 'D': image.dither = !image.dither; break;
            default: return;
        }
        drawn = {0, 0};
        drawView();
        clearEvent(ev);
    }
private:
    TextImage image;
    std::vector<TextImage::Cell> cells;
    TPoint drawn {0, 0};            // the size the cells are for

    void scale(float by) {
        image.cellWidth = art::clampf(image.cellWidth * by, 0.5f, 2.f);
        image.cellHeight = art::clampf(image.cellHeight * by, 1.f, 3.f);
    }
};

class TAsciiImageWindow : public TTileWindow {
public:
    TAsciiImageWindow(const TRect& bounds, const std::string& path, const std::string& title)
        : TWindowInit(&TWindow::initFrame), TTileWindow(bounds, title.c_str()) { insert(createAsciiImageView(inside(), path)); }
};

TView* createAsciiImageView(const TRect& bounds, const std::string& path) { return new TAsciiImageView(bounds, path); }

TWindow* createAsciiImageWindow(const TRect& bounds, const std::string& path, const std::string& title) {
    return new TAsciiImageWindow(bounds, path, title);
}

TWindow* createAsciiImageWindowFromFile(const TRect& bounds, const std::string& path) {
    try {
        return createAsciiImageWindow(bounds, path, path.substr(path.find_last_of("/\\") + 1));
    } catch (const std::exception& e) {
        messageBox(e.what(), mfError | mfOKButton);
        return nullptr;
    }
}

bool isAsciiImageWindow(TWindow* w) { return dynamic_cast<TAsciiImageWindow*>(w) != nullptr; }
