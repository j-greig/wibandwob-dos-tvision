// The timer, the keys and the window every animated picture shares (art_view.h).
#include "art_view.h"
#include "desk_clock.h"

namespace {
std::vector<TArtView*>& late() { static std::vector<TArtView*> v; return v; }   // ticked in this step, not drawn yet
}

void TArtView::drawLate() {
    std::vector<TArtView*> views;
    views.swap(late());
    for (auto* v : views) v->drawView();
}

TArtView::~TArtView() {
    stop();
    late().erase(std::remove(late().begin(), late().end(), this), late().end());
}

TArtView::TArtView(const TRect& bounds, const char* kind, unsigned periodMs, int palettes)
    : TView(bounds), kind(kind), periodMs(periodMs), palettes(palettes) {
    options |= ofSelectable;
    growMode = gfGrowHiX | gfGrowHiY;
    eventMask |= evBroadcast | evKeyboard;
}

void TArtView::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);
    if (ev.what == evBroadcast) {
        if (ev.message.command != cmTimerExpired || !timer || ev.message.infoPtr != timer) return;
        if (hidden) return stop();
        step();
        if (ww::clockStepping()) {                  // several ticks in one step show only the last picture
            if (std::find(late().begin(), late().end(), this) == late().end()) late().push_back(this);
            clearEvent(ev);
            return;
        }
    } else if (ev.what != evKeyDown || !press(ev.keyDown)) return;
    drawView();
    clearEvent(ev);
}

bool TArtView::press(const KeyDownEvent& k) {
    const char ch = k.charScan.charCode;
    if (key(ch)) {}
    else if (ch == ' ') { if (timer) stop(); else start(); }
    else if (palettes && (ch == 'p' || ch == 'P')) paletteIndex = (paletteIndex + 1) % palettes;
    else if (palettes && (ch == 'o' || ch == 'O')) paletteIndex = (paletteIndex + palettes - 1) % palettes;
    else return false;
    return true;
}

void TArtView::setState(ushort state, Boolean enable) {
    TView::setState(state, enable);
    if (!(state & sfExposed)) return;
    if (!enable) { hidden = true; return; }         // the timer ends at its next tick, unless the view is back by then
    const bool same = hidden && timer && size == shown;
    hidden = false;
    shown = size;
    if (!same) { restart(); start(); }              // a terminal that says its size again must not start every picture over
    drawView();
}

void TArtView::changeBounds(const TRect& bounds) {
    TView::changeBounds(bounds);
    drawView();
}

std::string TArtView::running() const {
    return std::string(", ") + (timer ? "running" : "stopped") + " every " + std::to_string(periodMs) + " ms";
}

void TTileWindow::changeBounds(const TRect& b) {
    const bool onlyMoved = b.b - b.a == size;
    TWindow::changeBounds(b);
    if (onlyMoved) return;                          // the window keeps its picture, and the picture goes on
    setState(sfExposed, True);
    redraw();
}

void TTileWindow::setTitle(const std::string& text) {
    delete[] (char*)title;
    title = ww::blank(text) ? nullptr : newStr(text);
    if (frame) frame->drawView();
}

TScrollBar* TTileWindow::sideBar(TRect& rest) {
    TRect r = rest;
    r.a.x = --rest.b.x;
    auto* bar = new TScrollBar(r);
    bar->growMode = gfGrowLoX | gfGrowHiX | gfGrowHiY;
    insert(bar);
    return bar;
}

namespace {
class TArtWindow : public TTileWindow {
public:
    TArtWindow(const TRect& r, const char* title, TArtView* (*make)(const TRect&))
        : TWindowInit(&TWindow::initFrame), TTileWindow(r, title), view(make(inside())) { insert(view); }
private:
    TArtView* view;
};
}

TWindow* artWindow(const TRect& bounds, const char* title, TArtView* (*make)(const TRect&)) {
    return new TArtWindow(bounds, title, make);
}

static TArtView* artIn(TWindow* w) {
    TView* first = w ? w->first() : nullptr;
    for (TView* v = first; v; v = v->next == first ? nullptr : v->next)
        if (auto* a = dynamic_cast<TArtView*>(v)) return a;
    return nullptr;
}
const char* artKind(TWindow* w) { TArtView* a = artIn(w); return a ? a->kind : nullptr; }
void artOtherwise(TWindow* w) { if (TArtView* a = artIn(w)) a->otherwise(); }
