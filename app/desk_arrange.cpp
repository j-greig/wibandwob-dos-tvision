// See desk_arrange.h.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TWindow
#define Uses_TView
#include "desk_arrange.h"
#include "core/words.h"

#include "desk_feature.h"
#include "desk_mosh.h"
#include "resident_life.h"
#include "text_editor_view.h"
#include "core/json_utils.h"

#include <algorithm>
#include <cstdio>

extern int api_pan_x();
extern int api_pan_y();

namespace arrange {

std::vector<TWindow*> windows() {
    std::vector<TWindow*> out;
    TDeskTop* d = TProgram::deskTop;
    if (!d || !d->first()) return out;
    TView* v = d->first();
    do {
        auto* w = dynamic_cast<TWindow*>(v);
        if (w && (w->state & sfVisible) && !(w->state & sfModal) && !deskmosh::isShard(w) && !life::isBootWindow(w) &&
            !life::isDreamWindow(w))
            out.push_back(w);
        v = v->next;
    } while (v != d->first());
    return out;
}

static std::string idOf(TWindow* w) { return resident::hooks().idOf ? resident::hooks().idOf(w) : ""; }

TWindow* find(const std::string& id) {
    for (TWindow* w : windows()) if (idOf(w) == id) return w;
    return nullptr;
}

TWindow* called(const std::string& name) {
    if (TWindow* w = find(name)) return w;
    for (TWindow* w : windows()) if (core::lower(titleOf(w)) == core::lower(name)) return w;
    return nullptr;
}

bool number(TWindow* w, const std::string& what, int& out) {
    if (!w || what.size() != 1) return false;
    switch (what[0]) {
        case 'x': out = w->origin.x; return true;
        case 'y': out = w->origin.y; return true;
        case 'w': out = w->size.x; return true;
        case 'h': out = w->size.y; return true;
        default: return false;
    }
}

bool isZoomed(TWindow* w) {
    TPoint mn, mx;
    w->sizeLimits(mn, mx);
    return w->size == mx && !(mn == mx);   // TWindow::zoom's own test; a window of one size only is never zoomed
}

std::string titleOf(TWindow* w) {
    const char* t = w->getTitle(0);
    return t ? t : "";
}

Place placeOf(TWindow* w) {
    Place p;
    p.id = idOf(w);
    p.type = resident::hooks().typeOf ? resident::hooks().typeOf(w) : "window";
    p.title = titleOf(w);
    p.zoomed = isZoomed(w);
    p.normal = p.zoomed ? w->zoomRect : w->getBounds();
    p.normal.move(api_pan_x(), api_pan_y());
    return p;
}

void put(TWindow* w, TRect r) {
    if (w->getBounds() == r || r.b.x <= r.a.x || r.b.y <= r.a.y) return;
    TPoint mn, mx;
    w->sizeLimits(mn, mx);
    TPoint sz = r.b - r.a;
    if (sz.x >= mn.x && sz.y >= mn.y && sz.x <= mx.x && sz.y <= mx.y) { w->locate(r); return; }
    // locate() would clamp the size (cursors and pixels are smaller, a world window can be larger).
    bool vis = (w->state & sfVisible) != 0;
    if (vis) w->hide();
    w->changeBounds(r);
    if (vis) w->show();
}

void put(TWindow* w, const Place& p) {
    TRect r = p.normal;
    r.move(-api_pan_x(), -api_pan_y());
    if (!p.zoomed) { put(w, r); return; }
    if (!isZoomed(w)) w->zoom();
    w->zoomRect = r;
}

resident::Who changerOf(const std::string& id, const std::vector<std::string>& words) {
    std::vector<resident::ActRecord> acts;
    resident::lastActs(400, acts);
    for (auto a = acts.rbegin(); a != acts.rend(); ++a) {
        if (a->window != id) continue;
        for (auto& w : words) {
            if (a->what.compare(0, w.size(), w) != 0) continue;
            resident::Who who{a->actor, resident::Source::App};
            resident::parseSource(a->source, who.source);
            return who;
        }
    }
    return resident::Who{"app", resident::Source::App};
}

std::string showText(TWwdosApp& app, const std::string& title, const std::vector<std::string>& lines) {
    TRect desk = TProgram::deskTop->getExtent();
    int w = (int)title.size() + 12, h = std::min(std::max((int)lines.size() + 2, 6), desk.b.y);
    std::string text;
    for (auto& l : lines) {
        w = std::max(w, (int)strwidth(l.c_str()) + 3);   // the frame and the editor's scroll bar
        text += (text.empty() ? "" : "\n") + l;
    }
    w = std::min(std::max(w, 24), desk.b.x);
    int x = (desk.b.x - w) / 2, y = (desk.b.y - h) / 2;
    TWindow* win = createTextEditorWindow(TRect(x, y, x + w, y + h), title.c_str());
    std::string id = ww::deskInsert(app, win);
    if (auto* e = dynamic_cast<TTextEditorWindow*>(win)) e->getEditorView()->sendText(text, "replace");
    return id;
}


std::string named(const std::string& id, const std::string& title) {
    return title.empty() ? id : id + " \"" + title + "\"";
}

std::string rectWords(const TRect& r) {
    return std::to_string(r.a.x) + "," + std::to_string(r.a.y) + " " + std::to_string(r.b.x - r.a.x) + "x" +
           std::to_string(r.b.y - r.a.y);
}

}  // namespace arrange
