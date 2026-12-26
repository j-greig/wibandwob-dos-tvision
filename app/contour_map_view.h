// Contour Studio: maps of made-up land, drawn by tools/contour_stream.py.
#ifndef CONTOUR_MAP_VIEW_H
#define CONTOUR_MAP_VIEW_H

#include "script_view.h"

class TContourMapView : public TScriptView {
public:
    TContourMapView(const TRect& bounds, TScrollBar* bar, int seed, int terrain, int levels, bool grow, bool triptych);
    void handleEvent(TEvent& ev) override;
    std::string describeState() const override;

private:
    std::string arguments() const override;
    int spareRows() const override { return 2; }
    bool framed() const override { return grow; }
    std::string preset() const override;
    void nextPreset() override;
    std::vector<Button> buttons() const override;
    std::string status() const override;
    std::string heading() const override;
    bool canPause() const override { return grow && running(); }
    bool key(char ch) override;

    int terrain, levels;
    bool grow, triptych;
    int mode {0};               // chaos, order: pop, order: spread, hybrid
    float orderRatio {0.5f};    // of the hybrid: 0 all contours, 1 all grids
};

TWindow* createContourMapWindow(const TRect& bounds, int seed, int terrainIdx, int levels, bool grow, bool triptych);

#endif // CONTOUR_MAP_VIEW_H
