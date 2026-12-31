#include "pattern_windows.h"

#define Uses_TDrawBuffer
#define Uses_TFrame
#define Uses_TRect
#define Uses_TView
#include <tvision/tv.h>

#include "gradient.h"
#include "notitle_frame.h"
#include "test_pattern.h"

bool USE_CONTINUOUS_PATTERN = true;

static TFrame* untitledFrame(TRect r) { return new TNoTitleFrame(r); }

static std::string sizeText(const TWindow& w) { return std::to_string(w.size.x - 2) + "x" + std::to_string(w.size.y - 2); }

static TRect inside(const TWindow& w)
{
    TRect r = w.getExtent();
    r.grow(-1, -1);
    return r;
}

class TTestPatternView : public TView
{
public:
    TTestPatternView(const TRect& bounds) : TView(bounds)
    {
        options |= ofFramed;
        growMode = gfGrowHiX | gfGrowHiY;
    }

    void draw() override
    {
        TDrawBuffer b;
        const int height = TTestPattern::getPatternHeight();
        for (int y = 0; y < size.y; y++) {
            int offset = USE_CONTINUOUS_PATTERN ? (y / height) * size.x : 0;
            TTestPattern::drawPatternRow(b, y % height, size.x, offset);
            writeLine(0, y, size.x, 1, b);
        }
    }
};

TTestPatternWindow::TTestPatternWindow(const TRect& bounds) :
    TWindowInit(&untitledFrame),
    TWindow(bounds, nullptr, wnNoNumber)
{
    options |= ofTileable;
    insert(new TTestPatternView(inside(*this)));
}

std::string TTestPatternWindow::describeState() const
{
    return "still test pattern of colour bars, " + sizeText(*this);
}

static const char* const kKinds[] = {"horizontal", "vertical", "radial", "diagonal"};

const char* TGradientWindow::kindName(GradientType type) { return kKinds[type]; }

TGradientWindow::GradientType TGradientWindow::kindOf(const std::string& name)
{
    for (int i = gtHorizontal; i <= gtDiagonal; ++i)
        if (name == kKinds[i]) return GradientType(i);
    return gtHorizontal;
}

static TView* gradientView(const TRect& r, TGradientWindow::GradientType type)
{
    switch (type) {
        case TGradientWindow::gtVertical: return new TVerticalGradientView(r);
        case TGradientWindow::gtRadial:   return new TRadialGradientView(r);
        case TGradientWindow::gtDiagonal: return new TDiagonalGradientView(r);
        default:                          return new THorizontalGradientView(r);
    }
}

TGradientWindow::TGradientWindow(const TRect& bounds, GradientType type) :
    TWindowInit(&untitledFrame),
    TWindow(bounds, nullptr, wnNoNumber),
    type_(type)
{
    options |= ofTileable;
    insert(gradientView(inside(*this), type));
}

std::string TGradientWindow::describeState() const
{
    return std::string("still ") + kind() + " colour gradient, " + sizeText(*this);
}
