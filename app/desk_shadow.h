// Shadows that fall on the bare desktop and on no window (desk_shadow.cpp).
#pragma once
class TWindow;
namespace ww {
void deskShadow(TWindow* w, bool on);      // nullptr: every window, those that open later too
}
