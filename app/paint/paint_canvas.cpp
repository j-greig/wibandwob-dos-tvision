#include "paint_canvas.h"

#include <algorithm>
#include <cstdlib>

namespace {

int clamp(int v, int count) { return std::max(0, std::min(count - 1, v)); }

// The glyph for each mask of quarters.
const char* const kQuarters[16] = {" ", "▘", "▝", "▀", "▖", "▞", "▚", "▛", "▗", "▞", "▚", "▜", "▄", "▙", "▟", "█"};
// The nearest whole or half block, for the exports.
const char* const kNearText[16] = {" ", "▌", "▐", "▀", "▌", "▌", "▌", "▌", "▐", "▌", "▐", "▌", "▄", "▌", "▌", "█"};
const char* const kNearAnsi[16] = {" ", "▀", "▀", "▀", "▄", "▌", "▀", "▀", "▄", "▀", "▐", "▀", "▄", "▀", "▀", "█"};

// One letter of UTF-8 from at on, which moves past it.
uint32_t nextLetter(TStringView s, size_t& at) {
    const unsigned char c = (unsigned char)s[at++];
    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    uint32_t code = more ? c & (0x3F >> more) : c;
    for (; more && at < s.size() && ((unsigned char)s[at] & 0xC0) == 0x80; --more) code = code << 6 | ((unsigned char)s[at++] & 0x3F);
    return code;
}
std::string utf8(uint32_t c) {
    if (c < 0x80) return std::string(1, c < 32 || c == 127 ? ' ' : (char)c);
    std::string s;
    if (c < 0x800) s += (char)(0xC0 | c >> 6);
    else if (c < 0x10000) s += (char)(0xE0 | c >> 12);
    else { s += (char)(0xF0 | c >> 18); s += (char)(0x80 | (c >> 12 & 0x3F)); }
    if (c >= 0x800) s += (char)(0x80 | (c >> 6 & 0x3F));
    return s += (char)(0x80 | (c & 0x3F));
}

struct Shown { std::string glyph; uint8_t fg, bg; };

// A cell's text is over its halves, which are over its quarters, except that the quarter modes show quarters
// first and the text mode shows only text.
Shown shown(const PaintCell& c, PixelMode mode, uint8_t bg) {
    if (c.textChar) return {utf8(c.textChar), c.textFg, c.textBg};
    const bool quarterMode = mode == PixelMode::Quarter || mode == PixelMode::HalfX;
    if (mode != PixelMode::Text) {
        if ((c.uOn || c.lOn) && !(c.qMask && quarterMode)) {
            if (!c.lOn) return {"\xDF", c.uFg, bg};
            if (!c.uOn) return {"\xDC", c.lFg, bg};
            if (c.uFg == c.lFg) return {"\xDB", c.uFg, bg};
            return {"\xDF", c.uFg, c.lFg};
        }
        if (mode == PixelMode::HalfX && c.qMask == 0x5) return {"▌", c.qFg, bg};
        if (mode == PixelMode::HalfX && c.qMask == 0xA) return {"▐", c.qFg, bg};
        if (c.qMask) return {kQuarters[c.qMask & 0x0F], c.qFg, bg};
    }
    return {" ", 7, bg};
}

// A cell in an export, and its ink.
struct Plain { std::string glyph; int fg; };
Plain plain(const PaintCell& c, const char* const (&quarters)[16]) {
    if (c.textChar) return {c.textChar == PaintCell::kRest ? std::string() : utf8(c.textChar), c.textFg};
    if (c.uOn) return {c.lOn ? "█" : "▀", c.uFg};
    if (c.lOn) return {"▄", c.lFg};
    if (c.qMask) return {quarters[c.qMask & 0x0F], c.qFg};
    return {" ", -1};
}

} // namespace

uint32_t letterOfByte(unsigned char c) {
    static const char* const high =
        "ÇüéâäàåçêëèïîìÄÅÉæÆôöòûùÿÖÜ¢£¥₧ƒáíóúñÑªº¿⌐¬½¼¡«»░▒▓│┤╡╢╖╕╣║╗╝╜╛┐└┴┬├─┼╞╟╚╔╩╦╠═╬╧╨╤╥╙╘╒╓╫╪┘┌█▄▌▐▀"
        "αßΓπΣσµτΦΘΩδ∞φε∩≡±≥≤⌠⌡÷≈°∙·√ⁿ²■ ";
    static const std::vector<uint32_t> letters = [] { std::vector<uint32_t> v; for (size_t at = 0; high[at];) v.push_back(nextLetter(high, at)); return v; }();
    return c < 128 ? c : letters[c - 128];
}

TPaintCanvasView::TPaintCanvasView(const TRect& bounds)
    : TView(bounds), cols(std::max(1, size.x)), rows(std::max(1, size.y)), stride(cols), cells(cols * rows) {
    options |= ofFramed | ofSelectable;
    growMode = gfGrowHiX | gfGrowHiY;
    eventMask |= evKeyboard | evMouseDown | evMouseUp | evMouseAuto | evMouseMove;
}

void TPaintCanvasView::clear() {
    cells.assign(cells.size(), PaintCell());
    drawView();
}

uint8_t TPaintCanvasView::quarters() const {
    if (mode == PixelMode::HalfX) return xSub ? 0x2 | 0x8 : 0x1 | 0x4;
    return (ySub ? 0x4 : 0x1) << xSub;
}

void TPaintCanvasView::put(int x, int y, bool on) {
    if (!onCanvas(x, y)) return;
    PaintCell& c = cellAt(x, y);
    if (mode == PixelMode::HalfX || mode == PixelMode::Quarter) {
        if (on) { c.qMask |= quarters(); c.qFg = fg; }
        else c.qMask &= ~quarters();
        return;
    }
    const bool half = mode == PixelMode::HalfY;
    if (!half || !ySub) { c.uOn = on; c.uFg = fg; }
    if (!half || ySub) { c.lOn = on; c.lFg = fg; }
}

void TPaintCanvasView::toggle() {
    PaintCell& c = cellAt(curX, curY);
    switch (mode) {
        case PixelMode::Text:
            if (c.textChar) c.textChar = 0;
            else { c.textChar = '#'; c.textFg = fg; c.textBg = bg; }
            break;
        case PixelMode::Full:  put(curX, curY, !(c.uOn && c.lOn)); break;
        case PixelMode::HalfY: put(curX, curY, !(ySub ? c.lOn : c.uOn)); break;
        default:               put(curX, curY, !(c.qMask & quarters()));
    }
    drawView();
}

void TPaintCanvasView::draw() {
    const TColorAttr blank((uint8_t)(bg << 4 | 0x07));
    for (int y = 0; y < size.y; ++y) {
        TDrawBuffer b;
        b.moveChar(0, ' ', blank, size.x);
        for (int x = 0; y < rows && x < std::min(size.x, cols); ++x) {
            const PaintCell& c = cellAt(x, y);
            if (c.textChar == PaintCell::kRest && x && strwidth(utf8(cellAt(x - 1, y).textChar)) == 2) continue;
            const Shown s = shown(c.textChar == PaintCell::kRest ? PaintCell() : c, mode, bg);
            TColorAttr colour((uint8_t)(s.bg << 4 | (s.fg & 0x0F)));
            if ((state & sfFocused) && x == curX && y == curY) colour = colour.reversed();
            b.moveStr(x, s.glyph, colour);
        }
        writeLine(0, y, size.x, 1, b);
    }
    if (statusView) statusView->drawView();
}

void TPaintCanvasView::moveCursor(int x, int y) {
    curX = clamp(x, cols);
    curY = clamp(y, rows);
}

// A key for the text tool, which writes at the cursor.
bool TPaintCanvasView::typed(const KeyDownEvent& key) {
    const char ch = key.charScan.charCode;
    if (ch == '\b' || key.keyCode == kbBack) {
        moveCursor(curX - 1, curY);
        PaintCell& c = cellAt(curX, curY);
        if (c.textChar == PaintCell::kRest && curX) { c.textChar = 0; moveCursor(curX - 1, curY); }
        PaintCell& gone = cellAt(curX, curY);
        gone.textChar = 0; gone.textFg = 7; gone.textBg = 0;
    } else if (ch == '\r' || ch == '\n') {
        moveCursor(0, curY + 1);
    } else if (key.textLength > 1 || (ch >= 32 && ch < 127)) {
        size_t at = 0;
        const PaintCell under = cellAt(curX, curY);             // a block under a letter stays
        const int wide = letter(curX, curY, key.textLength > 1 ? nextLetter(key.getText(), at) : (uint32_t)ch, fg, bg);
        PaintCell& c = cellAt(curX, curY);
        c.uOn = under.uOn; c.lOn = under.lOn; c.qMask = under.qMask;
        moveCursor(curX + wide, curY);
    } else return false;
    drawView();
    return true;
}

void TPaintCanvasView::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);
    if (ev.what == evKeyDown) {
        int dx = 0, dy = 0;
        switch (ev.keyDown.keyCode) {
            case kbLeft:  dx = -1; break;
            case kbRight: dx = 1; break;
            case kbUp:    dy = -1; break;
            case kbDown:  dy = 1; break;
        }
        if (dx || dy) {
            moveCursor(curX + dx, curY + dy);
            if ((ev.keyDown.controlKeyState & kbAltShift) && tool == PaintTool::Pencil) put(curX, curY, true);
            drawView();
        }
        else if (tool == PaintTool::Text && typed(ev.keyDown)) {}
        else if (ev.keyDown.charScan.charCode == ' ') toggle();
        else if (ev.keyDown.keyCode == kbTab) { ySub ^= 1; drawView(); }
        else if (ev.keyDown.charScan.charCode == ',') { xSub ^= 1; drawView(); }
        else return;
        clearEvent(ev);
    } else if (ev.what == evMouseDown || ev.what == evMouseMove) {
        if (ev.what == evMouseDown) select();       // or the tool panel would keep the keys
        const TPoint at = makeLocal(ev.mouse.where);
        moveCursor(at.x, at.y);
        const bool right = ev.mouse.buttons & mbRightButton;
        if (tool == PaintTool::Pencil || tool == PaintTool::Eraser) {
            if (right || (ev.mouse.buttons & mbLeftButton))
                put(curX, curY, tool == PaintTool::Pencil && !right);
        } else if (ev.what == evMouseDown && tool != PaintTool::Text) {
            dragging = true;
            fromX = curX; fromY = curY; eraseDrag = right;
        }
        drawView();
        clearEvent(ev);
    } else if (ev.what == evMouseUp) {
        if (dragging && tool == PaintTool::Line) putLine(fromX, fromY, curX, curY, eraseDrag);
        if (dragging && tool == PaintTool::Rect) putRect(fromX, fromY, curX, curY, eraseDrag);
        dragging = false;
        clearEvent(ev);
    }
}

// What a smaller size hides is kept, and there again when the canvas grows.
void TPaintCanvasView::changeBounds(const TRect& bounds) {
    TView::changeBounds(bounds);
    const int kept = (int)cells.size() / stride, wide = std::max(stride, size.x), high = std::max(kept, size.y);
    if (wide != stride || high != kept) {
        std::vector<PaintCell> larger(wide * high);
        for (int y = 0; y < kept; ++y) std::copy_n(cells.begin() + y * stride, stride, larger.begin() + y * wide);
        cells = std::move(larger);
        stride = wide;
    }
    cols = std::max(1, size.x);
    rows = std::max(1, size.y);
    moveCursor(curX, curY);
}

void TPaintCanvasView::sizeLimits(TPoint& min, TPoint& max) {
    TView::sizeLimits(min, max);
    min.x = 16; min.y = 6;
}

void TPaintCanvasView::setState(ushort aState, Boolean enable) {
    TView::setState(aState, enable);
    if (aState & (sfFocused | sfActive)) drawView();
}

void TPaintCanvasView::putLine(int x0, int y0, int x1, int y1, bool erase) {
    const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put(x0, y0, !erase);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
    drawView();
}

void TPaintCanvasView::putRect(int x0, int y0, int x1, int y1, bool erase) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    for (int x = x0; x <= x1; ++x) { put(x, y0, !erase); put(x, y1, !erase); }
    for (int y = y0; y <= y1; ++y) { put(x0, y, !erase); put(x1, y, !erase); }
    drawView();
}

void TPaintCanvasView::putCell(int x, int y, uint8_t fgColor, uint8_t) {
    if (!onCanvas(x, y)) return;
    PaintCell& c = cellAt(x, y);
    c.uOn = c.lOn = true;
    c.qMask = 0x0F;
    c.uFg = c.lFg = c.qFg = fgColor;
    c.textChar = 0;
    drawView();
}

int TPaintCanvasView::letter(int x, int y, uint32_t code, uint8_t fgColor, uint8_t bgColor) {
    const int wide = strwidth(utf8(code));
    for (int k = 0; k < wide; ++k) if (onCanvas(x + k, y)) {
        PaintCell& c = cellAt(x + k, y);
        c.textChar = k ? PaintCell::kRest : code; c.textFg = fgColor; c.textBg = bgColor;
        c.uOn = c.lOn = false;
        c.qMask = 0;
    }
    return wide;
}

void TPaintCanvasView::putText(int x, int y, const std::string& text, uint8_t fgColor, uint8_t bgColor) {
    for (size_t at = 0; at < text.size();) x += letter(x, y, nextLetter(text, at), fgColor, bgColor);
    drawView();
}

int TPaintCanvasView::stamp(int x, int y, const std::vector<std::string>& lines, uint8_t fgColor, uint8_t bgColor) {
    int written = 0;
    for (const std::string& line : lines) {
        int to = x;
        for (size_t at = 0; at < line.size();) {
            const uint32_t code = nextLetter(line, at);
            if (code == ' ' || !code) { ++to; continue; }
            written += onCanvas(to, y);
            to += letter(to, y, code, fgColor, bgColor);
        }
        ++y;
    }
    drawView();
    return written;
}

int TPaintCanvasView::putGrid(int x, int y, int w, int h, const std::string& chars, const std::string& attrs) {
    int written = 0;
    const size_t total = std::min({chars.size(), attrs.size(), (size_t)std::max(0, w) * std::max(0, h)});
    for (size_t i = 0; i < total; ++i) {
        const int px = x + (int)(i % w), py = y + (int)(i / w);
        if (!onCanvas(px, py)) continue;
        PaintCell& c = cellAt(px, py);
        c.textChar = chars[i] ? letterOfByte((unsigned char)chars[i]) : ' ';
        c.textFg = attrs[i] & 0x0F;
        c.textBg = (uint8_t)attrs[i] >> 4;
        c.uOn = c.lOn = false;
        c.qMask = 0;
        ++written;
    }
    drawView();
    return written;
}

std::string TPaintCanvasView::exportText() const {
    std::string out;
    for (int y = 0; y < rows; ++y, out += '\n')
        for (int x = 0; x < cols; ++x) out += plain(cellAt(x, y), kNearText).glyph;
    return out;
}

std::string TPaintCanvasView::exportAnsi() const {
    std::string out;
    for (int y = 0; y < rows; ++y, out += "\x1b[0m\n")
        for (int x = 0; x < cols; ++x) {
            const PaintCell& c = cellAt(x, y);
            const Plain p = plain(c, kNearAnsi);
            if (p.fg >= 0) out += "\x1b[38;5;" + std::to_string(p.fg) + "m";
            if (c.textChar) out += "\x1b[48;5;" + std::to_string(c.textBg) + "m";
            out += p.glyph;
        }
    return out;
}
