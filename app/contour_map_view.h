// Contour Studio: maps of made-up land, drawn by contour_drawing.cpp.
#ifndef CONTOUR_MAP_VIEW_H
#define CONTOUR_MAP_VIEW_H

#include "studio_view.h"

class TContourMapView : public TStudioView {
public:
    TContourMapView(const TRect& bounds, TScrollBar* bar, int seed, int terrain, int levels, bool grow, bool triptych, int mode);
    void handleEvent(TEvent& ev) override;
    std::string describeState() const override;

private:
    std::unique_ptr<ww::Drawing> drawing(int width, int height) const override;
    int spareRows() const override { return 2; }
    std::string preset() const override;
    void nextPreset() override;
    std::vector<Button> buttons() const override;
    std::string status() const override;
    std::string heading() const override;
    bool canPause() const override { return grow && running(); }
    bool key(char ch) override;

    int terrain, levels;
    bool grow, triptych;
    int mode;                   // chaos, order: pop, order: spread, hybrid
    float orderRatio {0.5f};    // of the hybrid: 0 all contours, 1 all grids
};

// terrain is a name or 1-7 ("" for a meadow), mode chaos, order, order-spread or hybrid.
struct ContourStart { std::string terrain, mode; int seed {0}, levels {5}; bool grow {false}, triptych {false}; };
TWindow* createContourMapWindow(const TRect& bounds, const ContourStart& start = {});
const char* contourRefusal(const ContourStart& start);      // null: it can be drawn

#endif // CONTOUR_MAP_VIEW_H
