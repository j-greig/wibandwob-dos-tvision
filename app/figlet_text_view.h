// FIGlet lettering in a window: rendered to fit its width, with a right-click menu for the font,
// the text and the window's own frame, shadow and title.
#ifndef FIGLET_TEXT_VIEW_H
#define FIGLET_TEXT_VIEW_H

#include "art_view.h"
#include "ega_theme.h"

// Used by both the view (right-click) and the app (Edit menu).
static const ushort cmFigletEditText    = 350;
static const ushort cmFigletMoreFonts   = 351;
static const ushort cmFigletCatFontBase = 400;  // 400..599: an index into figlet::allFontsSorted()

class TFigletTextView : public TView, public ww::Describable {
public:
    TFigletTextView(const TRect& bounds, const std::string& text, const std::string& font);
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;
    void draw() override;
    void handleEvent(TEvent& event) override;
    void changeBounds(const TRect& bounds) override;

    void setText(const std::string& s) { text = s; render(); }
    void setFont(const std::string& s) { font = s; render(); }
    void setFgColor(TColorRGB c) { fg = c; drawView(); }
    void setBgColor(TColorRGB c) { bg = c; drawView(); }
    const std::string& getText() const { return text; }
    const std::string& getFont() const { return font; }
    TColorRGB getFgColor() const { return fg; }
    TColorRGB getBgColor() const { return bg; }

    void showEditTextDialog();
    void showFontListDialog();

private:
    void render();
    void showFontMenu(TPoint where);

    std::string text, font;
    std::vector<std::string> lettering;
    TColorRGB fg {0xFFFFFF}, bg {0x000000};
};

class TFigletTextWindow : public TTileWindow {
public:
    TFigletTextWindow(const TRect& bounds, const std::string& text, const std::string& font = "standard",
                      bool frameless = false, bool shadowless = false);
    void handleEvent(TEvent& event) override;
    TFigletTextView* getFigletView() { return figletView; }
    bool isFrameless() const { return frameless; }
    WW_COLOUR_PALETTE_OVERRIDE

private:
    TRect room() { return frameless ? getExtent() : inside(); }     // what the lettering fills
    void showWindowMenu(TPoint where);

    TFigletTextView* figletView;
    bool frameless;
    std::string savedTitle;
};

#endif // FIGLET_TEXT_VIEW_H
