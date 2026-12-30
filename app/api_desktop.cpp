// The desk itself: theme, wallpaper texture and colour, gallery mode. command_registry.cpp declares the api_* functions.

#define Uses_TScreenCell
#define Uses_TText
#define Uses_TGroup
#include "desk_clock.h"
#include "dream.h"
#include "wwdos_app.h"

#include "core/json_utils.h"
#include "ega_theme.h"
#include "screen_text.h"
#include "wibwob_background.h"

#include <tvision/internal/codepage.h>
#include <algorithm>

std::string api_set_theme_mode(TWwdosApp&, const std::string& mode) {
    if (mode != "light" && mode != "dark")
        return "err invalid theme mode";
    return "ok";
}

// Switch the whole desktop between the black-and-white palette and the Borland EGA
// colours, live. The desktop pattern follows (EGA blue hatch; back to the preset it
// had before EGA on the way out). dark_pastel keeps the mono palette.
std::string api_set_theme_variant_sweep(TWwdosApp& app, const std::string& variant, int sweepMs) {
    ww::Theme t;
    const bool dreamt = variant == "dream";     // the EGA colours with the dream layer over them (dream.h)
    if (!ww::parseTheme(dreamt ? "ega" : variant, t))
        return "err invalid theme variant (monochrome|dark_pastel|ega|dream)";
    dream::turn(dreamt);
    static std::string preEgaPreset = "default";
    bool wasEga = ww::isEga();
    ww::setTheme(t);
    if (auto* bg = dynamic_cast<TWibWobBackground*>(app.deskTop->background)) {
        // With a sweep the desktop must not repaint all at once: change it without drawing.
        bool draw = sweepMs <= 0;
        if (t == ww::Theme::Ega && !wasEga) {
            std::string cur = bg->getPresetName();
            if (cur != "ega") preEgaPreset = cur == "custom" ? "default" : cur;
            bg->setPreset("ega", draw);
        } else if (t != ww::Theme::Ega && wasEga && bg->getPresetName() == "ega") {
            bg->setPreset(preEgaPreset, draw);
        }
    }
    if (sweepMs <= 0) {
        app.sweepOn_ = false;
        ww::redrawDeep(&app);
        return "ok";
    }
    // Window buffers hold the old colours; drop them, then let idle() paint band by band.
    ww::freeBuffersDeep(&app);
    app.sweepOn_ = true;
    app.sweepT0_ = ww::Clock::now();
    app.sweepMs_ = sweepMs;
    app.sweepDone_ = 0;
    app.stepSweep();
    return "ok";
}

std::string api_set_theme_variant(TWwdosApp& app, const std::string& variant) {
    return api_set_theme_variant_sweep(app, variant, 0);
}

std::string api_reset_theme(TWwdosApp& app) {
    return api_set_theme_variant(app, "monochrome");
}

void TWwdosApp::stepSweep()
{
    if (!sweepOn_) return;
    int rows = size.y;
    auto el = std::chrono::duration_cast<std::chrono::milliseconds>(
        ww::Clock::now() - sweepT0_).count();
    int target = sweepMs_ > 0 ? (int)std::min<long long>(rows, (long long)rows * el / sweepMs_ + 1) : rows;
    if (target > sweepDone_) {
        // A window about to rebuild its buffer must repaint every cell (terminal views
        // otherwise copy only changed cells, and a film may have drawn since the drop).
        deskTop->forEach([](TView* v, void*) {
            auto* g = dynamic_cast<TGroup*>(v);
            if (g && !g->buffer) ww::runRepaintHook(v);
        }, nullptr);
        TRect saved = clip;
        clip = TRect(0, sweepDone_, size.x, target);
        redraw();
        clip = saved;
        sweepDone_ = target;
    }
    if (sweepDone_ >= rows) sweepOn_ = false;
}

static TWibWobBackground* wallpaper() { return dynamic_cast<TWibWobBackground*>(TProgram::deskTop->background); }
static const char* const kNoWallpaper = "err no TWibWobBackground";

// The texture is one code page 437 byte in the app and UTF-8 in JSON.
std::string desktopChar() { return ww::cellText(TScreenCell((uchar) wallpaper()->getPattern(), TColorAttr{})); }

std::string api_desktop_preset(TWwdosApp&, const std::string& preset)
{
    auto* bg = wallpaper();
    if (!bg) return kNoWallpaper;
    for (auto& p : getDesktopPresets())
        if (preset == p.name) { bg->setPreset(preset); return "ok"; }
    std::string names;
    for (auto& p : getDesktopPresets()) names += std::string(names.empty() ? "" : "|") + p.name;
    return "err unknown preset (" + names + ")";
}

std::string api_desktop_texture(TWwdosApp&, const std::string& ch)
{
    auto* bg = wallpaper();
    if (!bg) return kNoWallpaper;
    if (ch.empty()) return "err empty char";
    // One byte is a code page 437 glyph; more is the same glyph in UTF-8.
    char byte = ch.size() == 1 ? ch[0] : tvision::CpTranslator::fromUtf8(TStringView(ch.data(), TText::next(ch)));
    if (!byte) return "err char is not in code page 437";
    bg->setTexture(byte);
    return "ok";
}

std::string api_desktop_color(TWwdosApp&, int fg, int bg_color)
{
    auto* bg = wallpaper();
    if (!bg) return kNoWallpaper;
    if (fg < 0 || fg > 15 || bg_color < 0 || bg_color > 15) return "err color out of range 0-15";
    bg->setColor(static_cast<uchar>(fg), static_cast<uchar>(bg_color));
    return "ok";
}

// Gallery mode hides the menu bar and the status line and gives their rows to the desk.
std::string api_desktop_gallery(TWwdosApp& app, bool on)
{
    if (!app.menuBar || !app.statusLine) return "err no chrome views";
    app.galleryMode_ = on;
    app.menuBar->setState(sfVisible, !on);
    app.statusLine->setState(sfVisible, !on);
    TRect r = app.getExtent();
    if (!on) { ++r.a.y; --r.b.y; }
    app.deskTop->changeBounds(r);
    app.deskTop->drawView();
    return "ok";
}

std::string api_desktop_get(TWwdosApp& app)
{
    auto* bg = wallpaper();
    if (!bg) return "{}";
    return "{\"char\":\"" + json_escape(desktopChar()) + "\",\"fg\":" + std::to_string((int) bg->getFg()) +
           ",\"bg\":" + std::to_string((int) bg->getBg()) + ",\"gallery\":" + (app.galleryMode_ ? "true" : "false") +
           ",\"preset\":\"" + bg->getPresetName() + "\"}";
}

std::string api_get_canvas_size(TWwdosApp&)
{
    const TPoint end = TProgram::deskTop->getBounds().b;
    const std::string w = std::to_string(end.x), h = std::to_string(end.y);
    // desk_row: the screen row of the desktop's row 0, which window and pointer rows count from.
    return "{\"width\":" + w + ",\"height\":" + h + ",\"cols\":" + w + ",\"rows\":" + h +
           ",\"desk_row\":" + std::to_string(TProgram::deskTop->origin.y) + "}";
}
