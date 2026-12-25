// The paint window: a canvas with its own menu bar, the tools on its left, the colours on its right
// and a status line, or the canvas alone.
#ifndef TVISION_PAINT_WINDOW_H
#define TVISION_PAINT_WINDOW_H

#include "../art_view.h"
#include "paint_canvas.h"

class TPaintWindow : public TTileWindow, public ww::Describable {
public:
    explicit TPaintWindow(const TRect& bounds);
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;
    void handleEvent(TEvent& event) override;
    void changeBounds(const TRect& bounds) override;

    TPaintCanvasView* getCanvas() const { return canvas; }
    // Bare: the canvas only. Clears it.
    void setBare(bool on) { bare = on; buildLayout(); drawView(); }
    void setFilePath(const std::string& p) { filePath = p; changed = false; updateTitle(); }

private:
    void buildLayout();
    void updateTitle();
    void save(const std::string& path);
    void saveAs();
    void open();
    void exportAnsi();
    void stampFiglet();

    TPaintCanvasView* canvas = nullptr;
    std::string filePath;
    bool changed = false, bare = false;
    std::string figletFont = "standard", figletText;
};

TWindow* createPaintWindow(const TRect& bounds);

#endif
