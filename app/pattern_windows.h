// The two still windows of File > New: the test pattern and the colour gradients.
#pragma once

#define Uses_TWindow
#include <tvision/tv.h>

#include "describe.h"

#include <string>

// true: the pattern flows like text and wraps at line ends, which makes diagonals.
// false: it starts again on every line and is cut at the edge.
extern bool USE_CONTINUOUS_PATTERN;

class TTestPatternWindow : public TWindow, public ww::Describable
{
public:
    explicit TTestPatternWindow(const TRect& bounds);
    std::string describeState() const override;
};

class TGradientWindow : public TWindow, public ww::Describable
{
public:
    enum GradientType { gtHorizontal, gtVertical, gtRadial, gtDiagonal };

    TGradientWindow(const TRect& bounds, GradientType type);
    std::string describeState() const override;
    const char* kind() const { return kindName(type_); }

    static const char* kindName(GradientType type);
    static GradientType kindOf(const std::string& name);   // horizontal when the name is unknown

private:
    GradientType type_;
};
