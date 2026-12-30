#define Uses_TMenuBar
#define Uses_TMenuItem
#define Uses_TMenu
#define Uses_TSubMenu
#define Uses_TStatusLine
#define Uses_TStatusItem
#define Uses_TStatusDef
#define Uses_TDrawBuffer
#define Uses_TText
#define Uses_TRect
#include <tvision/tv.h>

#include "desk_app.h"
#include "desk_clock.h"
#include "app_chrome.h"
#include "command_params.h"
#include "desk_windows.h"
#include "desk_feature.h"
#include "wwdos_app.h"
#include "dream.h"
#include "ega_theme.h"
#include "llm/base/auth_config.h"
#include "pan_mode.h"
#include "resident_life.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// Chrome as material: when set, the bar shows menuText instead of the menu labels (menus still open by
// hotkey), the kaomoji slot shows kaomojiText, and the status line shows statusText only.
static std::string menuText, kaomojiText, statusText;

static const TColorAttr kBlackOnWhite(TColorRGB(0, 0, 0), TColorRGB(255, 255, 255));

// A run of `width` cells of the view's one row: blanks, then `text` from column `indent`.
static void drawText(TView& v, int x, int indent, int width, const char* text, TColorAttr colour, int maxText = 9999)
{
    TDrawBuffer b;
    b.moveChar(0, ' ', colour, width);
    b.moveStr(indent, text, colour, maxText);
    v.writeBuf(x, 0, width, 1, b);
}

/*---------------------------------------------------------*/
/* TCustomMenuBar - Menu bar with animated kaomoji        */
/*---------------------------------------------------------*/
class TCustomMenuBar : public TMenuBar
{
public:
    enum KaomojiMood {
        NEUTRAL,      // ༼つ◕‿◕‿◕༽つ - Default
        EXCITED,      // ༼つ◉‿◉‿◉༽つ - Tool use, window spawning
        THINKING,     // ༼つ●‿●‿●༽つ - LLM processing
        SLEEPY,       // ༼つ◡‿◡‿◡༽つ - Idle, blinking
        CURIOUS,      // ༼つ○‿○‿○༽つ - User input
        MEMORY,       // ༼つ■‿■‿■༽つ - Symbient memory tool
        GEOMETRIC,    // ༼つ□‿□‿□༽つ - Geometric tool/pattern mode
        SURPRISED     // ༼つ◎‿◎‿◎༽つ - Errors, unexpected events
    };

    TCustomMenuBar(const TRect& bounds, TMenu* aMenu) : TMenuBar(bounds, aMenu) {
        // Start blink timer (3-6 seconds between blinks)
        scheduleNextBlink();
    }
    TCustomMenuBar(const TRect& bounds, TSubMenu& aMenu) : TMenuBar(bounds, aMenu) {
        scheduleNextBlink();
    }

    virtual TColorAttr mapColor(uchar index) noexcept override
    {
        // EGA: Borland grey bar with red hotkeys, straight from the app palette.
        if (ww::isEga()) return TMenuBar::mapColor(index);
        bool plain = index == 1 || index == 3 || index == 4 || index == 6;
        return plain ? kBlackOnWhite : TMenuBar::mapColor(index);
    }

    virtual void draw() override
    {
        if (!menuText.empty()) drawText(*this, 0, 0, size.x, menuText.c_str(), getColor(0x0301));
        else TMenuBar::draw();

        // Update blink state
        auto now = ww::Clock::now();
        if (now >= nextBlinkTime && currentMood == NEUTRAL) {
            isBlinking = true;
            blinkStartTime = now;
        }

        // End blink after 150ms
        if (isBlinking && std::chrono::duration_cast<std::chrono::milliseconds>(now - blinkStartTime).count() > 150) {
            isBlinking = false;
            scheduleNextBlink();
        }

        // Get kaomoji based on current mood and blink state
        // A show's kaomojiText first, then the residents' sleep (resident_life.cpp), then the mood.
        const char* lifeFace = kaomojiText.empty() ? life::kaomoji() : nullptr;
        const char* kaomoji = !kaomojiText.empty() ? kaomojiText.c_str() : (lifeFace ? lifeFace : getKaomojiForState());
        int kaomojiWidth = std::max(12, (int)strwidth(kaomoji) + 1);
        int xPos = size.x - kaomojiWidth;

        // On a narrow screen (a phone) the menus come first: no face over the last menu.
        if (xPos > 1 && xPos >= menusEnd()) drawText(*this, xPos, 0, kaomojiWidth, kaomoji, getColor(0x0301));
    }

    // The first column after the menu labels, as TMenuBar::draw lays them out.
    int menusEnd() const {
        if (!menuText.empty()) return (int) strwidth(menuText.c_str());
        int x = 1;
        if (menu)
            for (TMenuItem* p = menu->items; p; p = p->next)
                if (p->name) x += cstrlen(p->name) + 2;
        return x;
    }

    void setMood(KaomojiMood mood, int durationMs = 2000) {
        currentMood = mood;
        if (durationMs > 0) {
            moodEndTime = ww::Clock::now() + std::chrono::milliseconds(durationMs);
        }
    }

    void update() {
        // Revert to neutral after mood duration
        auto now = ww::Clock::now();
        if (currentMood != NEUTRAL && now >= moodEndTime) {
            currentMood = NEUTRAL;
        }
        drawView();
    }

private:
    KaomojiMood currentMood = NEUTRAL;
    bool isBlinking = false;
    std::chrono::steady_clock::time_point blinkStartTime;
    std::chrono::steady_clock::time_point nextBlinkTime;
    std::chrono::steady_clock::time_point moodEndTime;

    void scheduleNextBlink() {
        // Random blink interval: 3-6 seconds
        int interval = 3000 + (rand() % 3000);
        nextBlinkTime = ww::Clock::now() + std::chrono::milliseconds(interval);
    }

    const char* getKaomojiForState() {
        // Blink overrides mood
        if (isBlinking || dream::on()) return "༼つ-‿-‿-༽つ";

        switch(currentMood) {
            case EXCITED:    return "༼つ◉‿◉‿◉༽つ";
            case THINKING:   return "༼つ●‿●‿●༽つ";
            case SLEEPY:     return "༼つ◡‿◡‿◡༽つ";
            case CURIOUS:    return "༼つ○‿○‿○༽つ";
            case MEMORY:     return "༼つ■‿■‿■༽つ";
            case GEOMETRIC:  return "༼つ□‿□‿□༽つ";
            case SURPRISED:  return "༼つ◎‿◎‿◎༽つ";
            case NEUTRAL:
            default:         return "༼つ◕‿◕‿◕༽つ";
        }
    }
};

/*---------------------------------------------------------*/
/* TCustomStatusLine - Status line with white hotkeys     */
/*---------------------------------------------------------*/
class TCustomStatusLine : public TStatusLine
{
public:
    TCustomStatusLine(const TRect& bounds, TStatusDef& aDefs) : TStatusLine(bounds, aDefs) {}

    // Every key passes here first, so a program in front gets the F keys it named before the desk's own use of them.
    virtual void handleEvent(TEvent& event) override
    {
        if (deskapp::takesKey(event)) return clearEvent(event);
        TStatusLine::handleEvent(event);
    }

    virtual TColorAttr mapColor(uchar index) noexcept override
    {
        // The status line uses different indices than the menu bar.
        bool plain = !ww::isEga() && index >= 1 && index <= 4;
        return plain ? kBlackOnWhite : TStatusLine::mapColor(index);
    }

    virtual void draw() override
    {
        if (!statusText.empty()) {
            drawText(*this, 0, 0, size.x, statusText.c_str(), getColor(0x0301));
            return;
        }
        TStatusLine::draw();
        drawApiIndicator();
        drawLlmIndicator();
        drawLife();
        drawPan();
    }

private:
    // The first column after the status items, as TStatusLine::draw lays them out.
    int itemsEnd() const {
        int x = 0;
        for (TStatusItem* p = items; p; p = p->next)
            if (p->text) x += cstrlen(p->text) + 2;
        return x;
    }
    bool fits(int x) const { return x >= 1 && x >= itemsEnd(); }

    // "PAN x,y" at the far left of the right-hand indicators while the camera is away from home.
    void drawPan()
    {
        TPoint at = pan::offset();
        if (!at.x && !at.y) return;
        std::string s = "PAN " + std::to_string(at.x) + "," + std::to_string(at.y);
        int len = (int)s.size();
        std::string lw = life::statusWord();
        int x = size.x - 22 - (lw.empty() ? 0 : (int)strwidth(lw.c_str()) + 2) - len - 2;
        if (fits(x)) drawText(*this, x, 1, len + 2, s.c_str(), getColor(0x0301));
    }

    // The residents' state and what they are reading, left of the LLM indicator (resident_life.cpp). A sentence that
    // does not fit beside the status items covers all but the first of them, and is cut when even that is too narrow.
    void drawLife()
    {
        std::string s = life::statusWord();
        if (s.empty()) return;
        int right = size.x - 21, left = itemsEnd();
        if (right < left) right = size.x;       // too narrow for the indicators: they are not drawn
        int len = (int)strwidth(s.c_str());
        if (len + 2 > right - left && len > 5 && items && items->text) left = cstrlen(items->text) + 2;
        len = std::min(len, right - left - 2);
        if (len >= 5) drawText(*this, right - len - 2, 1, len + 2, s.c_str(), getColor(0x0301), len);
    }

    // A word in one EGA colour or its RGB stand-in, `fromRight` cells before its own length from the right edge.
    void drawIndicator(const char* label, int ega, TColorRGB rgb, int fromRight)
    {
        int len = (int)strlen(label), x = size.x - len - fromRight;
        TColorAttr attr = ww::isEga() ? TColorAttr(ww::egaRGB(ega), ww::egaRGB(7)) : TColorAttr(rgb, TColorRGB(255, 255, 255));
        if (fits(x)) drawText(*this, x, 0, len + 1, label, attr);
    }

    void drawLlmIndicator()   // "LLM AUTH" / "LLM KEY" / "LLM OFF", left of the API indicator
    {
        const AuthConfig& auth = AuthConfig::instance();
        const char* label = auth.modeName();
        switch (auth.mode()) {
            case AuthMode::ClaudeCode: drawIndicator(label, 2, TColorRGB(0, 160, 0), 10); break;     // green
            case AuthMode::ApiKey:     drawIndicator(label, 6, TColorRGB(180, 140, 0), 10); break;   // amber
            case AuthMode::NoAuth:     drawIndicator(label, 4, TColorRGB(180, 50, 50), 10); break;   // red
        }
    }

    void drawApiIndicator()
    {
        auto* app = dynamic_cast<TWwdosApp*>(TApplication::application);
        auto status = app ? app->getIpcStatus() : ApiIpcServer::ConnectionStatus{};
        if (status.api_active)     drawIndicator("API ON", 2, TColorRGB(0, 160, 0), 1);         // green
        else if (status.listening) drawIndicator("API IDLE", 8, TColorRGB(120, 120, 120), 1);   // grey
        else                       drawIndicator("API OFF", 4, TColorRGB(180, 50, 50), 1);      // red
    }
};

TMenuBar* newMenuBar(const TRect& bounds, TSubMenu& menu) { return new TCustomMenuBar(bounds, menu); }
TStatusLine* newStatusLine(const TRect& bounds, TStatusDef& defs) { return new TCustomStatusLine(bounds, defs); }

// Takes a bar away, or brings it back, and gives the desktop the rows the bars leave. The windows keep their places on
// the desktop, so without the menu bar they stand one row higher on the screen.
static void showBar(TView* bar, bool on)
{
    TDeskTop* desk = TProgram::deskTop;
    if (!bar || !desk || on == ((bar->state & sfVisible) != 0)) return;
    if (!on) bar->hide();
    auto rows = [](TView* v) { return v && (v->state & sfVisible) ? v->size.y : 0; };
    TRect r = TProgram::application->getExtent();
    r.a.y += rows(TProgram::menuBar) + (on && bar == TProgram::menuBar ? bar->size.y : 0);
    r.b.y -= rows(TProgram::statusLine) + (on && bar == TProgram::statusLine ? bar->size.y : 0);
    std::vector<std::pair<TWindow*, uchar>> grow;       // a window would grow with the desktop
    for (TWindow* w : ww::deskWindows()) { grow.push_back({w, (uchar) w->growMode}); w->growMode = 0; }
    desk->changeBounds(r);
    for (auto& g : grow) g.first->growMode = g.second;
    if (on) bar->show();
    ww::redrawDeep(TProgram::application);
}

// The front window's frame as the others have it, for a film in which no window is the chosen one.
static bool g_calmFront = false;
static void calmFront(TWwdosApp&)
{
    if (!g_calmFront) return;
    for (TWindow* w : ww::deskWindows())
        if (w->frame && (w->frame->state & sfActive)) { w->frame->state &= ~sfActive; w->frame->drawView(); }
}
static void setCalmFront(bool calm)
{
    g_calmFront = calm;
    TView* front = TProgram::deskTop ? TProgram::deskTop->current : nullptr;
    if (auto* w = calm ? nullptr : dynamic_cast<TWindow*>(front)) if (w->frame && (w->state & sfActive)) { w->frame->state |= sfActive; w->frame->drawView(); }
}

WW_DESK_FEATURE(calm_front) { f.tick = calmFront; }

// chrome_set: part = "menu" | "status" | "kaomoji" | "front"; empty text restores the original, show=0 takes the bar away.
std::string api_chrome_set(TWwdosApp&, const Params& p)
{
    const std::string which = p.str("part"), text = p.str("text");
    if (which == "front") {
        if (!p.has("show")) return "err part=front show=0 (no window looks chosen) or show=1";
        setCalmFront(!p.on("show"));
        return "ok";
    }
    if (p.has("show")) {
        if (which != "menu" && which != "status") return "err only the menu, the status line and the look of the front window can be put away";
        showBar(which == "menu" ? (TView*) TProgram::menuBar : (TView*) TProgram::statusLine, p.on("show"));
        if (!p.has("text")) return "ok";
    }
    if (which == "menu") menuText = text;
    else if (which == "kaomoji") kaomojiText = text;
    else if (which == "status") statusText = text;
    else if (which == "reset") {
        menuText.clear(); kaomojiText.clear(); statusText.clear();
        setCalmFront(false);
        showBar(TProgram::menuBar, true);
        showBar(TProgram::statusLine, true);
    }
    else return "err unknown chrome part (menu|status|kaomoji|front|reset)";
    if (TProgram::menuBar) TProgram::menuBar->drawView();
    if (TProgram::statusLine) TProgram::statusLine->drawView();
    return "ok";
}
