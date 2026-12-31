// The back of the desk (docs/yarn.md): every window turned round, with the sockets its strings go into.
#pragma once

#define Uses_TRect
#include <tvision/tv.h>

#include <string>

namespace back {

bool any();                                     // some window is turned, or on its way
double turned(const std::string& window);       // 0 the front, 1 the back
// Where the string number i of the n at that side of a window is plugged in, in the world (yarn.h). The free socket is i == n.
void socket(const std::string& window, const TRect& box, bool out, int i, int n, double& x, double& y);
struct Hit { std::string window; bool out = false; int i = -1; };      // i -1: no socket there
Hit socketAt(double x, double y);
void lit(const std::string& window, bool out, int i);                  // something went through that socket
void redraw();

}  // namespace back
