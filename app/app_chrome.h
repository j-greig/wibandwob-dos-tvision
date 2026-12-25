// The menu bar with its kaomoji and the status line with its indicators (app_chrome.cpp).
#pragma once

#define Uses_TMenuBar
#define Uses_TStatusLine
#include <tvision/tv.h>

TMenuBar* newMenuBar(const TRect& bounds, TSubMenu& menu);
TStatusLine* newStatusLine(const TRect& bounds, TStatusDef& defs);
