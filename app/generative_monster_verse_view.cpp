// Monster verse: the verse field in emoji, with eyes that settle on its dark spots.
#include "art_view.h"
#include "art_windows.h"

using namespace art;

namespace {

const Palette kPalettes[] = {
    { {0.05f,0.06f,0.08f}, {0.18f,0.19f,0.22f}, {0.42f,0.28f,0.36f}, {0.82f,0.58f,0.35f}, {0.98f,0.87f,0.65f} },
    { {0.02f,0.05f,0.02f}, {0.06f,0.24f,0.15f}, {0.16f,0.45f,0.44f}, {0.44f,0.70f,0.86f}, {0.95f,0.96f,0.98f} },
    { {0.03f,0.03f,0.07f}, {0.20f,0.10f,0.35f}, {0.55f,0.20f,0.70f}, {0.95f,0.40f,0.80f}, {1.00f,0.95f,1.00f} },
};

// Emoji set (subset) and geom/punct
static const char* kMoji[] = { u8"🕳️", u8"👁️", u8"💀", u8"🦴", u8"🕸️", u8"🦇", u8"🔥", u8"⚡" };
static const int kMojiCount = (int)(sizeof(kMoji)/sizeof(kMoji[0]));
static const char* kPunct[] = { ".", ",", "`", "·" };
static const char* kGeom[]  = { u8"∿", u8"◊", u8"│", u8"─", u8"═", u8"╱", u8"╲" };

class TGenerativeMonsterVerseView : public TArtView {
public:
    explicit TGenerativeMonsterVerseView(const TRect& r) : TArtView(r, "monster_verse", 60, 3) {}
    void draw() override;
    std::string describeState() const override;
private:
    bool key(char ch) override;
    enum Mode { mdFlow, mdSwirl, mdWeave };
    Mode mode {mdFlow};
    // Glyph mix knobs
    float whitespaceBias {0.18f}; // slightly more blank by default
    float emojiBias {0.80f};      // more emoji by default
    int headDensity {4};          // larger = sparser head overlays
    bool emojiFlood {false};       // force high emoji presence when true
};

} // namespace

void TGenerativeMonsterVerseView::draw(){
    int W=size.x,H=size.y; if (W<=0||H<=0) return;
    // We build UTF-8 lines and render with moveCStr so emoji display correctly.

    // Verse-like timing
    float t = frame * 0.028f; // slightly slower than Verse
    float t2 = frame * 0.017f;
    float cx=(W-1)*0.5f, cy=(H-1)*0.5f; float invW=W?1.f/W:1.f, invH=H?1.f/H:1.f;

    // The verse field at a point, 0 to 1.
    auto field = [&](float u, float v) {
        float f = 0.f;
        switch (mode) {
            case mdFlow:
                f = 0.55f + 0.45f * std::sin( (u*3.0f + std::sin(v*2.2f + t)) * 1.15f + t );
                f += 0.25f * std::sin( (v*4.0f + std::cos(u*1.6f - t*1.2f)) * 1.05f - t2 );
                break;
            case mdSwirl: {
                float r = std::sqrt(u*u + v*v) + 1e-6f, ang = std::atan2(v, u);
                f = 0.5f + 0.5f * std::sin( (ang*3.3f + r*4.7f) - t*1.8f );
                f = 0.7f*f + 0.3f*std::sin(r*7.5f - t*1.3f);
                break;
            }
            case mdWeave:
                f = 0.5f + 0.5f * ( std::sin(u*5.6f + t*1.6f) * std::cos(v*5.6f - t*1.1f) );
                f = 0.6f*f + 0.4f*std::sin((u+v)*3.6f + t*0.9f);
                break;
        }
        return clampf(f*0.75f + fbm(u*2.6f + t*0.5f, v*2.6f - t*0.45f, 3)*0.35f);
    };

    for(int y=0;y<H;++y){
        // col: the first column that nothing is in yet. A wide character takes two.
        TDrawBuffer b; TAttrPair ap{TColorAttr(TColorRGB(210,210,210), TColorRGB(10,10,12)), TColorAttr(TColorRGB(210,210,210), TColorRGB(10,10,12))};
        int col = 0;
        for (int x = 0; x < W && col < W; ++x){
            float u=(x-cx)*invW*2.f, v=(y-cy)*invH*2.f; float r=std::sqrt(u*u+v*v)+1e-6f;

            float val = field(u, v);

            // Palette & color
            float hueT = fract(val + std::sin(t*0.2f + r*0.6f)*0.12f + paletteIndex*0.11f);
            RGB c = sample(kPalettes, paletteIndex, hueT);
            TColorRGB fg = rgb(c);
            // Keep darker background like Verse
            float bgk = clampf(0.06f + 0.22f*(r*0.5f));
            TColorRGB bg = dusk(bgk);

            // Class mapping: whitespace → punct → geom → emoji
            const char* out = " ";
            float ws = whitespaceBias;         // airy base
            float punct = ws + 0.18f;          // punctuation band
            float geom  = punct + 0.30f;       // geometric band

            if (val < ws){
                out = ( (fbm(u*7+1,v*7-2,2) < 0.15f) ? "." : " " );
            } else if (val < punct){
                int idx = (int)std::floor(fract(u*11+v*13+t*0.3f)*4) % 4;
                out = kPunct[idx];
            } else if (val < geom){
                int idx = (int)std::floor(fract(u*9-v*9+t*0.25f)*7) % 7;
                out = kGeom[idx];
            } else {
                // Emoji accent region
                float ebias = (val - geom) / (1.0f - geom);
                float pick = fract(u*5+v*7+t*0.18f);
                if (emojiFlood) {
                    // Flood mode: heavy emoji above whitespace threshold
                    if (val > whitespaceBias*0.6f) {
                        int idx = (int)std::floor(pick*kMojiCount) % kMojiCount;
                        out = kMoji[idx];
                    } else {
                        out = (pick < 0.5f) ? kPunct[(int)std::floor(fract(u*11+v*13+t*0.3f)*4)%4] : " ";
                    }
                } else {
                    if (ebias > (1.0f - emojiBias)) {
                        int idx = (int)std::floor(pick*kMojiCount) % kMojiCount;
                        out = kMoji[idx];
                    } else {
                        out = kGeom[(int)std::floor(fract(u*9+v*9-t*0.2f)*7) % 7];
                    }
                }
            }

            // Sparse crown/eyes overlay aligned to a loose grid, fades with field
            int tileW = 28, tileH = 10;
            int gx = (x / tileW), gy = (y / tileH);
            int tx = x % tileW, ty = y % tileH;
            // Original crown/eyes (kept sparse)
            if ((gy % headDensity)==0) {
                if (ty == 0 && fract(std::sin((gx+gy)*12.34f)) > 0.2f)
                    out = ((tx + frame/8) % 2 == 0) ? u8"╱" : u8"╲";
                if (ty == 2) { int cx2=tileW/2; if (tx==cx2-5) out=u8"👁️"; else if (tx>=cx2-2 && tx<=cx2+2) out=u8"═"; else if (tx==cx2+5) out=u8"👁️"; }
            }
            // Dynamic eyes that follow dark spots and move
            {
                // Sample multiple positions in tile to find darkest spot
                float minVal = 2.0f;
                int bestOffsetX = 0, bestOffsetY = 0;

                // Search in 5x3 grid within tile for darkest point
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -2; dx <= 2; dx++) {
                        int xS = gx*tileW + tileW/2 + dx*3;
                        int yS = gy*tileH + tileH/2 + dy*2;
                        if (xS >= 0 && xS < W && yS >= 0 && yS < H) {
                            float uS = (xS - cx) * invW * 2.f;
                            float vS = (yS - cy) * invH * 2.f;
                            float valS = field(uS, vS);
                            if (valS < minVal) {
                                minVal = valS;
                                bestOffsetX = dx*3;
                                bestOffsetY = dy*2;
                            }
                        }
                    }
                }

                // Place eyes only if we found a sufficiently dark spot
                if (minVal < whitespaceBias + 0.12f) {
                    // Add gentle oscillation to eye position
                    float eyeWobble = std::sin(t*1.3f + gx*2.1f + gy*1.7f) * 1.5f;
                    int eyeCenterX = tileW/2 + bestOffsetX + (int)eyeWobble;
                    int eyeCenterY = tileH/2 + bestOffsetY;

                    // Only render if we're in the right row
                    if (ty == eyeCenterY) {
                        // Eye pattern with slight asymmetry for more organic feel
                        int leftEyeX = eyeCenterX - 5;
                        int rightEyeX = eyeCenterX + 5 + (int)(std::sin(t*0.8f + gx*1.1f) * 0.7f);

                        if (tx == leftEyeX) out = u8"👁️";
                        else if (tx >= eyeCenterX-2 && tx <= eyeCenterX+2) out = u8"═";
                        else if (tx == rightEyeX) out = u8"👁️";
                    }
                }
            }

            // Limb diagonals hinted by signed stripes blended with flow
            float stripes1 = std::fabs(std::sin((x+y)*0.08f + t*0.15f));
            float stripes2 = std::fabs(std::sin((x-y)*0.08f - t*0.12f));
            if (stripes1 < 0.04f && val > punct && val < geom) out = u8"╱";
            if (stripes2 < 0.04f && val > punct && val < geom) out = u8"╲";

            if (x < col) continue;                  // under the second half of a wide character
            if (x + strwidth(out) > W) out = " ";   // half of one does not fit in the last column
            col = x + std::max<int>(1, b.moveCStr(x, out, ap, W - x));
        }
        if (col < W) b.moveChar(col, ' ', TColorAttr(TColorRGB(210,210,210), TColorRGB(10,10,12)), (ushort)(W - col));
        writeLine(0, y, W, 1, b);
    }
}

bool TGenerativeMonsterVerseView::key(char ch) {
    switch (ch) {
        case 'm': case 'M': mode = (Mode)(((int)mode+1)%3); break;
        case '+': case '=': if (periodMs<200){ periodMs+=4; setPeriod(periodMs); } break;
        case '-': case '_': if (periodMs>20){ periodMs-=4; setPeriod(periodMs); } break;
        case 'j': emojiBias = std::min(0.95f, emojiBias + 0.05f); break;
        case 'J': emojiBias = std::max(0.05f, emojiBias - 0.05f); break;
        case 'x': case 'X': emojiFlood = !emojiFlood; break;
        default: return false;
    }
    return true;
}

std::string TGenerativeMonsterVerseView::describeState() const {
    static const char* modes[] = {"flow", "swirl", "weave"};
    return std::string("monster verse field in ") + modes[mode] + " mode, palette " + std::to_string(paletteIndex) +
           ", emoji flood " + ww::onOff(emojiFlood) + ", frame " + std::to_string(frame) + running();
}

TWindow* createGenerativeMonsterVerseWindow(const TRect& bounds) { return artWindow<TGenerativeMonsterVerseView>(bounds); }
