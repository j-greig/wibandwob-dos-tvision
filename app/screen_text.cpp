// The screen as text (screen_text.h).
#include "desk_clock.h"
#include "screen_text.h"
#include "desk_feature.h"
#include "core/json_utils.h"
#include <tvision/internal/codepage.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <ctime>

namespace ww {

static const uint32_t kEga[16] = {0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
                           0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff};

// The nearest of the sixteen; a colour that is one of them is itself.
uint8_t ega(TColor c, bool ink) {
    if (c.isBIOS()) return (uint8_t)(c.asBIOS() & 15);
    if (c.isDefault()) return ink ? 7 : 0;
    const uint32_t v = c.isRGB() ? c.asRGB() : TColorConversion::XTerm256toRGB(c.asXTerm());
    int best = 0;
    long least = 1L << 30;
    for (int i = 0; i < 16; ++i) {
        const long r = (long)(kEga[i] >> 16) - (long)(v >> 16 & 255), g = (long)(kEga[i] >> 8 & 255) - (long)(v >> 8 & 255), b = (long)(kEga[i] & 255) - (long)(v & 255);
        const long d = r * r + g * g + b * b;
        if (d < least) { least = d; best = i; }
    }
    return (uint8_t)best;
}

namespace {

std::string sgrColour(TColor c, bool fg) {
    if (c.isDefault()) return fg ? "39" : "49";
    if (c.isRGB()) {
        uint32_t v = (uint32_t) c.asRGB();
        return std::string(fg ? "38;2;" : "48;2;") + std::to_string((v >> 16) & 255) + ";" + std::to_string((v >> 8) & 255) + ";" +
               std::to_string(v & 255);
    }
    if (c.isXTerm()) return std::string(fg ? "38;5;" : "48;5;") + std::to_string(c.asXTerm());
    int b = c.asBIOS() & 15;
    static const int ansi[8] = {0, 4, 2, 6, 1, 5, 3, 7};   // BIOS order to ANSI order
    int a = ansi[b & 7];
    return std::to_string((b & 8 ? (fg ? 90 : 100) : (fg ? 30 : 40)) + a);
}

const TScreenCell* screenRow(int y) { return TScreen::screenBuffer + (size_t)y * TScreen::screenWidth; }

ScreenCast g_desk;
std::chrono::steady_clock::time_point g_deskStart;
double g_deskPeriod = 0, g_deskNext = 0;
double deskSeconds() { return std::chrono::duration<double>(ww::Clock::now() - g_deskStart).count(); }

}  // namespace

std::string cellText(const TScreenCell& cell) {
    TStringView t = cell.character.getText();
    unsigned char c = t.empty() ? 0 : (unsigned char) t[0];
    if (c == 0) return " ";
    if (t.size() == 1 && (c < 0x20 || c >= 0x80)) {
        // a code page 437 byte, as Turbo Vision keeps the old glyphs
        TScreenCharacter u;
        u.initWithMultiByteChar(tvision::CpTranslator::toPackedUtf8(c));
        t = u.getText();
        return std::string(t.data(), t.size());
    }
    return std::string(t.data(), t.size());
}

std::string cellsAnsi(const TScreenCell* cells, int count) {
    std::string out, last;
    for (int x = 0; x < count; ++x) {
        const TScreenCell& c = cells[x];
        if (c.character.isWideCharTrail()) continue;
        std::string sgr = sgrColour(c.attribute.getForeground(), true) + ";" + sgrColour(c.attribute.getBackground(), false);
        if (sgr != last) { out += "\x1b[0;" + sgr + "m"; last = sgr; }
        out += cellText(c);
    }
    return out;
}

std::string screenText() {
    std::string out;
    if (!TScreen::screenBuffer) return out;
    for (int y = 0; y < TScreen::screenHeight; ++y) {
        for (int x = 0; x < TScreen::screenWidth; ++x) {
            const TScreenCell& c = screenRow(y)[x];
            if (!c.character.isWideCharTrail()) out += cellText(c);
        }
        out += '\n';
    }
    return out;
}

std::string screenAnsi() {
    std::string out;
    if (!TScreen::screenBuffer) return out;
    for (int y = 0; y < TScreen::screenHeight; ++y) out += cellsAnsi(screenRow(y), TScreen::screenWidth) + "\x1b[0m\n";
    return out;
}

std::string ScreenCast::open(const std::string& where, const std::string& title) {
    if (file) return "err already recording to " + path;
    file = std::fopen(where.c_str(), "w");
    if (!file) return "err cannot write " + where + ": " + std::strerror(errno);
    path = where;
    width = TScreen::screenWidth;
    height = TScreen::screenHeight;
    frames = 0;
    last.clear();
    std::fprintf(file, "{\"version\": 2, \"width\": %d, \"height\": %d, \"timestamp\": %ld, "
                       "\"title\": \"%s\", \"env\": {\"TERM\": \"xterm-256color\"}}\n",
                 width, height, (long) std::time(nullptr), json_escape(title).c_str());
    frame(0);
    return "";
}

void ScreenCast::frame(double seconds) {
    if (!file || !TScreen::screenBuffer) return;
    if (TScreen::screenWidth != width || TScreen::screenHeight != height) return;
    std::string out;
    for (int y = 0; y < height; ++y) {
        const TScreenCell* row = screenRow(y);
        if (!last.empty() && std::equal(row, row + width, last.begin() + (size_t)y * width)) continue;
        out += "\x1b[" + std::to_string(y + 1) + ";1H" + cellsAnsi(row, width);
    }
    last.assign(TScreen::screenBuffer, TScreen::screenBuffer + (size_t)width * height);
    if (out.empty()) return;
    std::fprintf(file, "[%.6f, \"o\", \"%s\"]\n", seconds, json_escape(out).c_str());
    ++frames;
}

void ScreenCast::note(double seconds, char kind, const std::string& what) {
    if (file) std::fprintf(file, "[%.6f, \"%c\", \"%s\"]\n", seconds, kind, json_escape(what).c_str());
}

void ScreenCast::close() {
    if (file) std::fclose(file);
    file = nullptr;
}

void (*beforeDeskRecord)() = nullptr;

std::string deskRecord(const std::string& action, const std::string& file, int fps) {
    if (action == "start") {
        if (file.empty()) return "err missing file";
        if (fps < 1 || fps > 30) return "err fps goes from 1 to 30";
        if (beforeDeskRecord) beforeDeskRecord();
        std::string err = g_desk.open(file, "WibWob-DOS");
        if (!err.empty()) return err;
        g_deskStart = ww::Clock::now();
        g_deskPeriod = 1.0 / fps;
        g_deskNext = g_deskPeriod;
    } else if (action == "stop") {
        if (!g_desk.on()) return "err not recording";
        g_desk.frame(deskSeconds());
        g_desk.close();
    } else if (action != "state") return "err action is start, stop or state";
    return std::string("{\"recording\":") + (g_desk.on() ? "true" : "false") + ",\"file\":\"" + json_escape(g_desk.path) +
           "\",\"frames\":" + std::to_string(g_desk.frames) + ",\"seconds\":" + std::to_string(g_desk.on() ? deskSeconds() : 0.0) + "}";
}

void deskRecordTick() {
    if (!g_desk.on()) return;
    double now = deskSeconds();
    if (now < g_deskNext) return;
    featuresScreenShow();   // a film shows the layers over the screen too (desk_feature.h)
    g_desk.frame(now);
    featuresScreenLift();
    while (g_deskNext <= now) g_deskNext += g_deskPeriod;
}

void deskRecordMark(const std::string& what) { g_desk.note(deskSeconds(), 'm', what); }

}  // namespace ww
