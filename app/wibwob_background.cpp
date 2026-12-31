#define Uses_TBackground
#define Uses_TDrawBuffer
#define Uses_TMenuBox
#define Uses_TMenu
#define Uses_TMenuItem
#define Uses_TEvent
#define Uses_TKeys
#define Uses_TRect
#define Uses_TGroup
#define Uses_TView
#include <tvision/tv.h>

#include "wibwob_background.h"

#include <vector>

// The numbers app_commands.h gives them
static const ushort cmDeskPresetBase = 260;
static const ushort cmDeskGallery = 271;   // 260..270 are the presets (ega_solid is 270)

TWibWobBackground::TWibWobBackground(const TRect& bounds, char aPattern, uchar aFg, uchar aBg) noexcept
    : TBackground(bounds, aPattern),
      fgColor(aFg),
      bgColor(aBg)
{
    eventMask |= evMouseDown;
}

void TWibWobBackground::setTexture(char ch)
{
    pattern = ch;
    drawView();
}

void TWibWobBackground::setColor(uchar fg, uchar bg)
{
    fgColor = fg;
    bgColor = bg;
    useRgb_ = false;
    drawView();
}

void TWibWobBackground::setPreset(const std::string& name, bool draw)
{
    for (auto& p : getDesktopPresets()) {
        if (name == p.name) {
            pattern = p.pattern;
            fgColor = p.fg;
            bgColor = p.bg;
            useRgb_ = p.useRgb;
            rgbFg_ = p.rgbFg;
            rgbBg_ = p.rgbBg;
            if (draw) drawView();
            return;
        }
    }
}

std::string TWibWobBackground::getPresetName() const
{
    for (auto& p : getDesktopPresets()) {
        if (p.pattern == pattern && p.fg == fgColor && p.bg == bgColor
            && p.useRgb == useRgb_ && p.rgbFg == rgbFg_ && p.rgbBg == rgbBg_)
            return p.name;
    }
    return "custom";
}

void TWibWobBackground::handleEvent(TEvent& event)
{
    if (event.what == evMouseDown && event.mouse.buttons == 0x02) {
        // Build preset submenu
        const auto& presets = getDesktopPresets();
        TMenuItem* last = nullptr;
        // Build in reverse so linked list is in order
        for (int i = (int)presets.size() - 1; i >= 0; --i) {
            auto* item = new TMenuItem(presets[i].name,
                cmDeskPresetBase + i, kbNoKey, hcNoContext, nullptr, last);
            last = item;
        }
        TMenu* presetSub = new TMenu(*last);

        TMenu* popup = new TMenu(
            *new TMenuItem("~P~reset", kbNoKey, presetSub, hcNoContext,
            new TMenuItem("~G~allery Mode", cmDeskGallery, kbNoKey, hcNoContext, nullptr,
            nullptr)));

        // event.mouse.where is in owner (desktop) coords
        TRect ownerExt = owner->getExtent();
        TRect r(event.mouse.where.x, event.mouse.where.y,
                ownerExt.b.x, ownerExt.b.y);

        TMenuBox* box = new TMenuBox(r, popup, nullptr);
        ushort cmd = owner->execView(box);
        destroy(box);

        if (cmd >= cmDeskPresetBase && cmd < cmDeskPresetBase + (ushort)presets.size()) {
            setPreset(presets[cmd - cmDeskPresetBase].name);
        } else if (cmd == cmDeskGallery) {
            // Broadcast gallery toggle to app
            TEvent galEvt = {};
            galEvt.what = evCommand;
            galEvt.message.command = cmDeskGallery;
            putEvent(galEvt);
        }

        clearEvent(event);
        return;
    }
    TBackground::handleEvent(event);
}

bool (*TWibWobBackground::floor)(int, TScreenCell*, int) = nullptr;
void (*TWibWobBackground::over)(int, TScreenCell*, int) = nullptr;

void TWibWobBackground::rowOf(int y, TScreenCell* row, int width) const
{
    if (floor && floor(y, row, width)) return;
    for (int x = 0; x < width; ++x) { row[x].character = (uchar) pattern; row[x].attribute = baseAttr(); }
}

void TWibWobBackground::draw()
{
    if (!floor && !over) {
        TDrawBuffer b;
        b.moveChar(0, pattern, baseAttr(), size.x);
        writeLine(0, 0, size.x, size.y, b);
        return;
    }
    std::vector<TScreenCell> row(size.x);
    for (int y = 0; y < size.y; ++y) {
        rowOf(y, row.data(), size.x);
        if (over) over(y, row.data(), size.x);
        writeBuf(0, y, size.x, 1, row.data());
    }
}
