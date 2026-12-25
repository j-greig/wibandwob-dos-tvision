// A read-only text file, word-wrapped over the desk's own background unless the window or theme has a colour.
#ifndef TRANSPARENT_TEXT_VIEW_H
#define TRANSPARENT_TEXT_VIEW_H

#define Uses_TScroller
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TBackground
#include "art_view.h"
#include "ega_theme.h"
#include <tvision/tv.h>

class TTransparentTextView : public TScroller, public ww::Describable {
public:
    TTransparentTextView(const TRect& bounds, TScrollBar* bar, const std::string& filePath);
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;
    void draw() override;
    void handleEvent(TEvent& event) override;
    void changeBounds(const TRect& bounds) override;

    const std::string fileName;

private:
    void wrap();
    std::vector<std::string> fileLines, shown;
};

class TTransparentTextWindow : public TTileWindow {
public:
    TTransparentTextWindow(const TRect& bounds, const std::string& title, const std::string& filePath);
    const std::string& getFilePath() const { return textView->fileName; }
    WW_COLOUR_PALETTE_OVERRIDE
private:
    TTransparentTextView* textView;
};

#endif // TRANSPARENT_TEXT_VIEW_H
