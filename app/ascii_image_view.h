// A still picture drawn in characters: + and - change the shape of a cell, g the glyphs, d the dither.
#pragma once

#define Uses_TView
#define Uses_TWindow
#define Uses_TRect
#include <tvision/tv.h>
#include <string>

// PNG or JPEG. Throws std::runtime_error when it cannot be read.
TView* createAsciiImageView(const TRect& bounds, const std::string& path);

// A tileable window with the picture. Throws as createAsciiImageView does.
TWindow* createAsciiImageWindow(const TRect& bounds, const std::string& path, const std::string& title = "ASCII Image");

// The same for a person at the desk: nullptr after saying in a message box what is wrong with it.
TWindow* createAsciiImageWindowFromFile(const TRect& bounds, const std::string& path);

// True for a window opened by createAsciiImageWindowFromFile (window type ascii_image).
bool isAsciiImageWindow(TWindow* w);
