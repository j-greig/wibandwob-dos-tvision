// The animated art windows, minus the drawing.
//
// A picture that moves derives from TArtView and writes draw(). The base keeps the timer, the
// frame count, the palette and the keys every picture shares (space stops it, p and o change
// the palette), and says so in the describe sentence. artWindow() puts it in a window.
// To add a window: write the class and its create function, declare it in art_windows.h, and
// give it one row in window_type_registry.cpp.
#ifndef WW_ART_VIEW_H
#define WW_ART_VIEW_H

#define Uses_TView
#define Uses_TRect
#define Uses_TEvent
#define Uses_TWindow
#define Uses_TFrame
#define Uses_TDrawBuffer
#define Uses_TColorAttr
#include "describe.h"
#include <tvision/tv.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

class TArtView : public TView, public ww::Describable {
public:
    // kind is the window type's name in the registry; palettes is how many p and o step through.
    TArtView(const TRect& bounds, const char* kind, unsigned periodMs, int palettes = 0);
    ~TArtView() override { stop(); }

    void handleEvent(TEvent& ev) override;
    void setState(ushort state, Boolean enable) override;
    void changeBounds(const TRect& bounds) override;

    const char* const kind;

protected:
    virtual void step() { ++frame; }            // one tick of the timer
    virtual void restart() { frame = 0; }       // the window has come into view, or changed size
    virtual bool key(char) { return false; }    // true when the picture took it
    void start() { if (!timer) timer = setTimer(periodMs, (int)periodMs); }
    void stop() { if (timer) { killTimer(timer); timer = 0; } }
    void setPeriod(unsigned ms) { periodMs = ms; stop(); start(); }
    std::string running() const;                // ", running every 50 ms"

    unsigned periodMs;
    int palettes;
    int paletteIndex {0};
    int frame {0};

private:
    TTimerId timer {0};
};

// A tileable window with the picture filling it.
TWindow* artWindow(const TRect& bounds, const char* title, TArtView* (*make)(const TRect&));
template <class View>
TWindow* artWindow(const TRect& bounds, const char* title = "") {
    return artWindow(bounds, title, [](const TRect& r) -> TArtView* { return new View(r); });
}

// The kind of picture in a window, or nullptr when it holds none.
const char* artKind(TWindow* w);

// Arithmetic the pictures share. Everything is a float from 0 to 1 unless it says otherwise.
namespace art {

struct RGB { float r, g, b; };

inline float clampf(float x, float a = 0.f, float b = 1.f) { return std::max(a, std::min(b, x)); }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
inline float fract(float x) { return x - std::floor(x); }
inline RGB mix(const RGB& a, const RGB& b, float t) { return {mixf(a.r, b.r, t), mixf(a.g, b.g, t), mixf(a.b, b.b, t)}; }
inline float luma(const RGB& c) { return clampf(0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b); }
inline uchar to8(float x) { return (uchar)(int)std::round(clampf(x) * 255.f); }
inline TColorRGB rgb(const RGB& c) { return TColorRGB(to8(c.r), to8(c.g), to8(c.b)); }
// A near-black that leans warm, for behind the glyphs.
inline TColorRGB dusk(float k, float g = 0.95f, float b = 0.9f) { return TColorRGB(to8(k), to8(k * g), to8(k * b)); }

using Palette = RGB[5];
template <size_t N>
inline RGB sample(const Palette (&palettes)[N], int index, float t) {
    const RGB* p = palettes[index % (int)N];
    float x = clampf(t) * 4;
    int i = (int)std::floor(x);
    return mix(p[i], p[std::min(4, i + 1)], x - i);
}

// Light to dense.
inline char shade(float v) { return " .:-=+*#%@"[std::min(9, std::max(0, (int)std::floor(clampf(v) * 9.999f)))]; }

// Repeatable noise without tables: a hash per lattice point, blended between them, in octaves.
inline float hash(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xFFFFFF) / float(0xFFFFFF);
}
inline float noise(float x, float y) {
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float xf = x - xi, yf = y - yi;
    return mixf(mixf(hash(xi, yi), hash(xi + 1, yi), xf), mixf(hash(xi, yi + 1), hash(xi + 1, yi + 1), xf), yf);
}
inline float fbm(float x, float y, int octaves = 4, float f = 1.8f) {
    float amp = 0.5f, sum = 0.f;
    for (int i = 0; i < octaves; ++i) { sum += noise(x * f, y * f) * amp; f *= 1.9f; amp *= 0.5f; }
    return sum;
}

} // namespace art

#endif // WW_ART_VIEW_H
