// A tuiforge screen in a window of the desk: open_tui path=FOLDER, where the folder holds tui.txt, tui.fg and tui.bg
// (tuiforge_grid.h). It is a picture; a screen that works is an app (docs/screens.md).
#define Uses_TWindow
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TDrawBuffer
#include "art_view.h"

#include "command_params.h"
#include "desk_feature.h"
#include "ega_theme.h"
#include "tuiforge_grid.h"

namespace {

using KV = std::map<std::string, std::string>;
const int kMostRows = 200;

class TTuiView : public TArtView {
public:
    TTuiView(const TRect& r, const TuiGrid& g) : TArtView(r, "tui", 1000), grid(g) {}
    void draw() override { grid.draw(*this); }
    std::string describeState() const override { return "a screen of an old program, 80 by " + std::to_string(grid.height); }
    bool describeText(std::vector<std::string>& out) const override {
        for (int y = 0; y < grid.height; ++y) { std::string row; for (int x = 0; x < grid.width; ++x) row += grid.at(y, x).glyph; out.push_back(row); }
        return true;
    }
protected:
    void step() override {}
    void restart() override {}
private:
    TuiGrid grid;
};

class TTuiWindow : public TTileWindow, public ww::AnyColour {
public:
    WW_COLOUR_PALETTE_OVERRIDE
    TTuiWindow(const TRect& r, const char* title, const TuiGrid& g) : TWindowInit(&TWindow::initFrame), TTileWindow(r, title) { insert(new TTuiView(inside(), g)); }
    void sizeLimits(TPoint& lo, TPoint& hi) override { TWindow::sizeLimits(lo, hi); lo = TPoint{12, 4}; }
};
bool matches(TWindow* w) { return dynamic_cast<TTuiWindow*>(w) != nullptr; }

const char* spawn(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    const std::string dir = p.str("path");
    int rows = 0;
    std::ifstream in(dir + "/tui.txt");
    for (std::string s; rows < kMostRows && std::getline(in, s);) ++rows;
    TuiGrid g(std::max(1, rows));
    if (dir.empty() || !rows || !g.load(dir)) return "err path is a folder with tui.txt, tui.fg and tui.bg in it";
    TRect r;
    if (!p.bounds(r)) {
        r = centredOn(TRect(0, 0, TProgram::deskTop->size.x, TProgram::deskTop->size.y), g.width + 2, std::min(rows + 2, (int)TProgram::deskTop->size.y));
        r.move(p.num("x", r.a.x) - r.a.x, p.num("y", r.a.y) - r.a.y);
    }
    std::string called = dir;                                 // SCENE/original/classified and SCENE/default go by SCENE
    auto last = [&] { return called.substr(called.find_last_of('/') + 1); };
    while (called.find('/') != std::string::npos && (last().empty() || last() == "classified" || last() == "original" || last() == "default")) called.erase(called.find_last_of('/'));
    ww::deskInsert(app, new TTuiWindow(r, p.str("title", last().c_str()).c_str(), g));
    return nullptr;
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = name == "open_tui";
    if (!*handled) return "";
    const char* err = spawn(app, kv);
    return err ? err : "ok";
}

}  // namespace

WW_DESK_FEATURE(tui_window) {
    f.commands = {{"open_tui", "Open a tuiforge screen, in its own colours: path=FOLDER with tui.txt tui.fg tui.bg [title= x= y= w= h=]", false}};
    f.exec = exec;
    f.windowTypes = {{"tui", spawn, matches, nullptr, 82, 27}};
}
