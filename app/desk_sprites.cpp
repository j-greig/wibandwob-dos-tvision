// Desk sprites (desk_sprites.h, docs/desk-sprites.md).
//
// A sprite is rows of text at a position: either window cells (win= set: 0,0 is the top-left cell inside
// that window's frame, and the sprite follows the window) or world cells (the pan world). Every visible
// cell of every sprite is decided on its own:
//   - the frontmost window under the cell is found;
//   - a window: the cell shows if it lies inside the frame and the sprite is unbound or bound to it;
//   - no window (bare desk): the cell shows only for air>=1;
//   - an unbound sprite with air>=1 shows over everything, window frames included (a jump);
//   - air=2 shows the cell whatever is under it, for a bound sprite too;
//   - air=-1 (ground) shows the cell only on the bare desk: every window hides it, frame included.
// The cells that show are drawn by one-row views in the application group, in front of the desk.
// A cell takes the background colour of what is under it, another sprite's too, unless bg= is given; over a shade glyph (░ ▒ ▓ █) it takes
// the mix the terminal shows there.
#define Uses_TApplication
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TWindow
#define Uses_TDrawBuffer
#define Uses_TScreen
#define Uses_TEvent
#define Uses_TView
#define Uses_TGroup
#include <tvision/tv.h>

#include "desk_clock.h"
#include "desk_sprites.h"
#include "ega_theme.h"
#include "readable.h"
#include "screen_text.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <vector>

#include <fcntl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

extern int api_pan_x();
extern int api_pan_y();

namespace sprites {

bool (*covers)(TWindow* w) = nullptr;
std::function<TWindow*(const std::string&)> findWindow;
std::function<void(std::vector<LayerCell>&)> layer;

namespace {

using Clock = ww::Clock;
using Frame = std::vector<std::vector<std::string>>;   // rows of cells, one UTF-8 character each

class TRun : public TView {
public:
    std::vector<std::string> cells;
    std::vector<TColorAttr> attrs;
    explicit TRun(const TRect& r) : TView(r) {
        options = 0;
        eventMask = evMouseDown | evMouseUp;   // never the wheel: see resident_overlay.h
        growMode = 0;
    }
    void draw() override {
        TDrawBuffer b;
        for (size_t i = 0; i < cells.size() && (int)i < size.x; ++i) b.moveStr((ushort)i, cells[i].c_str(), attrs[i]);
        writeLine(0, 0, size.x, 1, b);
    }
    void handleEvent(TEvent& e) override {
        // A click on a sprite goes to the view underneath.
        static bool passing = false;
        if ((e.what & (evMouseDown | evMouseUp)) && !passing && (state & sfVisible)) {
            state &= ~sfVisible;
            passing = true;
            if (owner) owner->handleEvent(e);
            passing = false;
            state |= sfVisible;
            return;
        }
        TView::handleEvent(e);
    }
};

struct Sprite {
    std::string name, winId;
    std::string on;                      // another sprite it sits on: x y are cells of that one, and it goes where that goes
    TWindow* win = nullptr;
    double x = 0, y = 0;                 // resting position
    double fx = 0, fy = 0, tx = 0, ty = 0, arc = 0;
    bool moving = false;
    int ms = 0;
    Clock::time_point t0{}, born = Clock::now();
    std::vector<Frame> frames;
    int fps = 0;
    bool loop = false;                   // cycle frames when still too
    int fg = 7, bg = -1, air = 0;
    int other = -1;                      // the ink where fg cannot be read
    bool front = false;
    bool clip = false;                   // cut at the frame of its window
    std::vector<std::string> ink, paper; // a hex digit for each cell, over fg and bg; any other character is none
    bool shown = true;
    bool solid = false;                  // spaces are drawn, not see-through
    int tall = 0, wide = 0;              // stretched to this many rows and columns; 0 is its own size
    bool blocks = false;                 // drawn in blocks and half blocks only: its shape is stretched, not its marks
};

std::vector<Sprite> g_sprites;           // draw order: later sprites are in front
std::vector<TRun*> g_pool;
std::vector<LayerCell> g_layer;
std::vector<TScreenCell> g_under;
std::string g_sig;
std::vector<Bound> g_bound;             // the cells on the screen that belong to a window's sprites
long g_layouts = 0, g_ticks = 0;

std::vector<std::string> splitCells(const std::string& s) {
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        out.push_back(s.substr(i, n));
        i += n;
    }
    return out;
}

// Blocks by their quarters: 1 upper left, 2 upper right, 4 lower left, 8 lower right.
const std::string kQuarters[16] = {" ", "\u2598", "\u259d", "\u2580", "\u2596", "\u258c", "\u259e", "\u259b", "\u2597", "\u259a", "\u2590", "\u259c", "\u2584", "\u2599", "\u259f", "\u2588"};
int quarters(const std::string& ch) { return int(std::find(kQuarters, kQuarters + 16, ch) - kQuarters); }      // 16: another mark

// Text in the primer-file form: optional first line FPS=n, frames separated by a line ----.
std::vector<std::string> lines(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string l; std::getline(in, l);) out.push_back(l);
    return out;
}
// The colour written for a cell, or otherwise.
int digit(const std::vector<std::string>& rows, size_t r, size_t c, int otherwise) {
    if (r >= rows.size() || c >= rows[r].size() || !std::isxdigit((unsigned char)rows[r][c])) return otherwise;
    return std::stoi(std::string(1, rows[r][c]), nullptr, 16);
}
void parseText(Sprite& s, const std::string& text) {
    s.frames.clear();
    Frame cur;
    std::istringstream in(text);
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first && line.rfind("FPS=", 0) == 0) { s.fps = std::atoi(line.c_str() + 4); first = false; continue; }
        first = false;
        if (line == "----") { s.frames.push_back(cur); cur.clear(); continue; }
        cur.push_back(splitCells(line));
    }
    if (!cur.empty() || s.frames.empty()) s.frames.push_back(cur);
    s.blocks = true;
    for (const auto& f : s.frames) for (const auto& r : f) for (const auto& c : r) s.blocks = s.blocks && quarters(c) < 16;
}

void position(const Sprite& s, Clock::time_point now, double& px, double& py, bool& done) {
    done = false;
    if (!s.moving) { px = s.x; py = s.y; return; }
    double u = s.ms > 0 ? std::chrono::duration<double, std::milli>(now - s.t0).count() / s.ms : 1.0;
    if (u >= 1.0) { u = 1.0; done = true; }
    px = s.fx + (s.tx - s.fx) * u;
    py = s.fy + (s.ty - s.fy) * u - s.arc * 4.0 * u * (1.0 - u);
}

Sprite* find(const std::string& name) {
    for (auto& s : g_sprites) if (s.name == name) return &s;
    return nullptr;
}

const Frame& frameOf(const Sprite& s, Clock::time_point now) {
    if (s.frames.size() < 2 || s.fps <= 0 || !(s.moving || s.loop)) return s.frames[0];
    double secs = std::chrono::duration<double>(now - s.born).count();
    return s.frames[(size_t)(secs * s.fps) % s.frames.size()];
}

size_t widthOf(const Frame& f) {
    size_t w = 0;
    for (auto& r : f) w = std::max(w, r.size());
    return w;
}

struct Cell { int x, y; const std::string* ch; int fg, bg; const std::string* expect = nullptr; int other = -1; TWindow* win = nullptr; };

// The colour a cell shows when its glyph is a shade or a full block: the terminal draws ░ ▒ ▓ █ as the foreground
// laid over the background at 25, 50, 75 and 100 percent. A sprite cell over one takes that mix as its background,
// so the cell does not show as a box of the plain background colour. false: not a shade, or a colour with no RGB.
// The 16 colours as this terminal shows them: WWDOS_TERM_PALETTE="rrggbb,rrggbb,..." (16 values, ANSI order 0-15).
// A terminal draws the 16 colours from its own palette, which the app cannot read; without the variable the mix
// over a 16-colour shade uses the EGA table and can differ from what the terminal shows.
static const TColorRGB* termPalette() {
    static TColorRGB pal[16];
    static int state = 0;                       // 0 not read, 1 set, -1 absent or malformed
    if (state == 0) {
        state = -1;
        if (const char* e = std::getenv("WWDOS_TERM_PALETTE")) {
            std::stringstream ss(e);
            std::string item;
            int n = 0;
            while (n < 16 && std::getline(ss, item, ',')) {
                if (!item.empty() && item[0] == '#') item.erase(0, 1);
                if (item.size() != 6 || item.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) break;
                pal[n++] = TColorRGB((uint32_t) std::strtoul(item.c_str(), nullptr, 16));
            }
            if (n == 16) state = 1;
        }
    }
    return state == 1 ? pal : nullptr;
}

}  // namespace

void readTermPalette() {
#ifdef __EMSCRIPTEN__
    return;   // no terminal to ask; the question would land in the page's console
#endif
    if (std::getenv("WWDOS_TERM_PALETTE")) return;
    int fd = ::open("/dev/tty", O_RDWR | O_NOCTTY);
    if (fd < 0) return;
    termios old;
    if (tcgetattr(fd, &old) != 0) { ::close(fd); return; }
    termios raw = old;
    cfmakeraw(&raw);
    tcsetattr(fd, TCSANOW, &raw);
    std::string q;
    for (int i = 0; i < 16; ++i) q += "\x1b]4;" + std::to_string(i) + ";?\x1b\\";
    q += "\x1b[c";   // every terminal answers this one, in order: after its answer no colour is still to come
    (void) !::write(fd, q.data(), q.size());
    std::string buf, got[16];
    int n = 0;
    auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(300);
    while (std::chrono::steady_clock::now() < end) {
        fd_set rs; FD_ZERO(&rs); FD_SET(fd, &rs);
        timeval tv{0, 50000};
        if (select(fd + 1, &rs, nullptr, nullptr, &tv) <= 0) continue;
        char tmp[2048];
        ssize_t k = ::read(fd, tmp, sizeof tmp);
        if (k <= 0) break;
        buf.append(tmp, (size_t) k);
        // Each answer: ESC ] 4 ; <i> ; rgb:RRRR/GGGG/BBBB (1 to 4 hex digits a channel), then BEL or ESC \.
        size_t at = 0;
        n = 0;
        while ((at = buf.find("]4;", at)) != std::string::npos) {
            at += 3;
            int idx = std::atoi(buf.c_str() + at);
            size_t r = buf.find(";rgb:", at);
            if (r == std::string::npos || idx < 0 || idx > 15) continue;
            r += 5;
            std::string hex;
            for (int ch = 0; ch < 3 && r < buf.size(); ++ch) {
                size_t e = r;
                while (e < buf.size() && std::isxdigit((unsigned char) buf[e])) ++e;
                std::string part = buf.substr(r, e - r);
                if (part.empty()) break;
                if (part.size() == 1) part += part;
                hex += part.substr(0, 2);
                r = e + 1;
            }
            if (hex.size() == 6) got[idx] = hex;
        }
        for (auto& g : got) if (!g.empty()) ++n;
        // ESC [ ? ... c is the last answer. Read up to it even when all 16 are here, or it stays behind as input.
        const size_t last = buf.find("\x1b[?");
        if (last != std::string::npos && buf.find('c', last) != std::string::npos) break;
    }
    tcsetattr(fd, TCSANOW, &old);
    ::close(fd);
    if (n < 16) return;
    std::string v;
    for (int i = 0; i < 16; ++i) v += (i ? "," : "") + got[i];
    setenv("WWDOS_TERM_PALETTE", v.c_str(), 1);
}
const char* paletteSource() { return termPalette() ? "terminal" : "ega"; }

namespace {

static bool rgbOf(TColor c, TColorRGB& out) {
    if (c.isRGB()) { out = c.asRGB(); return true; }
    if (c.isXTerm() && c.asXTerm() >= 16) { out = TColorConversion::XTerm256toRGB(c.asXTerm()); return true; }
    int ansi = c.isBIOS() ? (int) (uint8_t) TColorConversion::BIOStoXTerm16(c.asBIOS()) : c.isXTerm() ? (int) c.asXTerm() : -1;
    if (ansi < 0) return false;
    if (const TColorRGB* pal = termPalette()) { out = pal[ansi & 15]; return true; }
    if (c.isBIOS()) { out = ww::egaRGB(c.asBIOS() & 15); return true; }
    return false;
}

static bool shadeMix(const TScreenCell& under, TColorRGB& out) {
    TStringView t = under.character.getText();
    // The buffer holds either the UTF-8 glyph or its CP437 byte (TBackground's pattern is the byte).
    int w = t == "\xE2\x96\x91" || t == "\xB0" ? 1 : t == "\xE2\x96\x92" || t == "\xB1" ? 2
          : t == "\xE2\x96\x93" || t == "\xB2" ? 3 : t == "\xE2\x96\x88" || t == "\xDB" ? 4 : 0;
    if (!w) return false;
    TColorRGB f, b;
    if (!rgbOf(under.attribute.getForeground(), f) || !rgbOf(under.attribute.getBackground(), b)) return false;
    uint32_t fv = f, bv = b;
    auto mix = [&](int sh) { return (uint8_t) ((((bv >> sh) & 255) * (4 - w) + ((fv >> sh) & 255) * w + 2) / 4); };
    out = TColorRGB(mix(16), mix(8), mix(0));
    return true;
}


std::vector<TWindow*> windowsFrontToBack() {
    std::vector<TWindow*> wins;
    TDeskTop* desk = TProgram::deskTop;
    if (!desk || !desk->first()) return wins;
    TView* v = desk->first();
    do {
        if (auto* w = dynamic_cast<TWindow*>(v)) if (w->state & sfVisible) wins.push_back(w);
        v = v->next;
    } while (v != desk->first());
    return wins;
}

// The cells to show, in desk coordinates.
std::vector<Cell> wanted(Clock::time_point now) {
    std::vector<Cell> out;
    TDeskTop* desk = TProgram::deskTop;
    if (!desk) return out;
    auto wins = windowsFrontToBack();
    const bool anyCovers = covers && std::any_of(wins.begin(), wins.end(), covers);
    g_layer.clear();
    if (layer) layer(g_layer);
    for (auto& c : g_layer)
        if (c.x >= 0 && c.y >= 0 && c.x < desk->size.x && c.y < desk->size.y)
            out.push_back({c.x, c.y, &c.ch, c.fg, c.bg, c.expect.empty() ? nullptr : &c.expect});
    for (auto& s : g_sprites) {
        if (!s.shown || s.frames.empty()) continue;
        if (s.win && std::find(wins.begin(), wins.end(), s.win) == wins.end()) continue;   // closed or hidden
        double px, py; bool done;
        position(s, now, px, py, done);
        int bx = (int)std::lround(px), by = (int)std::lround(py);
        TWindow* win = s.win;
        if (!s.on.empty()) {
            const Sprite* p = find(s.on);
            if (!p || !p->shown) continue;
            position(*p, now, px, py, done);
            bx += (int)std::lround(px); by += (int)std::lround(py);
            win = p->win;
            if (win && std::find(wins.begin(), wins.end(), win) == wins.end()) continue;
        }
        if (win) { bx += win->origin.x + 1; by += win->origin.y + 1; }
        else { bx -= api_pan_x(); by -= api_pan_y(); }
        const Frame& f = frameOf(s, now);
        const size_t h = f.size(), w = widthOf(f), tall = s.tall > 0 && h ? s.tall : h, wide = s.wide > 0 && w ? s.wide : w;
        const bool shape = s.blocks && (tall != h || wide != w);
        auto stretched = [&](size_t row, size_t col) -> const std::string& {      // a dot is a quarter of a cell
            int q = 0;
            for (size_t k = 0; k < 4; ++k) {
                const size_t y = (2 * row + k / 2) * h / tall, x = (2 * col + k % 2) * w / wide;
                if (x / 2 < f[y / 2].size() && quarters(f[y / 2][x / 2]) >> (y % 2 * 2 + x % 2) & 1) q |= 1 << k;
            }
            return kQuarters[q];
        };
        for (size_t row = 0; row < tall; ++row)
            for (size_t col = 0; col < wide; ++col) {
                const size_t r = row * h / tall, c = col * w / wide;      // the cell of the text that stands here
                if (c >= f[r].size()) continue;
                const int bg = digit(s.paper, r, c, s.bg);
                const std::string& ch = shape ? stretched(row, col) : f[r][c];
                if (ch == " " && !s.solid && (s.paper.empty() || bg < 0)) continue;
                TPoint p; p.x = bx + (int)col; p.y = by + (int)row;
                if (p.x < 0 || p.y < 0 || p.x >= desk->size.x || p.y >= desk->size.y) continue;
                bool show = s.air >= 2 || (!win && s.air >= 1);
                if (!show) {
                    TWindow* top = nullptr;
                    for (auto* w : wins) if (w->getBounds().contains(p)) { top = w; break; }
                    if (!top) show = s.air >= 1 || s.air < 0;
                    else if (s.air < 0) show = false;
                    else {
                        TRect in = top->getBounds(); in.grow(-1, -1);
                        show = in.contains(p) && (!win || win == top);
                    }
                }
                if (s.clip && win) { TRect in = win->getBounds(); in.grow(-1, -1); show = show && in.contains(p); }
                if (show && anyCovers && !s.front) for (auto* w : wins) if (w->getBounds().contains(p)) { show = !covers(w); break; }
                if (show) out.push_back({p.x, p.y, &ch, digit(s.ink, r, c, s.fg), bg, nullptr, s.other, win});
            }
    }
    // A later sprite covers an earlier one on the same cell, and stands on its paper when it has none of its own.
    std::stable_sort(out.begin(), out.end(), [](const Cell& a, const Cell& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    std::vector<Cell> uniq;
    for (auto& c : out) {
        if (!uniq.empty() && uniq.back().x == c.x && uniq.back().y == c.y) {
            const Cell& below = uniq.back();
            if (c.bg < 0) c.bg = *below.ch == "█" ? below.fg : below.bg;
            uniq.back() = c;
        } else uniq.push_back(c);
    }
    return uniq;
}

// The colour a cell without one of its own takes from what is under it: when a window changes its colour, a figure on it does.
std::string groundOf(TDeskTop* desk, int x, int y) {
    if (!desk->buffer) return "";
    const TScreenCell& under = desk->buffer[(size_t)y * desk->size.x + x];
    TColorRGB c;
    return backgroundUnder(under, c) ? std::to_string((uint32_t)c) : "";
}

void place(bool force) {
    TProgram* app = TProgram::application;
    TDeskTop* desk = TProgram::deskTop;
    if (!app || !desk) return;
    auto now = Clock::now();
    for (auto& s : g_sprites) {
        double px, py; bool done;
        position(s, now, px, py, done);
        if (done) { s.moving = false; s.x = s.tx; s.y = s.ty; }
    }
    auto cells = wanted(now);
    std::string sig;
    for (auto& c : cells) { sig += std::to_string(c.x) + "," + std::to_string(c.y) + "," + *c.ch + (c.expect ? "?" : ",") + std::to_string(c.fg) + "," + std::to_string(c.bg) + ";"; if (c.bg < 0) sig += groundOf(desk, c.x, c.y); }
    if (!force && sig == g_sig) return;
    g_sig = sig;
    ++g_layouts;
    g_bound.clear();
    for (auto& c : cells) if (c.win) g_bound.push_back({c.x + desk->origin.x, c.y + desk->origin.y, c.win});

    // Take every run down (hide redraws what was under it): the screen buffer then holds the cells
    // underneath, which give each sprite cell its background colour.
    for (auto* v : g_pool) if (v->state & sfVisible) v->hide();

    if (layer && TScreen::screenBuffer)
        g_under.assign(TScreen::screenBuffer, TScreen::screenBuffer + (size_t)TScreen::screenWidth * TScreen::screenHeight);

    int ox = desk->origin.x, oy = desk->origin.y;
    size_t used = 0;
    for (size_t i = 0; i < cells.size();) {
        size_t j = i + 1;
        while (j < cells.size() && cells[j].y == cells[i].y && cells[j].x == cells[j - 1].x + 1) ++j;
        if (used == g_pool.size()) {
            auto* v = new TRun(TRect(0, 0, 1, 1));
            v->hide();
            app->insert(v);
            g_pool.push_back(v);
        }
        TRun* v = g_pool[used++];
        v->cells.clear(); v->attrs.clear();
        for (size_t k = i; k < j; ++k) {
            const Cell& c = cells[k];
            int sx = c.x + ox, sy = c.y + oy;
            TColorAttr a;
            if (c.expect) {
                const TScreenCell& under = TScreen::screenBuffer[sy * TScreen::screenWidth + sx];
                if (ww::cellText(under) != *c.expect) {   // the text has moved on: leave the cell as it is
                    v->cells.push_back(ww::cellText(under));
                    v->attrs.push_back(under.attribute);
                    continue;
                }
            }
            if (c.bg >= 0) a = TColorAttr(TColorBIOS(c.fg < 0 ? ww::plainInk(c.bg & 15) : c.fg & 15), TColorBIOS(c.bg & 15));
            else {
                const TScreenCell& under = TScreen::screenBuffer[sy * TScreen::screenWidth + sx];
                a = under.attribute;
                TColorRGB mix;
                if (shadeMix(under, mix)) a.setBackground(mix);
                TColorRGB back;
                if (c.fg >= 0) a.setForeground(TColorBIOS(c.fg & 15));
                else if (rgbOf(a.getBackground(), back)) {
                    // fg=auto: black on a light cell, white on a dark one, as 24-bit so no palette can grey it.
                    uint32_t v = back;
                    int lum = (int) (((v >> 16) & 255) * 299 + ((v >> 8) & 255) * 587 + (v & 255) * 114) / 1000;
                    a.setForeground(lum >= 128 ? TColorRGB(0, 0, 0) : TColorRGB(255, 255, 255));
                } else a.setForeground(TColorBIOS(15));
            }
            if (c.other >= 0 && c.fg >= 0 && ww::contrast(c.fg, ww::ega(a.getBackground(), false)) < 3) a.setForeground(TColorBIOS(c.other & 15));
            v->cells.push_back(*c.ch);
            v->attrs.push_back(a);
        }
        TRect r(cells[i].x + ox, cells[i].y + oy, cells[i].x + ox + (int)(j - i), cells[i].y + oy + 1);
        v->setBounds(r);
        i = j;
    }
    for (size_t k = 0; k < used; ++k) {
        TRun* v = g_pool[k];
        if (app->first() != v) v->makeFirst();
        v->show();
    }
}

std::string stateJson() {
    auto now = Clock::now();
    std::ostringstream o;
    const char* tp = std::getenv("WWDOS_TERM_PALETTE");
    o << "{\"palette\":\"" << paletteSource() << "\",\"term_palette\":\"" << (termPalette() && tp ? tp : "") << "\",\"layouts\":" << g_layouts << ",\"ticks\":" << g_ticks << ",\"runs\":" << g_pool.size() << ",\"sprites\":[";
    bool first = true;
    for (auto& s : g_sprites) {
        double px, py; bool done;
        position(s, now, px, py, done);
        int w = 0, h = 0;
        if (!s.frames.empty()) { h = s.tall > 0 ? s.tall : (int)s.frames[0].size(); w = s.wide > 0 ? s.wide : (int)widthOf(s.frames[0]); }
        o << (first ? "" : ",") << "{\"name\":\"" << s.name << "\",\"win\":\"" << s.winId << (s.on.empty() ? "" : "\",\"on\":\"" + s.on) << "\",\"x\":" << std::lround(px)
          << ",\"y\":" << std::lround(py) << ",\"w\":" << w << ",\"h\":" << h << ",\"frames\":" << s.frames.size()
          << ",\"moving\":" << ((s.moving && !done) ? "true" : "false") << ",\"air\":" << s.air << "}";
        first = false;
    }
    o << "]}";
    return o.str();
}

}  // namespace

bool backgroundUnder(const TScreenCell& cell, TColorRGB& out) {
    return shadeMix(cell, out) || rgbOf(cell.attribute.getBackground(), out);
}

const std::vector<TScreenCell>& underneath() {
    size_t n = (size_t)TScreen::screenWidth * TScreen::screenHeight;
    if (!TScreen::screenBuffer) return g_under;
    if (g_under.size() != n) g_under.assign(TScreen::screenBuffer, TScreen::screenBuffer + n);
    // The screen has the truth except where a run covers it; there the last layout's copy stands.
    std::vector<TScreenCell> now(TScreen::screenBuffer, TScreen::screenBuffer + n);
    for (auto* v : g_pool)
        if (v->state & sfVisible)
            for (int x = v->origin.x; x < v->origin.x + v->size.x; ++x) {
                size_t i = (size_t)v->origin.y * TScreen::screenWidth + x;
                if (i < n) now[i] = g_under[i];
            }
    g_under.swap(now);
    return g_under;
}

const std::vector<Bound>& bound() { return g_bound; }

void layout() { if (!g_sprites.empty() || !g_sig.empty() || layer) place(false); }

void again() { if (!g_sig.empty()) place(true); }

void tick() { ++g_ticks; layout(); }

std::string command(const std::string& name, const std::map<std::string, std::string>& kv) {
    auto has = [&](const char* k) { return kv.find(k) != kv.end(); };
    auto str = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    auto num = [&](const char* k, double def) { auto it = kv.find(k); return it == kv.end() ? def : std::atof(it->second.c_str()); };
    if (name == "sprite_state") return stateJson();
    if (name == "sprite_clear" || (name == "sprite" && has("name") && num("gone", 0) != 0)) {
        if (has("name")) {
            std::string n = str("name");
            g_sprites.erase(std::remove_if(g_sprites.begin(), g_sprites.end(), [&](const Sprite& s) { return s.name == n; }), g_sprites.end());
        } else g_sprites.clear();
        place(true);
        return stateJson();
    }
    if (name != "sprite") return "err unknown sprite command";
    if (!has("name")) return "err missing name";
    Sprite* s = find(str("name"));
    const bool isNew = !s;
    if (!s) {
        if (!has("text")) return "err a new sprite needs text";
        g_sprites.emplace_back();
        s = &g_sprites.back();
        s->name = str("name");
    }
    if (has("on")) {
        const Sprite* p = str("on").empty() ? nullptr : find(str("on"));
        std::string wrong;
        if (!str("on").empty() && !p) wrong = "err no sprite " + str("on");
        else if (p && (p == s || !p->on.empty())) wrong = "err a sprite cannot sit on itself, or on one that sits on another";
        if (!wrong.empty()) { if (isNew) g_sprites.pop_back(); return wrong; }
        s->on = str("on");
        s->win = nullptr; s->winId.clear();
        if (p) { s->air = p->air; s->front = p->front; }
        const Sprite copy = *s;                               // drawn after the one it sits on
        g_sprites.erase(g_sprites.begin() + (s - g_sprites.data()));
        g_sprites.push_back(copy);
        s = &g_sprites.back();
    }
    auto now = Clock::now();
    // Where it is now is where a new move starts from.
    double px, py; bool done;
    position(*s, now, px, py, done);
    if (has("text")) parseText(*s, str("text"));
    if (has("fps")) s->fps = (int)num("fps", 0);
    if (has("loop")) s->loop = num("loop", 0) != 0;
    if (has("fg")) s->fg = str("fg") == "auto" ? -1 : (int)num("fg", 7);
    if (has("fg")) { const std::string f = str("fg"); const size_t c = f.find(','); s->other = c == std::string::npos ? -1 : std::atoi(f.c_str() + c + 1); }     // fg=0,14: 14 where 0 cannot be read
    if (has("ink")) s->ink = lines(str("ink"));
    if (has("paper")) s->paper = lines(str("paper"));
    if (has("bg")) s->bg = (int)num("bg", -1);
    if (has("air")) s->air = (int)num("air", 0);
    else if (isNew && str("win").empty() && str("on").empty()) s->air = 1;      // one that belongs to no window is seen wherever it is put
    if (has("clip")) s->clip = num("clip", 0) != 0;
    if (has("solid")) s->solid = num("solid", 0) != 0;
    if (has("tall")) s->tall = std::min(1000, (int)num("tall", 0));
    if (has("wide")) s->wide = std::min(1000, (int)num("wide", 0));
    if (has("show")) s->shown = num("show", 1) != 0;
    bool rebound = false;
    if (has("win")) {
        std::string id = str("win");
        TWindow* w = (id.empty() || !findWindow) ? nullptr : findWindow(id);
        if (!id.empty() && !w) return "err no window " + id;
        rebound = w != s->win;
        s->win = w; s->winId = id;
        if (w) s->on.clear();
    }
    if (has("x") || has("y") || rebound) {
        s->moving = false;
        s->x = num("x", rebound ? 0 : px);
        s->y = num("y", rebound ? 0 : py);
        px = s->x; py = s->y;
    }
    if (has("to_x") || has("to_y")) {
        s->fx = px; s->fy = py;
        s->tx = num("to_x", px); s->ty = num("to_y", py);
        s->ms = (int)num("ms", 0); s->arc = num("arc", 0);
        s->t0 = now; s->moving = true;
    }
    if (has("front")) {   // front=1: draw over the other sprites
        s->front = num("front", 0) != 0;
        Sprite copy = *s;
        std::string n = s->name;
        g_sprites.erase(std::remove_if(g_sprites.begin(), g_sprites.end(), [&](const Sprite& q) { return q.name == n; }), g_sprites.end());
        g_sprites.push_back(copy);
    }
    place(true);
    std::string now1 = stateJson();
    if (has("air") && !s->win && !s->air && now1.back() == '}')      // asked for, and on the bare desk it is not there
        now1.insert(now1.size() - 1, ",\"note\":\"air=0 is seen inside windows only; air=1 on the bare desk too\"");
    return now1;
}

}  // namespace sprites
