// Orbit: ripples from three moving points, crossing.
#include "art_view.h"
#include "art_windows.h"

using namespace art;

namespace {

const Palette kPalettes[] = {
    { {0.05f,0.03f,0.02f}, {0.35f,0.15f,0.05f}, {0.80f,0.30f,0.10f}, {0.98f,0.65f,0.25f}, {1.00f,0.92f,0.70f} },
    { {0.01f,0.03f,0.05f}, {0.08f,0.20f,0.35f}, {0.15f,0.45f,0.70f}, {0.50f,0.80f,0.95f}, {0.92f,0.98f,1.00f} },
    { {0.04f,0.04f,0.04f}, {0.20f,0.20f,0.22f}, {0.45f,0.45f,0.50f}, {0.75f,0.75f,0.78f}, {0.95f,0.95f,0.96f} },
};

class TGenerativeOrbitView : public TArtView {
public:
    explicit TGenerativeOrbitView(const TRect& r) : TArtView(r, "orbit", 50, 3) {}
    void draw() override;
    std::string describeState() const override;
};

} // namespace

void TGenerativeOrbitView::draw()
{
    int W=size.x, H=size.y; if (W<=0||H<=0) return;
    std::vector<TScreenCell> row; row.resize((size_t)W);
    float t = frame * 0.03f;
    float cx = (W-1)*0.5f, cy=(H-1)*0.5f; float invW = W? 1.f/W:1.f, invH = H? 1.f/H:1.f;

    // Three rotating sources
    float R = 0.6f; // normalised radius in view-space
    float a0 = t*0.7f, a1 = t*1.1f + 2.1f, a2 = -t*0.9f + 4.2f;
    float sx0 = std::cos(a0)*R, sy0 = std::sin(a0)*R;
    float sx1 = std::cos(a1)*R*0.7f, sy1 = std::sin(a1)*R*0.7f;
    float sx2 = std::cos(a2)*R*1.2f, sy2 = std::sin(a2)*R*1.2f;

    for (int y=0;y<H;++y){
        for (int x=0;x<W;++x){
            float u = (x - cx)*invW*2.f, v=(y - cy)*invH*2.f;
            float d0 = std::sqrt((u-sx0)*(u-sx0) + (v-sy0)*(v-sy0));
            float d1 = std::sqrt((u-sx1)*(u-sx1) + (v-sy1)*(v-sy1));
            float d2 = std::sqrt((u-sx2)*(u-sx2) + (v-sy2)*(v-sy2));

            // Interference banding + soft radial falloff
            float f = 0.5f + 0.5f*std::sin(10.0f*d0 - t*2.0f)
                    + 0.35f*std::sin(12.0f*d1 + t*1.7f)
                    + 0.25f*std::sin(14.0f*d2 - t*1.2f);
            f = f/1.1f; // normalise
            float fall = std::exp(-2.5f*(u*u+v*v));
            float val = clampf( f*0.6f + fall*0.6f );

            float hueT = fract(val*0.5f + std::sin(t*0.21f + (u*u+v*v)*1.6f)*0.15f);
            RGB c = sample(kPalettes, paletteIndex, hueT);
            float light = luma(c);
            char ch = shade( val*0.65f + light*0.35f );

            TColorRGB fg = rgb(c);
            float bgk = 0.06f + 0.18f*(u*u+v*v);
            TColorRGB bg = dusk(bgk);
            row[(size_t)x] = TScreenCell(ch, TColorAttr(fg,bg));
        }
        writeLine(0,y,W,1,row.data());
    }
}

std::string TGenerativeOrbitView::describeState() const {
    return "orbit field, palette " + std::to_string(paletteIndex) + ", frame " + std::to_string(frame) + running();
}

TWindow* createGenerativeOrbitWindow(const TRect& bounds) { return artWindow<TGenerativeOrbitView>(bounds); }
