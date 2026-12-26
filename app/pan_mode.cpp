#define Uses_TEvent
#define Uses_TKeys
#define Uses_TRect
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TStatusLine
#define Uses_TWindow
#include <tvision/tv.h>

#include "desk_clock.h"
#include "pan_mode.h"
#include "desk_sprites.h"
#include "desk_windows.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace pan {

struct State {
    int x = 0, y = 0; bool dragging = false; TPoint last = {0, 0};
    bool armed = false, touched = false;  // touch pan: a plain press on bare desk, then whether it moved
    int pendX = 0, pendY = 0;          // drag cells waiting for the next frame
    double remX = 0, remY = 0;         // wheel cells still to travel (eased over frames)
    std::chrono::steady_clock::time_point lastFrame;
    long steps = 0; double lastUs = 0, maxUs = 0;   // panBy count and cost, reported by pan_state
    std::vector<std::pair<TWindow*, TRect>> keep;   // window bounds saved when the terminal is resized
    TRect keepDesk;
};
static State g;

static bool pinned(TWindow* w)
{
    if (!w || (w->state & sfModal)) return true;
    TRect ext = TProgram::deskTop->getExtent();
    return w->getBounds() == ext;   // zoomed to the whole desk
}

TPoint offset() { TPoint p; p.x = g.x; p.y = g.y; return p; }
void setOffset(int x, int y) { g.x = x; g.y = y; }
void forgetBounds() { g.keep.clear(); }

void panBy(int dx, int dy)
{
    if ((!dx && !dy) || !TProgram::deskTop) return;
    // One step = new bounds for every window, then one redraw of the desk. Window contents are
    // buffered, so the redraw copies buffers; moveTo per window redrew the desk once per window.
    auto t0 = std::chrono::steady_clock::now();
    for (TWindow* w : ww::deskWindows()) {
        if (pinned(w)) continue;
        TRect r = w->getBounds();
        r.move(-dx, -dy);
        w->setBounds(r);
    }
    TProgram::deskTop->redraw();   // drawView would copy the desk's cached buffer, which is stale
    g.lastUs = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
    g.maxUs = std::max(g.maxUs, g.lastUs); ++g.steps;
    g.x += dx; g.y += dy;
    sprites::layout();
    if (TProgram::statusLine) TProgram::statusLine->drawView();
}

void panTo(int x, int y) { panBy(x - g.x, y - g.y); }

// Windows can be dragged up past the desk's top edge (Turbo Vision's default stops them there).
static void relaxDrag()
{
    for (TWindow* w : ww::deskWindows()) w->dragMode &= ~(dmLimitLoX | dmLimitLoY | dmLimitHiX | dmLimitHiY);
}

static std::string stateJson()
{
    bool any = false;
    int ax = 0, ay = 0, bx = 0, by = 0, n = 0;
    for (TWindow* w : ww::deskWindows()) {
        if (w->state & sfModal) continue;
        int x0 = w->origin.x + g.x, y0 = w->origin.y + g.y;
        int x1 = x0 + w->size.x, y1 = y0 + w->size.y;
        if (!any) { ax = x0; ay = y0; bx = x1; by = y1; any = true; }
        else { ax = std::min(ax, x0); ay = std::min(ay, y0); bx = std::max(bx, x1); by = std::max(by, y1); }
        ++n;
    }
    std::ostringstream os;
    os << "{\"x\":" << g.x << ",\"y\":" << g.y << ",\"windows\":" << n
       << ",\"steps\":" << g.steps << ",\"last_us\":" << (long)g.lastUs << ",\"max_us\":" << (long)g.maxUs;
    if (TProgram::deskTop) os << ",\"view\":{\"x\":" << g.x << ",\"y\":" << g.y
                              << ",\"w\":" << TProgram::deskTop->size.x << ",\"h\":" << TProgram::deskTop->size.y << "}";
    if (any) os << ",\"world_bounds\":{\"x\":" << ax << ",\"y\":" << ay << ",\"w\":" << (bx - ax) << ",\"h\":" << (by - ay) << "}";
    else os << ",\"world_bounds\":null";
    os << "}";
    return os.str();
}

static bool altHeld(const TEvent& e) { return (e.mouse.controlKeyState & (kbLeftAlt | kbRightAlt)) != 0; }
static bool shiftHeld(const TEvent& e) { return (e.mouse.controlKeyState & kbShift) != 0; }

// True when the screen point p is on the desk (not the menu bar or status line), over a window or not.
static bool onDesk(TPoint p)
{
    if (!TProgram::deskTop) return false;
    return TProgram::deskTop->getExtent().contains(TProgram::deskTop->makeLocal(p));
}

// True when p is on the desk and no window covers it.
static bool bareDesk(TPoint p)
{
    if (!onDesk(p)) return false;
    TPoint l = TProgram::deskTop->makeLocal(p);
    TView* hit = TProgram::deskTop->firstThat([](TView* v, void* arg) -> Boolean {
        return (v->state & sfVisible) && dynamic_cast<TWindow*>(v) && v->getBounds().contains(*(TPoint*) arg);
    }, &l);
    return hit == nullptr;
}

// Touch pan: a phone has no Alt key, so a plain drag on bare desk pans too. On below 80 columns,
// or always with WWDOS_TOUCH_PAN=1; WWDOS_TOUCH_PAN=0 turns it off.
static bool touchPan()
{
    static int env = [] { const char* v = std::getenv("WWDOS_TOUCH_PAN"); return v && *v ? (*v == '0' ? 0 : 1) : -1; }();
    if (env >= 0) return env == 1;
    return TProgram::deskTop && TProgram::deskTop->size.x < 80;
}

// Applies waiting motion at most once per frame (8 ms). Drag cells are applied whole; wheel cells
// are eased: each frame travels 35% of what is left, at least one cell, so a flick slows to a stop.
static void frame()
{
    bool moving = g.pendX || g.pendY || std::fabs(g.remX) >= 1 || std::fabs(g.remY) >= 1;
    TProgram::eventTimeoutMs = moving ? 8 : 20;
    if (!moving) { g.remX = g.remY = 0; return; }
    auto now = ww::Clock::now();
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - g.lastFrame).count() < 8) return;
    g.lastFrame = now;
    auto ease = [](double& rem) {
        if (std::fabs(rem) < 1) return 0;
        int take = (int)std::lround(rem * 0.35);
        if (take == 0) take = rem > 0 ? 1 : -1;
        rem -= take;
        return take;
    };
    int dx = g.pendX + ease(g.remX), dy = g.pendY + ease(g.remY);
    g.pendX = g.pendY = 0;
    panBy(dx, dy);
}

// The desk is a viewport, so a terminal resize must show more or less of the world and leave every
// window's size and place alone. Turbo Vision scales windows with the desk (gfGrowRel), and
// TProgram::getEvent handles cmScreenChanged itself, so the bounds are saved before each base getEvent
// and put back after it when the desk's size changed.
void beforeEvent()
{
    if (!TProgram::deskTop) return;
    g.keep.clear();
    g.keepDesk = TProgram::deskTop->getExtent();
    for (TWindow* w : ww::deskWindows()) g.keep.push_back({w, w->getBounds()});
}
void afterEvent()
{
    if (!TProgram::deskTop || TProgram::deskTop->getExtent() == g.keepDesk) return;
    const std::vector<TWindow*> open = ww::deskWindows();
    for (auto& k : g.keep) {
        TWindow* w = k.first;
        if (std::find(open.begin(), open.end(), w) == open.end()) continue;   // closed by the event
        if ((w->state & sfModal) || k.second == g.keepDesk) continue;         // zoomed: follow the desk
        if (w->getBounds() == k.second) continue;
        bool vis = (w->state & sfVisible) != 0;
        if (vis) w->hide();
        w->changeBounds(k.second);   // locate() would clamp to the desk
        if (vis) w->show();
    }
    TProgram::deskTop->redraw();
}

// Called at the end of TWwdosApp::getEvent: Alt+left-drag anywhere on the desk pans (windows do not get that drag), Alt+wheel pans.
// Consumed events become evNothing. Plain drags and clicks pass through unchanged.
void handleInput(TEvent& e)
{
    if (e.what == evMouseDown) relaxDrag();
    struct AtExit { ~AtExit() { frame(); } } atExit;
    if (g.dragging) {
        if (e.what == evMouseMove || e.what == evMouseAuto) {
            g.pendX += g.last.x - e.mouse.where.x; g.pendY += g.last.y - e.mouse.where.y;
            g.last = e.mouse.where;
            e.what = evNothing;
        } else if (e.what == evMouseUp) {
            g.dragging = false;
            e.what = evNothing;
        }
        return;
    }
    if (g.armed) {
        // The press went through to the desk (a click there still works); a move makes it a pan.
        if (e.what == evMouseMove || e.what == evMouseAuto) {
            if (e.mouse.where.x != g.last.x || e.mouse.where.y != g.last.y) {
                g.touched = true;
                g.pendX += g.last.x - e.mouse.where.x; g.pendY += g.last.y - e.mouse.where.y;
                g.last = e.mouse.where;
            }
            e.what = evNothing;
            return;
        }
        if (e.what == evMouseUp) {
            if (g.touched) e.what = evNothing;
            g.armed = g.touched = false;
            return;
        }
        if (e.what == evMouseDown) g.armed = g.touched = false;
    }
    if (e.what == evMouseDown && (e.mouse.buttons & mbLeftButton) && !altHeld(e) && touchPan() && bareDesk(e.mouse.where)) {
        g.armed = true; g.touched = false;
        g.last = e.mouse.where;
        return;
    }
    if (e.what == evMouseDown && (e.mouse.buttons & mbLeftButton) && altHeld(e) && onDesk(e.mouse.where)) {
        g.dragging = true;
        g.last = e.mouse.where;
        e.what = evNothing;
        return;
    }
    if (e.what == evMouseWheel && altHeld(e)) {
        const int step = 3;
        int w = e.mouse.wheel;
        bool horiz = shiftHeld(e);
        if (w == mwLeft) g.remX -= step * 2;
        else if (w == mwRight) g.remX += step * 2;
        else if (w == mwUp) { if (horiz) g.remX -= step * 2; else g.remY -= step; }
        else if (w == mwDown) { if (horiz) g.remX += step * 2; else g.remY += step; }
        e.what = evNothing;
    }
}

} // namespace pan

std::string api_pan(int dx, int dy) { pan::panBy(dx, dy); return pan::stateJson(); }
std::string api_pan_to(int x, int y) { pan::panTo(x, y); return pan::stateJson(); }
std::string api_pan_state() { return pan::stateJson(); }
int api_pan_x() { return pan::g.x; }
int api_pan_y() { return pan::g.y; }
