#define Uses_TKeys
#include "app_launcher_view.h"

#include "ui/tab_bar.h"

using art::ink;

namespace {

const ushort cmCategoryChanged = 9900;

// The app's own command numbers (wwdos_app.cpp).
enum : ushort {
    cmNewPaintCanvas = 113, cmTextEditor = 130, cmVerseField = 138, cmOrbitField = 150, cmMyceliumField = 151,
    cmTorusField = 152, cmCubeField = 153, cmMonsterPortal = 154, cmBrowser = 170, cmScrambleCat = 180,
    cmMicropolisAscii = 213, cmOpenTerminal = 214, cmQuadra = 215, cmSnake = 216, cmRogue = 217,
    cmDeepSignal = 219, cmAsciiGallery = 234
};

const std::vector<std::string> kCategories = {"All", "Games", "Tools", "Creative", "Demos"};

struct App {
    std::string name, icon;     // the icon is one glyph
    const char *category, *description;
    ushort command;
};
const App kApps[] = {
    {"Micropolis", "⏚", "games", "City builder sim", cmMicropolisAscii},
    {"Quadra", "■", "games", "Falling blocks", cmQuadra},
    {"Snake", "≈", "games", "Classic snake", cmSnake},
    {"WibWob Rogue", "☠", "games", "Dungeon crawler", cmRogue},
    {"Deep Signal", "◉", "games", "Space scanner", cmDeepSignal},
    {"Text Editor", "✎", "tools", "Edit text files", cmTextEditor},
    {"Browser", "⌐", "tools", "Web browser", cmBrowser},
    {"Terminal", ">_", "tools", "Shell terminal", cmOpenTerminal},
    {"ASCII Gallery", "▣", "tools", "Browse primers", cmAsciiGallery},
    {"Paint Canvas", "♥", "creative", "Draw & paint", cmNewPaintCanvas},
    {"Scramble Cat", "♠", "creative", "AI chat cat", cmScrambleCat},
    {"Verse Field", "∞", "demos", "Generative art", cmVerseField},
    {"Orbit Field", "○", "demos", "Orbital patterns", cmOrbitField},
    {"Mycelium", "•", "demos", "Growing network", cmMyceliumField},
    {"Torus Field", "◎", "demos", "Torus geometry", cmTorusField},
    {"Cube Spinner", "◆", "demos", "3D cube", cmCubeField},
    {"Monster Portal", "★", "demos", "Monster generator", cmMonsterPortal},
};

const int kCellW = 20, kCellH = 4;

// Its clicks count columns from the desk's left edge, not its own.
class TCategoryBar : public TTabBar {
public:
    using TTabBar::TTabBar;
protected:
    int column(TPoint where) override { return where.x; }
};

} // namespace

class TAppGridView : public TView {
public:
    TAppGridView(const TRect& bounds, TScrollBar* bar) : TView(bounds), bar(bar) {
        eventMask |= evMouseDown | evKeyDown | evBroadcast;
        growMode = gfGrowHiX | gfGrowHiY;
        options |= ofSelectable | ofFirstClick;
        setFilter("");
    }

    void setFilter(const std::string& name) {       // "" is every category
        category = name;
        shown.clear();
        for (const App& app : kApps) if (name.empty() || name == app.category) shown.push_back(&app);
        focused = std::min(focused, (int)shown.size() - 1);
        top = 0;
        syncBar();
        drawView();
    }

    void draw() override;
    void handleEvent(TEvent& event) override;

    std::vector<const App*> shown;
    std::string category;
    int focused {0};

private:
    int columns() const { return std::max(1, size.x / kCellW); }
    void syncBar() {
        const int rows = ((int)shown.size() + columns() - 1) / columns(), page = size.y / kCellH;
        bar->setParams(top, 0, std::max(0, rows - page), page, 1);
    }
    void focusOn(int index);
    void launch();

    int top {0};                // a row of the grid
    TScrollBar* bar;
};

void TAppGridView::draw() {
    for (int y = 0; y < size.y; ++y) {
        TDrawBuffer b;
        b.moveChar(0, ' ', ink(0x282832, 0x14141C), size.x);
        for (int column = 0; column < columns(); ++column) {
            const int index = (top + y / kCellH) * columns() + column, x = column * kCellW;
            if (index >= (int)shown.size()) break;
            const App& app = *shown[index];
            const bool chosen = index == focused;
            const uint32_t back = chosen ? 0x003C82 : 0x14141C;
            if (chosen) b.moveChar(x, ' ', ink(0x282832, back), std::min(kCellW, size.x - x));
            if (y % kCellH == 1) {
                b.moveStr(x + 1, app.icon, ink(chosen ? 0x82D2FF : 0x64B4FF, back));
                b.moveStr(x + 1 + (int)app.icon.size(), " " + app.name.substr(0, kCellW - 5), ink(chosen ? 0xFFFFFF : 0xC8C8D2, back));
            } else if (y % kCellH == 2) {
                b.moveStr(x + 1, TStringView(app.description).substr(0, kCellW - 2), ink(chosen ? 0xC8C8DC : 0x787882, back));
            }
        }
        writeLine(0, y, size.x, 1, b);
    }
}

void TAppGridView::focusOn(int index) {
    focused = index;
    const int row = focused / columns(), page = size.y / kCellH;
    if (row < top) top = row;
    else if (row >= top + page) top = row - page + 1;
    syncBar();
    drawView();
}

void TAppGridView::launch() {
    TEvent e {};
    e.what = evCommand;
    e.message.command = shown[focused]->command;
    putEvent(e);
}

void TAppGridView::handleEvent(TEvent& event) {
    TView::handleEvent(event);
    const int count = (int)shown.size(), across = columns();
    if (event.what == evKeyDown) {
        int to = focused;
        switch (event.keyDown.keyCode) {
            case kbLeft:  --to; break;
            case kbRight: ++to; break;
            case kbUp:    to -= across; break;
            case kbDown:  to += across; break;
            case kbHome:  to = 0; break;
            case kbEnd:   to = count - 1; break;
            case kbEnter: launch(); break;
            default: return;
        }
        if (to != focused && to >= 0 && to < count) focusOn(to);
    } else if (event.what == evMouseDown) {         // counted from the desk's corner, as the tabs are
        const int index = (top + event.mouse.where.y / kCellH) * across + event.mouse.where.x / kCellW;
        if (index >= 0 && index < count) {
            if (index == focused && (event.mouse.eventFlags & meDoubleClick)) launch();
            focusOn(index);
        }
    } else return;
    clearEvent(event);
}

TAppLauncherWindow::TAppLauncherWindow(const TRect& bounds)
    : TWindowInit(&TWindow::initFrame), TWindow(bounds, "Applications", wnNoNumber) {
    growMode = gfGrowAll;
    TRect r = getExtent();
    r.grow(-1, -1);
    const TTabBar::Look look = {ink(0xB4B4B4, 0x1E1E28), ink(0xFFFFFF, 0x0050A0), ink(0xB4B4B4, 0x1E1E28), {}};
    insert(tabs = new TCategoryBar(TRect(r.a.x, r.a.y, r.b.x, r.a.y + 1), kCategories, look, cmCategoryChanged));
    auto* bar = new TScrollBar(TRect(r.b.x - 1, r.a.y + 2, r.b.x, r.b.y));
    insert(bar);
    insert(grid = new TAppGridView(TRect(r.a.x, r.a.y + 2, r.b.x - 1, r.b.y), bar));
}

void TAppLauncherWindow::showCategory() {
    std::string name = tabs->selected ? kCategories[tabs->selected] : "";
    if (!name.empty()) name[0] += 'a' - 'A';
    grid->setFilter(name);
}

// Tab, Shift+Tab and 1 to 5 change the category, whatever has the focus.
void TAppLauncherWindow::handleEvent(TEvent& event) {
    if (event.what == evCommand && event.message.command == cmCategoryChanged) {
        showCategory();
    } else if (event.what == evKeyDown) {
        const int count = tabs->count();
        int tab = event.keyDown.charScan.charCode - '1';
        if (event.keyDown.keyCode == kbTab) tab = (tabs->selected + 1) % count;
        else if (event.keyDown.keyCode == kbShiftTab) tab = (tabs->selected + count - 1) % count;
        if (tab < 0 || tab >= count) return TWindow::handleEvent(event);
        tabs->choose(tab);
        showCategory();
    } else return TWindow::handleEvent(event);
    clearEvent(event);
}

std::string TAppLauncherWindow::describeState() const {
    return "app launcher showing " + std::to_string(grid->shown.size()) + " of " + std::to_string(sizeof(kApps) / sizeof(kApps[0])) +
           " apps" + (grid->category.empty() ? "" : " in " + grid->category) + "; " + grid->shown[grid->focused]->name + " is highlighted";
}
bool TAppLauncherWindow::describeText(std::vector<std::string>& out) const {
    out.clear();
    for (const App* a : grid->shown) out.push_back(a->name + " (" + a->category + "): " + a->description);
    return true;
}

TWindow* createAppLauncherWindow(const TRect& bounds) { return new TAppLauncherWindow(bounds); }
