// Cube: a wireframe cube, turning in perspective.
#include "art_view.h"
#include "art_windows.h"
#include <tuple>

using namespace art;

namespace {

const Palette kPalettes[] = {{ {0.04f,0.05f,0.07f},{0.18f,0.22f,0.28f},{0.42f,0.55f,0.70f},{0.78f,0.88f,0.96f},{0.98f,0.99f,1.00f} },
                            { {0.05f,0.03f,0.02f},{0.30f,0.14f,0.06f},{0.70f,0.28f,0.10f},{0.95f,0.60f,0.25f},{1.00f,0.92f,0.70f} },
                            { {0.02f,0.04f,0.02f},{0.08f,0.20f,0.10f},{0.20f,0.46f,0.30f},{0.60f,0.80f,0.65f},{0.95f,0.98f,0.96f} } };

struct Vec3{ float x,y,z; };

Vec3 rotateXYZ(const Vec3&v, float a, float b, float c){
    float ca=std::cos(a), sa=std::sin(a);
    float cb=std::cos(b), sb=std::sin(b);
    float cc=std::cos(c), sc=std::sin(c);
    // Rz * Ry * Rx
    float x=v.x, y=v.y, z=v.z;
    // Rx
    float y1 = ca*y - sa*z;
    float z1 = sa*y + ca*z;
    // Ry
    float x2 = cb*x + sb*z1;
    float z2 = -sb*x + cb*z1;
    // Rz
    float x3 = cc*x2 - sc*y1;
    float y3 = sc*x2 + cc*y1;
    return {x3,y3,z2};
}

void plot(std::vector<TScreenCell>&buf,int W,int H,int x,int y,float depth,const TColorAttr &attr,std::vector<float>&zbuf){
    if(x<0||x>=W||y<0||y>=H) return; size_t idx=(size_t)y*W+(size_t)x; if(depth>zbuf[idx]){ zbuf[idx]=depth; buf[idx] = TScreenCell('\xDB', attr); }
}

void line3D(std::vector<TScreenCell>&buf,int W,int H, Vec3 a3, Vec3 b3, float K1, float K2, float yStretch, const TColorAttr &attr, std::vector<float>&zbuf){
    auto proj=[&](const Vec3&p){ float ooz=1.f/(p.z+K2); int x=(int)(W/2 + K1*ooz*p.x); int y=(int)(H/2 + K1*ooz*p.y*yStretch); float d=ooz; return std::tuple<int,int,float>(x,y,d); };
    int x0,y0,x1,y1; float d0,d1; std::tie(x0,y0,d0)=proj(a3); std::tie(x1,y1,d1)=proj(b3);
    int dx=std::abs(x1-x0), dy=std::abs(y1-y0); int steps=std::max(dx,dy); if(steps==0){ plot(buf,W,H,x0,y0,(d0+d1)*0.5f,attr,zbuf); return; }
    for(int i=0;i<=steps;++i){ float t=i/(float)steps; int x=(int)std::round(x0 + (x1-x0)*t); int y=(int)std::round(y0 + (y1-y0)*t); float d=d0*(1-t)+d1*t; plot(buf,W,H,x,y,d,attr,zbuf);}
}

class TGenerativeCubeView : public TArtView {
public:
    explicit TGenerativeCubeView(const TRect& r) : TArtView(r, "cube", 45, 3) {}
    void draw() override;
    void otherwise() override { whole = true; drawView(); }
    std::string describeState() const override;
private:
    bool key(char ch) override;
    void step() override { ++frame; a += 0.035f; b += 0.041f; c += 0.027f; }
    float a {0.f}, b {0.f}, c {0.f};
    float scale {0.25f};
    bool whole {false};         // all of it in the window, its height as its width
};

} // namespace

void TGenerativeCubeView::draw(){
    int W=size.x,H=size.y; if(W<=0||H<=0) return; std::vector<TScreenCell> buf; buf.resize((size_t)W*(size_t)H);
    std::vector<float> zbuf; zbuf.assign((size_t)W*(size_t)H, -1e9f);
    // clear
    TColorRGB bg(6,6,7), fg(180,180,190); for(int y=0;y<H;++y) for(int x=0;x<W;++x) buf[(size_t)y*W+x] = TScreenCell(' ', TColorAttr(fg,bg));

    float yStretch=1.25f; float K2=5.0f; float K1=(float)W*K2*0.5f*scale;
    if (whole) { yStretch=0.5f; K1=std::min((float)W, (float)H/yStretch)*0.5f*4.6f/1.74f*0.9f*(scale/0.25f); }     // a corner is 1.73 from the middle

    // cube vertices (-1..1)
    std::vector<Vec3> v={{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    for(auto &p:v){ p=rotateXYZ(p,a,b,c); }

    // edges
    int E[][2]={{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
    int nE=12;

    for(int i=0;i<nE;++i){
        Vec3 a3=v[E[i][0]], b3=v[E[i][1]];
        float depth = ((a3.z+b3.z)*0.5f + 2.f)*0.5f; depth=clampf((depth+1.f)*0.5f);
        RGB c = sample(kPalettes, paletteIndex, depth);
        TColorAttr attr(rgb(c), bg);
        line3D(buf,W,H,a3,b3,K1,K2,yStretch,attr,zbuf);
    }

    // flush
    for(int y=0;y<H;++y) writeLine(0,y,W,1,&buf[(size_t)y*W]);
}

bool TGenerativeCubeView::key(char ch) {
    if (ch == '[') scale = std::max(0.05f, scale * 0.9f);
    else if (ch == ']') scale = std::min(0.6f, scale * 1.1f);
    else return false;
    return true;
}

std::string TGenerativeCubeView::describeState() const {
    return "spinning cube, palette " + std::to_string(paletteIndex) + ", frame " + std::to_string(frame) + running();
}

TWindow* createGenerativeCubeWindow(const TRect& bounds) { return artWindow<TGenerativeCubeView>(bounds); }
