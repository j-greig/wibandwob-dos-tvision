// What stands round the canvas in a paint window: the tools, the colours and the status line.
#ifndef TVISION_PAINT_PANELS_H
#define TVISION_PAINT_PANELS_H

#include "paint_canvas.h"

class TPaintPanel : public TView {
public:
    TPaintPanel(const TRect& r, TPaintCanvasView* canvas) : TView(r), canvas(canvas) { options |= ofPreProcess; }
protected:
    void line(int y, const char* text, TColorAttr colour = 0x07);
    TPaintCanvasView* canvas;
};

class TPaintToolPanel : public TPaintPanel {
public:
    TPaintToolPanel(const TRect& r, TPaintCanvasView* canvas);
    void draw() override;
    void handleEvent(TEvent& ev) override;
private:
    void pick(int tool);
};

class TPaintPaletteView : public TPaintPanel {
public:
    TPaintPaletteView(const TRect& r, TPaintCanvasView* canvas);
    void draw() override;
    void handleEvent(TEvent& ev) override;
};

class TPaintStatusView : public TPaintPanel {
public:
    using TPaintPanel::TPaintPanel;
    void draw() override;
};

#endif
