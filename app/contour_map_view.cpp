#include "contour_map_view.h"

namespace {
// The names contour_stream.py knows, in its order.
const char* const kTerrains[] = {"archipelago", "saddle pass", "ridge valley", "caldera", "lone peak", "meadow", "twin peaks"};
const int kTerrainCount = 7;
const char* const kModeNames[] = {"chaos", "order", "order-spread", "hybrid"};      // as contour_stream.py takes them

int terrainOf(std::string s) {                       // -1: no such land
    if (s.empty()) return 5;
    if (s.size() == 1 && s[0] >= '1' && s[0] <= '7') return s[0] - '1';
    for (char& c : s) c = c == '_' || c == '-' ? ' ' : (char)tolower((unsigned char)c);
    for (int i = 0; i < kTerrainCount; ++i) if (s == kTerrains[i]) return i;
    return -1;
}
int modeOf(const std::string& s) {
    for (int i = 0; i < 4; ++i) if (s == kModeNames[i]) return i;
    return s.empty() ? 0 : -1;
}
}

TContourMapView::TContourMapView(const TRect& bounds, TScrollBar* bar, int seed, int terrain, int levels, bool grow, bool triptych, int mode)
    : TScriptView(bounds, bar, "contour", "contour_stream.py"), terrain(terrain), levels(levels), grow(grow), triptych(triptych), mode(mode) {
    this->seed = seed;
}

std::string TContourMapView::arguments() const {
    std::string s = std::string(" --terrain \"") + kTerrains[terrain] + "\" --levels " + std::to_string(levels);
    if (grow) s += " --grow";
    if (triptych) s += " --triptych";
    if (mode) s += std::string(" --mode ") + kModeNames[mode];
    if (mode == 3) s += " --order-ratio " + std::to_string(orderRatio);
    return s;
}

std::string TContourMapView::preset() const { return kTerrains[terrain]; }
void TContourMapView::nextPreset() { terrain = (terrain + 1) % kTerrainCount; }

std::vector<TScriptView::Button> TContourMapView::buttons() const {
    static const char* const modes[] = {"[O:Chaos] ", "[O:Order:Pop] ", "[O:Order:Spread] ", "[O:Hybrid] "};
    std::vector<Button> b;
    for (int i = 0; i < kTerrainCount; ++i)
        b.push_back({"[" + std::to_string(i + 1) + (i + 1 < kTerrainCount ? "]" : "] "), i == terrain});
    b.push_back({"[G:Grow] ", grow});
    b.push_back({"[T:Tri] ", triptych});
    if (grow) b.push_back({"[Spc:Pause] ", paused});
    b.push_back({modes[mode], mode > 0});
    if (mode == 3) b.push_back({"[C:" + std::to_string((int)(orderRatio * 100)) + "%] ", false});
    b.push_back({"[R:New] [S:Save] [H:Help]", false});
    return b;
}

std::string TContourMapView::status() const {
    return std::to_string(levels) + "lvl  " + (!grow ? "STATIC" : paused ? "PAUSED" : running() ? "GROWING" : "DONE");
}

std::string TContourMapView::heading() const {
    return std::string("Contour Map — ") + kTerrains[terrain] + " — seed " + std::to_string(seed) + " — " + std::to_string(levels) +
           " levels" + (grow ? " — grow" : " — static");
}

bool TContourMapView::key(char ch) {
    if (ch >= '1' && ch <= '7') {
        terrain = ch - '1';
        reseed();
        return true;
    }
    switch (ch) {
        case '+': case '=': levels = std::min(12, levels + 1); break;
        case '-': case '_': levels = std::max(2, levels - 1); break;
        case 'g': case 'G': grow = !grow; break;
        case 't': case 'T': triptych = !triptych; break;
        case 'o': case 'O': mode = (mode + 1) % 4; break;
        case 'c': case 'C':                      // a quarter more order, round to none, always hybrid
            orderRatio = orderRatio + 0.25f > 1.01f ? 0.0f : orderRatio + 0.25f;
            mode = 3;
            break;
        case 'h': case 'H':
            flash("Help: r=new 1-7=terrain g=grow t=tri s=save +/-=lvl");
            drawView();
            return true;
        default: return false;
    }
    launch();
    return true;
}

// The first buttons take the mouse: a terrain, grow, the triptych.
void TContourMapView::handleEvent(TEvent& ev) {
    if (ev.what != evMouseDown) return TScriptView::handleEvent(ev);
    const TPoint at = makeLocal(ev.mouse.where);
    if (at.y != size.y - 2) return TScriptView::handleEvent(ev);
    if (at.x >= 1 && at.x <= 21) { terrain = (at.x - 1) / 3; reseed(); }
    else if (at.x >= 22 && at.x <= 30) { grow = !grow; launch(); }
    else if (at.x >= 31 && at.x <= 38) { triptych = !triptych; launch(); }
    clearEvent(ev);
}

std::string TContourMapView::describeState() const {
    static const char* const modes[] = {"chaos", "order: pop", "order: spread", "hybrid"};
    std::string s = std::string("contour map in ") + modes[mode] + " mode, terrain " + std::to_string(terrain) + ", seed " +
                    std::to_string(seed) + ", " + std::to_string(levels) + " levels, grow " + ww::onOff(grow) + ", " +
                    std::to_string(lines.size()) + " lines drawn";
    if (!statusLine.empty()) s += "; status: " + ww::clipText(statusLine, 60);
    return s;
}

namespace {
class TContourMapWindow : public TTileWindow {
public:
    TContourMapWindow(const TRect& bounds, const ContourStart& s)
        : TWindowInit(&TWindow::initFrame), TTileWindow(bounds, "Contour Studio") {
        TRect r = inside();
        TScrollBar* bar = sideBar(r);
        insert(new TContourMapView(r, bar, s.seed, terrainOf(s.terrain), std::min(12, std::max(2, s.levels)), s.grow, s.triptych, modeOf(s.mode)));
    }
};
}

TWindow* createContourMapWindow(const TRect& bounds, const ContourStart& start) { return new TContourMapWindow(bounds, start); }

const char* contourRefusal(const ContourStart& s) {
    if (terrainOf(s.terrain) < 0) return "err terrain is archipelago, saddle pass, ridge valley, caldera, lone peak, meadow or twin peaks";
    return modeOf(s.mode) < 0 ? "err mode is chaos, order, order-spread or hybrid" : nullptr;
}
