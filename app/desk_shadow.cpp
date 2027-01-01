// Shadows on the desktop alone: window_shadow on=desk. Turbo Vision's own shadow also falls on the windows behind, where it cuts
// a dark line through what they show. These are laid over the finished floor, so no window ever has one on it.
#define Uses_TDeskTop
#define Uses_TProgram
#define Uses_TWindow
#include "desk_shadow.h"

#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_windows.h"
#include "floors.h"

#include <algorithm>
#include <set>
#include <sstream>

extern TPoint shadowSize;
extern TColorAttr shadowAttr;

namespace {

TWwdosApp* g_app = nullptr;
bool g_all = false;                   // every window, those that open later too
std::set<const TWindow*> g_some;      // these; with g_all, all but these
std::string g_seen;                   // where they stood when the floor was last drawn

std::vector<TRect> casting() {
    std::vector<TRect> out;
    if (!g_all && g_some.empty()) return out;
    std::set<const TWindow*> here;
    for (TWindow* w : ww::deskWindows()) {
        const bool named = g_some.count(w) != 0;
        if (named) here.insert(w);
        if (named != g_all && (w->state & sfVisible) && !(w->state & sfShadow)) out.push_back(w->getBounds());
    }
    g_some.swap(here);                // a closed window's address can be a new one's
    return out;
}

void lay(int y, TScreenCell* row, int width) {
    for (const TRect& r : casting()) {
        if (y < r.a.y + shadowSize.y || y >= r.b.y + shadowSize.y) continue;
        for (int x = std::max(0, r.a.x + shadowSize.x); x < std::min(width, r.b.x + shadowSize.x); ++x) {
            TColorAttr& a = row[x].attribute;
            if (a.getStyle() & slWindowShadow) continue;
            const auto style = a.getStyle();
            a = a.getBackground().toBIOS(false) == 0 ? shadowAttr.reversed() : shadowAttr;      // as Turbo Vision's own
            a.setStyle(style | slWindowShadow);
        }
    }
}

void look() {                         // the floor again, when a window that casts has moved
    TDeskTop* desk = TProgram::deskTop;
    if (!desk || !desk->background) return;
    std::ostringstream now;
    for (const TRect& r : casting()) now << r.a.x << ',' << r.a.y << ',' << r.b.x << ',' << r.b.y << ' ';
    if (now.str() == g_seen) return;
    g_seen = now.str();
    desk->background->drawView();
}

}  // namespace

void ww::deskShadow(TWindow* w, bool on) {
    if (!w) { g_all = on; g_some.clear(); }
    else if (on != g_all) g_some.insert(w);
    else g_some.erase(w);
    ww::underOver(lay, g_all || !g_some.empty());
    g_seen = "-";
    look();
}

WW_DESK_FEATURE(desk_shadow) {
    f.start = [](TWwdosApp& app) { g_app = &app; };
    f.tick = [](TWwdosApp&) { look(); };
    f.screenShow = [] { if (TProgram::deskTop && !TProgram::deskTop->lockFlag) look(); };      // desk_frame and a flush see it where it is now
    f.keepDesk = []() -> std::string {
        std::string out = g_all ? "all" : "";
        if (!g_all) for (const TWindow* w : g_some) { const std::string id = ww::deskIdOf(*g_app, const_cast<TWindow*>(w)); if (!id.empty()) out += (out.empty() ? "" : " ") + id; }
        return out;
    };
    f.openDesk = [](TWwdosApp& app, const std::string& kept, const std::map<std::string, std::string>& ids) {
        if (kept == "all") { ww::deskRun(app, "window_shadow", {{"id", "all"}, {"on", "desk"}}); return; }
        std::istringstream in(kept);
        for (std::string was; in >> was;) { const auto now = ids.find(was); if (now != ids.end()) ww::deskRun(app, "window_shadow", {{"id", now->second}, {"on", "desk"}}); }
    };
}
