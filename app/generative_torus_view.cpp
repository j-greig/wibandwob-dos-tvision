// Torus: the turning ring, after a1k0n's donut arithmetic.
#include "art_view.h"
#include "art_windows.h"

using namespace art;

namespace {

const char kShade[] = ".,-~:;=!*#$@"; // 12 levels

const Palette kPalettes[] = {
    { {0.03f,0.04f,0.06f},{0.12f,0.18f,0.28f},{0.24f,0.42f,0.64f},{0.70f,0.84f,0.95f},{0.98f,0.99f,1.00f} }, // deep blue to ice
    { {0.06f,0.03f,0.02f},{0.30f,0.14f,0.06f},{0.70f,0.28f,0.10f},{0.95f,0.60f,0.25f},{1.00f,0.92f,0.70f} }, // amber
    { {0.02f,0.04f,0.02f},{0.08f,0.20f,0.10f},{0.20f,0.46f,0.30f},{0.60f,0.80f,0.65f},{0.95f,0.98f,0.96f} }, // teal green
};

class TGenerativeTorusView : public TArtView {
public:
    explicit TGenerativeTorusView(const TRect& r) : TArtView(r, "torus", 40, 3) {}
    void draw() override;
    void otherwise() override { whole = true; drawView(); }
    std::string describeState() const override;
private:
    bool key(char ch) override;
    void step() override { ++frame; aRot += 0.06f; bRot += 0.035f; }
    void restart() override { frame = 0; aRot = bRot = 0.f; }
    float aRot {0.f}, bRot {0.f};
    float scale {0.1625f};
    bool whole {false};         // all of it in the window, its height as its width
    float yStretch {1.25f}; // a cell is taller than it is wide
};

} // namespace

void TGenerativeTorusView::draw()
{
    int W=size.x, H=size.y; if (W<=0||H<=0) return;
    std::vector<TScreenCell> screen; screen.resize((size_t)W*(size_t)H);
    std::vector<float> zbuf; zbuf.assign((size_t)W*(size_t)H, -1e9f);

    // Pre-clear: dark background
    for (int y=0;y<H;++y){
        for (int x=0;x<W;++x){
            TColorRGB bg(5,5,6); // very dark
            TColorRGB fg(180,180,190);
            screen[(size_t)y*W + x] = TScreenCell(' ', TColorAttr(fg,bg));
        }
    }

    // Donut parameters
    float R1 = 1.0f;   // tube radius
    float R2 = 2.0f;   // center radius
    float K2 = 5.0f;   // distance from viewer

    // Derived projection constant (fit to window height)
    // Global projection scale from member (live-adjustable).
    float K1 = (float)W * K2 * 0.5f * scale;
    if (whole) { yStretch = 0.5f; K1 = std::min((float)W, H / yStretch) * 0.5f * 4 / 3 * 0.88f * (scale / 0.1625f); }     // the rim is 3 from the middle

    // Rotation angles
    float A = aRot, B = bRot;
    float cosA=std::cos(A), sinA=std::sin(A);
    float cosB=std::cos(B), sinB=std::sin(B);

    // Step sizes tuned for speed/quality. Increase for denser donut.
    for (float theta = 0.f; theta < 6.28318f; theta += 0.07f) { // around tube
        float cost = std::cos(theta), sint = std::sin(theta);
        for (float phi = 0.f; phi < 6.28318f; phi += 0.02f) {  // around center
            float cosp = std::cos(phi), sinp = std::sin(phi);

            // 3D coordinates after rotation
            float circlex = R2 + R1 * cost;
            float circley = R1 * sint;

            // Final 3D point (x,y,z)
            float x = circlex * (cosB * cosp + sinA * sinB * sinp) - circley * cosA * sinB;
            float y = circlex * (sinB * cosp - sinA * cosB * sinp) + circley * cosA * cosB;
            float z = cosA * circlex * sinp + circley * sinA;

            float ooz = 1.0f / (z + K2); // 1/z
            int xp = (int)(W / 2 + K1 * ooz * x);
            int yp = (int)(H / 2 + K1 * ooz * y * yStretch);
            if (xp < 0 || xp >= W || yp < 0 || yp >= H) continue;

            // Compute luminance (surface normal dot light)
            float nx = cosp * cost - cosp; // approximate normal components
            float ny = sinp * cost - sinp;
            float nz = sint;
            float L = nx * 0.0f + ny * 1.0f + nz * 0.5f; // light direction biased to y/z
            L = (L + 1.0f) * 0.5f; // map to 0..1
            L = clampf(L);

            size_t idx = (size_t)yp * W + xp;
            if (ooz > zbuf[idx]) {
                zbuf[idx] = ooz;
                int shadeIdx = std::min(11, std::max(0, (int)std::floor(L * 11.999f)));
                char ch = kShade[shadeIdx];

                // Colour by angle and luminance via palette
                float hueT = std::fmod((theta * 0.08f + phi * 0.05f + L * 0.2f), 1.0f);
                if (hueT < 0) hueT += 1.0f;
                RGB c = sample(kPalettes, paletteIndex, hueT);
                TColorRGB fg = rgb(c);
                // Background darker for depth
                TColorRGB bg( (uchar)8, (uchar)8, (uchar)10 );
                screen[idx] = TScreenCell(ch, TColorAttr(fg,bg));
            }
        }
    }

    // Write screen buffer rows
    for (int y=0;y<H;++y) writeLine(0,y,W,1,&screen[(size_t)y*W]);
}

bool TGenerativeTorusView::key(char ch) {
    switch (ch) {
        case '1': scale = 0.10f; break;
        case '2': scale = 0.135f; break;
        case '3': scale = 0.1625f; break;
        case '4': scale = 0.21f; break;
        case '[': scale *= 0.9f; break;
        case ']': scale *= 1.1f; break;
        case '{': yStretch = std::max(0.6f, yStretch - 0.05f); break;
        case '}': yStretch = std::min(2.0f, yStretch + 0.05f); break;
        default: return false;
    }
    return true;
}

std::string TGenerativeTorusView::describeState() const {
    return "spinning torus, palette " + std::to_string(paletteIndex) + ", rotation " + std::to_string((int)(aRot * 57.3f) % 360) +
           " and " + std::to_string((int)(bRot * 57.3f) % 360) + " degrees, frame " + std::to_string(frame) + running();
}

TWindow* createGenerativeTorusWindow(const TRect& bounds) { return artWindow<TGenerativeTorusView>(bounds); }
