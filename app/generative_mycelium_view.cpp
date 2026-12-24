// Mycelium: threads that lie along a slowly turning flow.
#include "art_view.h"
#include "art_windows.h"

using namespace art;

namespace {

const Palette kPalettes[] = {
    { {0.02f,0.03f,0.02f},{0.05f,0.12f,0.07f},{0.12f,0.30f,0.18f},{0.36f,0.62f,0.45f},{0.82f,0.95f,0.86f} }, // moss
    { {0.03f,0.02f,0.03f},{0.15f,0.06f,0.20f},{0.35f,0.12f,0.45f},{0.70f,0.35f,0.80f},{0.96f,0.85f,0.99f} }, // spores violet
    { {0.04f,0.04f,0.04f},{0.12f,0.12f,0.14f},{0.28f,0.30f,0.32f},{0.62f,0.64f,0.68f},{0.92f,0.94f,0.96f} }, // mono
};

// Curl-like vector field via perpendicular gradients of noise
void curl(float x,float y,float t,float &ux,float &uy){
    float e=0.01f;
    float n1=noise(x+e, y+t) - noise(x-e, y+t);
    float n2=noise(x, y+e+t) - noise(x, y-e+t);
    ux =  n2; // swap for perpendicular
    uy = -n1;
}

class TGenerativeMyceliumView : public TArtView {
public:
    explicit TGenerativeMyceliumView(const TRect& r) : TArtView(r, "mycelium", 55, 3) {}
    void draw() override;
    std::string describeState() const override;
};

} // namespace

void TGenerativeMyceliumView::draw(){
    int W=size.x,H=size.y; if(W<=0||H<=0) return; std::vector<TScreenCell> row; row.resize((size_t)W);
    float t = frame*0.028f; float cx=(W-1)*0.5f, cy=(H-1)*0.5f; float invW=W?1.f/W:1.f, invH=H?1.f/H:1.f;
    for(int y=0;y<H;++y){
        for(int x=0;x<W;++x){
            float u=(x-cx)*invW*2.f, v=(y-cy)*invH*2.f; float r2=u*u+v*v; float r=std::sqrt(r2)+1e-6f;
            float ux,uy; curl(u*2.0f, v*2.0f, t, ux, uy);
            // advect sample point slightly along flow
            float uu=u + ux*0.3f, vv=v + uy*0.3f;
            float band = 0.5f + 0.5f*std::sin((uu*7.0f + vv*9.0f) - t*1.5f);
            float fil = 0.5f + 0.5f*std::cos((uu - vv)*6.0f + t*1.2f);
            float weave = band*0.6f + fil*0.4f;
            float val = clampf( weave*0.7f + std::exp(-2.2f*r2)*0.6f );
            // colour selection with slow morph
            float hueT = fract(val*0.4f + std::sin(t*0.19f + r*1.1f)*0.2f);
            RGB c = sample(kPalettes, paletteIndex, hueT);
            // glyph favours flow direction: choose slash/backslash/pipe depending on angle
            float ang = std::atan2(uy, ux);
            float dir = (std::sin(ang*2.f)+1.f)*0.5f; // 0..1 across orientation
            char ch; {
                if (dir < 0.33f) ch = '/';
                else if (dir < 0.66f) ch = '\\';
                else ch = '|';
                // blend with density glyphs to add texture
                float dens = clampf(val*0.8f + 0.2f*std::sin((u+v+ t)*5.0f));
                if (dens > 0.7f) ch = '*'; else if (dens < 0.15f) ch = '.';
            }
            TColorRGB fg = rgb(c); float bgk=0.05f + 0.2f*r;
            TColorRGB bg = dusk(bgk, 0.96f, 0.92f);
            row[(size_t)x] = TScreenCell(ch, TColorAttr(fg,bg));
        }
        writeLine(0,y,W,1,row.data());
    }
}

std::string TGenerativeMyceliumView::describeState() const {
    return "mycelium field, palette " + std::to_string(paletteIndex) + ", frame " + std::to_string(frame) + running();
}

TWindow* createGenerativeMyceliumWindow(const TRect& bounds) { return artWindow<TGenerativeMyceliumView>(bounds); }
