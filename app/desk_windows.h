// Walking the desktop's windows. The child list is circular and changes when a window closes, so the
// walk collects the windows first, front to back.
#pragma once

#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TWindow
#include <tvision/tv.h>

#include <map>
#include <string>
#include <vector>

namespace ww {

inline std::vector<TWindow*> deskWindows()
{
    std::vector<TWindow*> out;
    if (!TProgram::deskTop) return out;
    for (TView* v = TProgram::deskTop->first(); v; v = v->nextView())
        if (auto* w = dynamic_cast<TWindow*>(v)) out.push_back(w);
    return out;
}

// Closes a window, whatever is going on. While a dialog or a menu is open, code of the window may be waiting for its answer:
// then the window leaves the desk at once and is taken apart when the dialog has gone (api_windows.cpp). final: also one
// that says it is not ready to close.
void closeWindow(TWindow* w, bool final = false);
void takeApartClosed();   // from idle()

// Where a window on its way stands between the cells (desk_glide.cpp): its x and y with their fractions. False for one at rest.
bool betweenCells(TWindow* w, double& x, double& y);

// A command puts the window somewhere else: it is not on its way any more (desk_glide.cpp).
void stopGlide(TWindow* w);

// The camera goes to x, y: at once, or in ms= with ease= and delay= as a glide (desk_glide.cpp). Answers pan_state.
std::string panTo(const std::map<std::string, std::string>& kv, int x, int y);

// The front-most window of a class, or nullptr.
template <class T> T* frontWindow()
{
    for (TWindow* w : deskWindows())
        if (auto* t = dynamic_cast<T*>(w)) return t;
    return nullptr;
}

// The first view of a class inside a group, or nullptr.
template <class T> T* childView(TGroup* g)
{
    if (!g) return nullptr;
    for (TView* v = g->first(); v; v = v->nextView())
        if (auto* t = dynamic_cast<T*>(v)) return t;
    return nullptr;
}

// A rectangle in the middle of the desk, no larger than the desk.
inline TRect centred(const TRect& desk, int width, int height)
{
    int dw = desk.b.x - desk.a.x, dh = desk.b.y - desk.a.y;
    width = width < dw ? width : dw;
    height = height < dh ? height : dh;
    if (width < 10) width = 10;
    if (height < 6) height = 6;
    int left = desk.a.x + (dw - width) / 2, top = desk.a.y + (dh - height) / 2;
    return TRect(left, top, left + width, top + height);
}

}  // namespace ww
