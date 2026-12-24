// Verse: a full window of layered waves, coloured by where the wave is.
#include "art_view.h"
#include "art_windows.h"

using namespace art;

namespace {

const Palette kPalettes[] = {
    { {0.05f,0.06f,0.08f}, {0.18f,0.19f,0.22f}, {0.42f,0.28f,0.36f}, {0.82f,0.58f,0.35f}, {0.98f,0.87f,0.65f} }, // dusk to sand
    { {0.02f,0.05f,0.02f}, {0.06f,0.24f,0.15f}, {0.16f,0.45f,0.44f}, {0.44f,0.70f,0.86f}, {0.95f,0.96f,0.98f} }, // forest to sky
    { {0.03f,0.03f,0.07f}, {0.20f,0.10f,0.35f}, {0.55f,0.20f,0.70f}, {0.95f,0.40f,0.80f}, {1.00f,0.95f,1.00f} }, // violet bloom
};

class TGenerativeVerseView : public TArtView {
public:
    explicit TGenerativeVerseView(const TRect& r) : TArtView(r, "verse", 50, 3) {}
    void draw() override;
    std::string describeState() const override;
private:
    bool key(char ch) override;
    enum Mode { mdFlow, mdSwirl, mdWeave };
    Mode mode {mdFlow};
};

} // namespace

void TGenerativeVerseView::draw()
{
    int W = size.x, H = size.y; if (W<=0||H<=0) return;
    std::vector<TScreenCell> line; line.resize((size_t)W);

    // Time parameters
    float t = frame * 0.035f;
    float t2 = frame * 0.021f;
    float cx = (W - 1) * 0.5f, cy = (H - 1) * 0.5f;
    float invW = W ? 1.f / W : 1.f, invH = H ? 1.f / H : 1.f;

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            // Normalised coords around centre
            float u = (x - cx) * invW * 2.f;
            float v = (y - cy) * invH * 2.f;
            float r = std::sqrt(u*u + v*v) + 1e-6f;
            float ang = std::atan2(v, u);

            // Base fields per mode
            float f=0.f;
            switch (mode) {
                case mdFlow:
                    f = 0.55f + 0.45f * std::sin( (u*3.1f + std::sin(v*2.3f + t)) * 1.2f + t );
                    f += 0.25f * std::sin( (v*4.2f + std::cos(u*1.7f - t*1.3f)) * 1.1f - t2 );
                    break;
                case mdSwirl:
                    f = 0.5f + 0.5f * std::sin( (ang*3.5f + r*5.0f) - t*2.0f );
                    f = 0.7f * f + 0.3f * std::sin( r*8.0f - t*1.5f );
                    break;
                case mdWeave:
                    f = 0.5f + 0.5f * ( std::sin(u*6.0f + t*1.8f) * std::cos(v*6.0f - t*1.2f) );
                    f = 0.6f * f + 0.4f * std::sin((u+v)*4.0f + t);
                    break;
            }

            // Add soft noise detail
            float n = fbm(u*3.0f + t*0.6f, v*3.0f - t*0.5f, 3);
            float val = clampf( f*0.75f + n*0.35f );

            // Palette: rotate index slowly
            float hueT = fract(val + std::sin(t*0.23f + r*0.7f)*0.15f + paletteIndex*0.11f);
            RGB c = sample(kPalettes, paletteIndex, hueT);

            // Luma for glyph selection; slight bias to improve contrast
            float light = luma(c);
            char ch = shade( (val*0.6f + light*0.4f) );

            // Map color to TColorRGB 0..255
            TColorRGB fg = rgb(c);
            // Dark background to let colour glow; slight vignette by radius
            float bgk = clampf(0.05f + 0.25f * (r*0.5f));
            TColorRGB bg = dusk(bgk);

            line[(size_t)x] = TScreenCell(ch, TColorAttr(fg, bg));
        }
        writeLine(0, y, W, 1, line.data());
    }
}

bool TGenerativeVerseView::key(char ch) {
    if (ch != 'm' && ch != 'M') return false;
    mode = (Mode)((mode + 1) % 3);
    return true;
}

std::string TGenerativeVerseView::describeState() const {
    static const char* modes[] = {"flow", "swirl", "weave"};
    return std::string("verse field in ") + modes[mode] + " mode, palette " + std::to_string(paletteIndex) + ", frame " +
           std::to_string(frame) + running();
}

TWindow* createGenerativeVerseWindow(const TRect& bounds) { return artWindow<TGenerativeVerseView>(bounds); }
