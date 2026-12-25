// A page of written score that moves: faces cycle, waves turn over, a ribbon of tokens scrolls.
#ifndef ANIMATED_SCORE_VIEW_H
#define ANIMATED_SCORE_VIEW_H

#include "art_view.h"

class TAnimatedScoreView : public TArtView {
public:
    explicit TAnimatedScoreView(const TRect& bounds) : TArtView(bounds, "score", 120) {}
    void draw() override;
    std::string describeState() const override;
    bool openBackgroundPaletteDialog();     // false when it was cancelled

private:
    bool press(const KeyDownEvent& key) override;
    void setBackground(int index);          // one of 16, wrapping

    int bgIndex {0};
    TColorAttr textAttr {0x07};
};

TWindow* createAnimatedScoreWindow(const TRect& bounds);

#endif // ANIMATED_SCORE_VIEW_H
