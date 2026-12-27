// The animated art windows, minus the drawing.
//
// A picture that moves derives from TArtView and writes draw(). The base keeps the timer, the
// frame count, the palette and the keys every picture shares (space stops it, p and o change
// the palette), and says so in the describe sentence. artWindow() puts it in a window.
// A game is a picture too: it overrides press() to take whole key events, period() when its
// speed changes, and draws on an art::Canvas. A period of 0 is a picture without a timer.
// To add a window: write the class and its create function, declare it in art_windows.h, and
// give it one row in window_type_registry.cpp.
#ifndef WW_ART_VIEW_H
#define WW_ART_VIEW_H

#define Uses_TView
#define Uses_TRect
#define Uses_TEvent
#define Uses_TWindow
#define Uses_TFrame
#define Uses_TScrollBar
#define Uses_TDrawBuffer
#define Uses_TColorAttr
#define Uses_TText
#include "describe.h"
#include <tvision/tv.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

class TArtView : public TView, public ww::Describable {
public:
    // kind is the window type's name in the registry; palettes is how many p and o step through.
    TArtView(const TRect& bounds, const char* kind, unsigned periodMs, int palettes = 0);
    ~TArtView() override;
    static void drawLate();     // the pictures whose ticks fell inside a desk_step (desk_clock.cpp calls it at the end)

    void handleEvent(TEvent& ev) override;
    void setState(ushort state, Boolean enable) override;
    void changeBounds(const TRect& bounds) override;

    virtual void otherwise() {}                 // look the second way it has (calm blocks, a whole cube)

    const char* const kind;

protected:
    virtual void step() { ++frame; }            // one tick of the timer
    virtual void restart() { frame = 0; }       // the window has come into view, or changed size
    virtual bool key(char) { return false; }    // true when the picture took it
    virtual bool press(const KeyDownEvent& key);    // a whole key; the default is key(), space, p and o
    virtual unsigned period() const { return periodMs; }
    void start() { if (!timer && period()) timer = setTimer(period(), (int)period()); }
    void stop() { if (timer) { killTimer(timer); timer = 0; } }
    void setPeriod(unsigned ms) { periodMs = ms; stop(); start(); }
    std::string running() const;                // ", running every 50 ms"

    unsigned periodMs;
    int palettes;
    int paletteIndex {0};
    int frame {0};

private:
    TTimerId timer {0};
    bool hidden {false};
    TPoint shown {0, 0};        // its size when it was last started
};

// A tileable window that draws itself whole after a resize, and starts the timers of what is in it.
// The most derived class names the frame: TWindowInit(&TWindow::initFrame).
class TTileWindow : public TWindow {
public:
    TTileWindow(const TRect& bounds, const char* title)
        : TWindowInit(&TWindow::initFrame), TWindow(bounds, title, wnNoNumber) { options |= ofTileable; }
    void changeBounds(const TRect& bounds) override;
    void setTitle(const std::string& text);     // "" is none
protected:
    TRect inside() { TRect r = getExtent(); r.grow(-1, -1); return r; }
    TScrollBar* sideBar(TRect& rest);       // inserted down the right side of rest, which loses that column
};

// A tileable window with the picture filling it.
TWindow* artWindow(const TRect& bounds, const char* title, TArtView* (*make)(const TRect&));
template <class View>
TWindow* artWindow(const TRect& bounds, const char* title = "") {
    return artWindow(bounds, title, [](const TRect& r) -> TArtView* { return new View(r); });
}

// The kind of picture in a window, or nullptr when it holds none.
const char* artKind(TWindow* w);
void artOtherwise(TWindow* w);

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

// Text colours as 0xRRGGBB.
inline TColorAttr ink(uint32_t fg, uint32_t bg) { return TColorAttr(TColorRGB(fg), TColorRGB(bg)); }

// Cells to draw on in any order; what falls outside is dropped. show() puts them in the view.
class Canvas {
public:
    Canvas(TView& view, TColorAttr blank)
        : w(std::max(0, view.size.x)), h(std::max(0, view.size.y)), view(view), cells((size_t)w * h, TScreenCell(' ', blank)) {}
    const int w, h;
    void put(int x, int y, char c, TColorAttr a) {
        if (x >= 0 && x < w && y >= 0 && y < h) cells[(size_t)y * w + x] = TScreenCell(c, a);
    }
    // Text stops before column end; returns the column after it.
    int text(int x, int y, const std::string& s, TColorAttr a, int end = INT_MAX) {
        end = std::min(end, w);
        for (size_t i = 0; i < s.size() && x < end;) {
            size_t n = 1;
            while (i + n < s.size() && ((unsigned char)s[i + n] & 0xC0) == 0x80) ++n;      // the rest of one character
            const std::string one = s.substr(i, n);
            const int wide = n == 1 ? 1 : std::max(1, strwidth(one));
            if (n == 1) put(x, y, s[i], a);
            else if (x >= 0 && x + wide <= end && y >= 0 && y < h) TText::drawStr(TSpan<TScreenCell>(&at(x, y), wide), 0, one, 0, a);
            x += wide;
            i += n;
        }
        return x;
    }
    // In the middle of the columns from x to x + width.
    void centre(int x, int width, int y, const std::string& s, TColorAttr a) {
        text(x + (width - strwidth(s)) / 2, y, s, a, x + width);
    }
    void row(int x, int y, int width, char c, TColorAttr a) { for (int i = 0; i < width; ++i) put(x + i, y, c, a); }
    void box(int x, int y, int width, int height, TColorAttr a) {
        for (int e : {y, y + height - 1}) { row(x, e, width, '-', a); put(x, e, '+', a); put(x + width - 1, e, '+', a); }
        for (int i = 1; i < height - 1; ++i) { put(x, y + i, '|', a); put(x + width - 1, y + i, '|', a); }
    }
    void show() { for (int y = 0; y < h; ++y) view.writeLine(0, y, w, 1, &cells[(size_t)y * w]); }
private:
    TScreenCell& at(int x, int y) { return cells[(size_t)y * w + x]; }
    TView& view;
    std::vector<TScreenCell> cells;
};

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
