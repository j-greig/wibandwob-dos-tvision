// Where the desk's windows stand, for the features that reason about arrangement: desk undo
// (desk_undo.cpp), who came back (came_back.cpp) and the layout check (layout_check.cpp).
//
// A window counts when it is part of the arrangement: mosh shards, open dialogs, the boot screen and the
// dream do not. Places are kept in world cells (docs/pan-mode.md), so a pan changes none of them.
#ifndef DESK_ARRANGE_H
#define DESK_ARRANGE_H

#define Uses_TRect
#define Uses_TWindow
#include <tvision/tv.h>

#include "resident_senses.h"

#include <string>
#include <vector>

class TWwdosApp;

namespace arrange {

struct Place {
    std::string id, type, title;
    TRect normal;          // world cells; for a zoomed window, where it goes when unzoomed
    bool zoomed = false;
    bool operator==(const Place& o) const { return zoomed == o.zoomed && normal == o.normal; }
};

std::vector<TWindow*> windows();                 // the windows that count, front first
TWindow* find(const std::string& id);            // among those, or nullptr
TWindow* called(const std::string& name);        // by its id, or by its title in any case
bool number(TWindow* w, const std::string& what, int& out);      // x, y, w or h
Place placeOf(TWindow* w);
bool isZoomed(TWindow* w);
std::string titleOf(TWindow* w);
void put(TWindow* w, TRect desk);                // exact bounds in desk cells, smaller than 16x6 included
void put(TWindow* w, const Place& p);            // at a kept place under the camera as it is now

// Who changed a window last, from the act log: the newest act on it that begins with one of the words
// ("moved ", "resized ", "opened ", "closed "). Source::App when the log does not say.
resident::Who changerOf(const std::string& id, const std::vector<std::string>& words);

// A text window sized to its lines, opened by whoever is acting; returns its id.
std::string showText(TWwdosApp& app, const std::string& title, const std::vector<std::string>& lines);

std::string named(const std::string& id, const std::string& title);   // w3 "Notes"
std::string rectWords(const TRect& r);           // 4,3 40x10

}  // namespace arrange

#endif
