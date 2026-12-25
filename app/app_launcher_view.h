// The Applications window: a grid of apps under category tabs. Enter or a double click opens one.
#ifndef APP_LAUNCHER_VIEW_H
#define APP_LAUNCHER_VIEW_H

#include "art_view.h"

class TAppGridView;
class TTabBar;

class TAppLauncherWindow : public TWindow, public ww::Describable {
public:
    explicit TAppLauncherWindow(const TRect& bounds);
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;
    void handleEvent(TEvent& event) override;

private:
    void showCategory();
    TTabBar* tabs;
    TAppGridView* grid;
};

TWindow* createAppLauncherWindow(const TRect& bounds);

#endif // APP_LAUNCHER_VIEW_H
