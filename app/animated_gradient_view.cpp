// One gradient from blue to magenta and back, sliding sideways.
#include "art_view.h"
#include "art_windows.h"

using namespace art;

namespace {

TColorRGB interpolate(TColorRGB start, TColorRGB end, float t) {
    // Clamp t to [0, 1] range
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    int r = (int)(start.getRed() + (end.getRed() - start.getRed()) * t);
    int g = (int)(start.getGreen() + (end.getGreen() - start.getGreen()) * t);
    int b = (int)(start.getBlue() + (end.getBlue() - start.getBlue()) * t);

    return TColorRGB(r, g, b);
}

class TAnimatedHGradientView : public TArtView {
public:
    explicit TAnimatedHGradientView(const TRect& r) : TArtView(r, "animated_gradient", 100) { options &= ~ofSelectable; }
    void draw() override;
    std::string describeState() const override;
private:
    std::vector<TScreenCell> lineBuf;
};

} // namespace

void TAnimatedHGradientView::draw() {
    const int W = size.x;
    const int H = size.y;
    if (W <= 0 || H <= 0) return;

    // Ensure line buffer fits the current width (avoids TDrawBuffer 132-col cap).
    if ((int)lineBuf.size() < W)
        lineBuf.resize(W);

    const char fillChar = '\xDB';  // Full block character

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            // Horizontal gradient with animation frame offset
            // Colors flow left to right, with frame creating the animation
            float t;
            if (W > 1) {
                // Add frame to create flowing effect, wrap around using modulo
                int animatedX = (x + frame) % (W * 2);  // Double width for smoother flow
                if (animatedX >= W) {
                    animatedX = (W * 2 - 1) - animatedX;  // Bounce back
                }
                t = (float)animatedX / (W - 1);
            } else {
                t = 0.0f;
            }

            TColorRGB color = interpolate(TColorRGB(0x0000FF), TColorRGB(0xFF00FF), t);
            TColorAttr attr(color, color);  // Same fore/back color for solid block

            lineBuf[x] = TScreenCell(fillChar, attr);
        }
        writeLine(0, y, W, 1, lineBuf.data());
    }
}

std::string TAnimatedHGradientView::describeState() const {
    return "animated horizontal colour gradient at phase " + std::to_string(frame) + running();
}

TWindow* createAnimatedGradientWindow(const TRect& bounds) { return artWindow<TAnimatedHGradientView>(bounds, "Animated Gradient"); }
