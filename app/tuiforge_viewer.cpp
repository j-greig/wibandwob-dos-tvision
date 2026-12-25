// A viewer for tuiforge renders (tuiforge_grid.h), at their own 80x25.
//
//   tuiforge_viewer <dir> [<dir> ...]
//
// Each directory is one render, or a tree to search: one render per scene, classified before
// default. A render may also bring:
//   tui.hotspots  "x0 y0 x1 y1 goto <scene>|back|quit [label]": cells to click, corners included
//   tui.widgets   real widgets over the picture: "LISTBOX row col cols rows selected [title]" with
//                 "ITEM text" lines under it, and "BUTTON row col cols rows ok|back|noop label"
// PgDn and PgUp change the scene, F4 shows one, F6 four, F5 plays them, F7 shows the hotspots.
#define Uses_TApplication
#define Uses_TDeskTop
#define Uses_TMenuBar
#define Uses_TSubMenu
#define Uses_TMenuItem
#define Uses_TStatusLine
#define Uses_TStatusDef
#define Uses_TStatusItem
#define Uses_TKeys
#define Uses_TEvent
#define Uses_TFrame
#define Uses_TButton
#define Uses_TListBox
#define Uses_TScrollBar
#define Uses_TCollection
#define Uses_TDialog
#include "tuiforge_grid.h"
#include "core/files.h"

#include <chrono>
#include <cstdio>
#include <map>
#include <sstream>
#include <sys/stat.h>

namespace {

const int kHeight = 25;
const ushort cmNextScene = 1001, cmPrevScene = 1002, cmToggleAutoplay = 1003, cmLayoutSingle = 1004, cmLayoutGrid4 = 1005,
             cmNavBack = 1006, cmShowHotspots = 1007;

struct Hotspot {
    int x0, y0, x1, y1;
    std::string action, target;
    bool contains(int x, int y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
};

struct Widget {
    bool list;
    int row, col, cols, rows, selected;
    std::string label, action;
    std::vector<std::string> items;
};

struct Scene {
    TuiGrid grid {kHeight};
    std::vector<Hotspot> hotspots;
    std::vector<Widget> widgets;
};

std::string trimmed(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}

// The lines of a side file, without # comments and the space around them.
std::vector<std::string> sideLines(const std::string& path) {
    std::vector<std::string> lines;
    ww::readLines(path, lines);
    for (std::string& line : lines) line = trimmed(line.substr(0, line.find('#')));
    return lines;
}

std::string rest(std::istringstream& in) {
    std::string s;
    std::getline(in, s);
    return trimmed(s);
}

bool load(const std::string& dir, Scene& scene) {
    if (!scene.grid.load(dir)) return false;
    for (const std::string& line : sideLines(dir + "/tui.hotspots")) {
        std::istringstream in(line);
        Hotspot h;
        if (!(in >> h.x0 >> h.y0 >> h.x1 >> h.y1 >> h.action)) continue;
        if (h.action == "goto" && !(in >> h.target)) continue;
        scene.hotspots.push_back(h);
    }
    bool open = false;          // a list box is taking ITEM lines
    for (const std::string& line : sideLines(dir + "/tui.widgets")) {
        std::istringstream in(line);
        std::string type;
        in >> type;
        if (type.empty()) open = false;
        else if (type == "ITEM") { if (open) scene.widgets.back().items.push_back(rest(in)); }
        else if (type == "LISTBOX" || type == "BUTTON") {
            Widget w {};
            w.list = type == "LISTBOX";
            in >> w.row >> w.col >> w.cols >> w.rows;
            if (w.list) in >> w.selected; else in >> w.action;
            if (!in) continue;
            w.label = rest(in);
            scene.widgets.push_back(w);
            open = w.list;
        }
    }
    return true;
}

// Finding renders.

bool isDirectory(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool isRender(const std::string& dir) {
    for (const char* name : {"/tui.txt", "/tui.fg", "/tui.bg"}) {
        struct stat st;
        if (stat((dir + name).c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;
    }
    return true;
}

std::vector<std::string> subdirectories(const std::string& root) {
    std::vector<std::string> dirs;
    for (const std::string& name : ww::entriesOf(root))
        if (name[0] != '.' && isDirectory(root + "/" + name)) dirs.push_back(root + "/" + name);
    std::sort(dirs.begin(), dirs.end());
    return dirs;
}

void rendersUnder(const std::string& root, std::vector<std::string>& found, int depth = 0) {
    if (depth > 6) return;
    if (isRender(root)) { found.push_back(root); return; }
    for (const std::string& dir : subdirectories(root)) rendersUnder(dir, found, depth + 1);
}

// The best render of a scene's directory (renders/<scene>), or "".
std::string sceneRender(const std::string& scene) {
    for (const char* best : {"/original/classified", "/default/classified", "/default"})
        if (isRender(scene + best)) return scene + best;
    std::vector<std::string> found;
    rendersUnder(scene, found);
    return found.empty() ? "" : *std::min_element(found.begin(), found.end());
}

// renders/<scene>/... is named for the scene, any other directory for itself.
std::string sceneName(const std::string& dir) {
    const size_t at = dir.find("/renders/");
    if (at == std::string::npos) return dir.substr(dir.find_last_of('/') + 1);
    return dir.substr(at + 9, dir.find('/', at + 9) - (at + 9));
}

// The strings of a list box in the order they came; a TStringCollection sorts.
struct TItems : TCollection {
    TItems(ccIndex limit) : TCollection(limit, 8) {}
    void freeItem(void* item) override { delete[] (char*)item; }
    void* readItem(ipstream&) override { return nullptr; }
    void writeItem(void*, opstream&) override {}
};

class TForgeApp;

class TSceneView : public TView {
public:
    TSceneView(const TRect& r, TForgeApp& app, int pane) : TView(r), app(app), pane(pane) {
        options |= ofFramed;
        eventMask = evMouseDown | evMouseMove | evMouseAuto;
    }
    void draw() override;
    void handleEvent(TEvent& ev) override;
    int hotspotAt(TPoint p) const {
        for (size_t i = 0; i < scene.hotspots.size(); ++i) if (scene.hotspots[i].contains(p.x, p.y)) return (int)i;
        return -1;
    }
    Scene scene;
    int hovered {-1};
private:
    TForgeApp& app;
    const int pane;
};

class TSceneWindow : public TuiGridWindow {
public:
    TSceneWindow(const TRect& r, TForgeApp& app, int pane)
        : TWindowInit(&TWindow::initFrame), TuiGridWindow(r, "(loading)") { insert(view = new TSceneView(inside(), app, pane)); }

    void show(const Scene& scene, const std::string& name) {
        delete[] (char*)title;
        title = newStr(name);
        // Last in, first out: a list box uses its scroll bar while it is taken away.
        for (; !widgets.empty(); widgets.pop_back()) { remove(widgets.back()); TObject::destroy(widgets.back()); }
        view->scene = scene;
        view->hovered = -1;
        view->drawView();
        for (const Widget& w : scene.widgets) add(w);
        // Views that go into a window already active are not told that it is.
        if (state & sfActive) for (TView* w : widgets) w->setState(sfActive, True);
        for (TView* w : widgets) if (w->options & ofSelectable) { w->select(); break; }     // so that Tab has a start
        frame->drawView();
    }

    // A list box's colours are numbers in a dialog's palette, which is longer than a window's.
    TPalette& getPalette() const override {
        static TPalette dialog(cpGrayDialog, sizeof(cpGrayDialog) - 1);
        return dialog;
    }

    TSceneView* view;

private:
    std::vector<TView*> widgets;

    void put(TView* w) { insert(w); widgets.push_back(w); }
    void add(const Widget& w) {
        TRect r(w.col, w.row, w.col + w.cols, w.row + w.rows);
        r.move(1, 1);           // the frame
        if (!w.list) {          // every button goes back
            put(new TButton(r, w.label.c_str(), cmNavBack, w.action == "ok" ? bfDefault : bfNormal));
            return;
        }
        auto* bar = new TScrollBar(TRect(r.b.x - 1, r.a.y, r.b.x, r.b.y));
        put(bar);
        --r.b.x;
        auto* list = new TListBox(r, 1, bar);
        auto* items = new TItems((ccIndex)std::max<size_t>(8, w.items.size()));
        for (const std::string& item : w.items) items->insert(newStr(item));
        list->newList(items);
        if (w.selected >= 0 && w.selected < (int)w.items.size()) list->focusItem(w.selected);
        put(list);
    }
};

class TForgeApp : public TApplication {
public:
    TForgeApp(const std::vector<std::string>& renders)
        : TProgInit(&TForgeApp::initStatusLine, &TForgeApp::initMenuBar, &TForgeApp::initDeskTop), renders(renders) {
        for (size_t i = 0; i < renders.size(); ++i) byName[sceneName(renders[i])] = (int)i;
        layOut(1);
    }

    static TMenuBar* initMenuBar(TRect r) {
        r.b.y = r.a.y + 1;
        return new TMenuBar(r,
            *new TSubMenu("~F~ile", kbAltF) +
                *new TMenuItem("~N~ext scene", cmNextScene, kbPgDn, hcNoContext, "PgDn") +
                *new TMenuItem("~P~rev scene", cmPrevScene, kbPgUp, hcNoContext, "PgUp") +
                *new TMenuItem("~B~ack", cmNavBack, kbEsc, hcNoContext, "Esc") +
                newLine() +
                *new TMenuItem("E~x~it", cmQuit, kbAltX, hcNoContext, "Alt-X") +
            *new TSubMenu("~V~iew", kbAltV) +
                *new TMenuItem("~1~-up view", cmLayoutSingle, kbF4, hcNoContext, "F4") +
                *new TMenuItem("~4~-up grid", cmLayoutGrid4, kbF6, hcNoContext, "F6") +
                newLine() +
                *new TMenuItem("Toggle ~A~utoplay", cmToggleAutoplay, kbF5, hcNoContext, "F5") +
                *new TMenuItem("Show ~H~otspots", cmShowHotspots, kbF7, hcNoContext, "F7"));
    }

    static TStatusLine* initStatusLine(TRect r) {
        r.a.y = r.b.y - 1;
        return new TStatusLine(r,
            *new TStatusDef(0, 0xFFFF) +
                *new TStatusItem("~Alt-X~ Exit", kbAltX, cmQuit) +
                *new TStatusItem("~Esc~ Back", kbEsc, cmNavBack) +
                *new TStatusItem("~PgDn~ Next", kbPgDn, cmNextScene) +
                *new TStatusItem("~F4~ 1up", kbF4, cmLayoutSingle) +
                *new TStatusItem("~F5~ Play", kbF5, cmToggleAutoplay) +
                *new TStatusItem("~F6~ 4up", kbF6, cmLayoutGrid4) +
                *new TStatusItem("~F7~ Spots", kbF7, cmShowHotspots) +
                *new TStatusItem("~F10~ Menu", kbF10, cmMenu));
    }

    void handleEvent(TEvent& ev) override {
        TApplication::handleEvent(ev);
        if (ev.what != evCommand) return;
        switch (ev.message.command) {
            case cmNextScene: go(cursor + 1); break;
            case cmPrevScene: go(cursor - 1); break;
            case cmNavBack: back(); break;
            case cmToggleAutoplay: autoplay = !autoplay; lastPlay = Clock::now(); showScenes(); break;
            case cmLayoutSingle: layOut(1); break;
            case cmLayoutGrid4: layOut(4); break;
            case cmShowHotspots:
                showAll = !showAll;
                for (TSceneWindow* w : panes) w->view->drawView();
                break;
            default: return;
        }
        clearEvent(ev);
    }

    void idle() override {
        TApplication::idle();
        if (!autoplay || renders.size() <= 1 || Clock::now() - lastPlay < std::chrono::seconds(1)) return;
        lastPlay = Clock::now();
        go(cursor + 1);
    }

    // With four up, a click brings that scene up alone; with one up, it follows the hotspot under it.
    void click(int pane, const Hotspot* spot) {
        if (panes.size() > 1) {
            cursor = wrapped(cursor + pane);
            layOut(1);
        } else if (!spot) return;
        else if (spot->action == "back") back();
        else if (spot->action == "quit") message(this, evCommand, cmQuit, nullptr);
        else if (spot->action == "goto" && byName.count(spot->target)) {
            cameFrom.push_back(cursor);
            go(byName[spot->target]);
        }
    }

    bool showAll {false};       // the hotspots of the whole picture, not only the one under the mouse

private:
    using Clock = std::chrono::steady_clock;
    const std::vector<std::string> renders;
    std::map<std::string, int> byName;
    std::vector<int> cameFrom;
    std::vector<TSceneWindow*> panes;
    int cursor {0};
    bool autoplay {false};
    Clock::time_point lastPlay;

    int wrapped(int scene) const { const int n = (int)renders.size(); return (scene % n + n) % n; }
    void go(int scene) { cursor = wrapped(scene); showScenes(); }
    void back() {
        if (cameFrom.empty()) return;
        const int scene = cameFrom.back();
        cameFrom.pop_back();
        go(scene);
    }

    // One pane in the middle, or two rows of two with a gap of 2.
    void layOut(int count) {
        for (TSceneWindow* w : panes) { deskTop->remove(w); destroy(w); }
        panes.clear();
        const int w = TuiGrid::width + 2, h = kHeight + 2, across = count == 1 ? 1 : 2;
        const TRect all = centredOn(deskTop->getExtent(), across * (w + 2) - 2, across * (h + 2) - 2);
        for (int i = 0; i < count; ++i) {
            TRect r(0, 0, w, h);
            r.move(all.a.x + i % 2 * (w + 2), all.a.y + i / 2 * (h + 2));
            panes.push_back(new TSceneWindow(r, *this, i));
            deskTop->insert(panes.back());
        }
        showScenes();
    }

    void showScenes() {
        for (size_t i = 0; i < panes.size(); ++i) {
            const int at = wrapped(cursor + (int)i);
            Scene scene;
            std::string name = sceneName(renders[at]);
            if (!load(renders[at], scene)) name += "  [load failed]";
            if (renders.size() > 1) name += "  [" + std::to_string(at + 1) + "/" + std::to_string(renders.size()) + "]";
            if (autoplay) name += renders.size() > 1 ? " PLAY" : "  PLAY";
            panes[i]->show(scene, name);
        }
    }
};

void TSceneView::draw() {
    TuiGrid shown = scene.grid;
    for (int y = 0; y < shown.height; ++y)
        for (int x = 0; x < shown.width; ++x)
            for (size_t i = 0; i < scene.hotspots.size(); ++i)
                if ((app.showAll || (int)i == hovered) && scene.hotspots[i].contains(x, y)) {
                    shown.at(y, x).swapColours();
                    break;
                }
    shown.draw(*this);
}

void TSceneView::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);
    if (!(ev.what & (evMouseDown | evMouseMove | evMouseAuto))) return;
    const int spot = hotspotAt(makeLocal(ev.mouse.where));
    if (ev.what == evMouseDown) {
        // Going to another scene replaces this one, and the hotspot with it.
        const Hotspot clicked = spot < 0 ? Hotspot() : scene.hotspots[spot];
        clearEvent(ev);
        app.click(pane, spot < 0 ? nullptr : &clicked);
        return;
    }
    if (spot != hovered) {
        hovered = spot;
        drawView();
    }
    clearEvent(ev);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr,
            "usage: tuiforge_viewer <dir> [<dir> ...]\n"
            "\n"
            "  Each <dir> is either a single render dir (contains\n"
            "  tui.txt/tui.fg/tui.bg) or a tree to scan (one render\n"
            "  per scene, preferring classified over default).\n"
            "\n"
            "  PgDn/PgUp cycle. F4/F6 switch 1-up/4-up. F5 toggles\n"
            "  1-second autoplay.\n");
        return 2;
    }

    std::vector<std::string> renders;
    auto add = [&](const std::string& dir) {
        if (!dir.empty() && std::find(renders.begin(), renders.end(), dir) == renders.end()) renders.push_back(dir);
    };
    for (int i = 1; i < argc; ++i) {
        std::string dir = argv[i];
        while (dir.size() > 1 && dir.back() == '/') dir.pop_back();
        if (isRender(dir)) { add(dir); continue; }
        if (!isDirectory(dir)) {
            std::fprintf(stderr, "error: not a directory: %s\n", dir.c_str());
            return 1;
        }
        // A directory of scenes gives one render for each, and a scene's own directory gives one.
        const std::string best = sceneRender(dir);
        if (best.empty()) continue;
        std::vector<std::string> scenes;
        for (const std::string& scene : subdirectories(dir)) scenes.push_back(sceneRender(scene));
        if (std::all_of(scenes.begin(), scenes.end(), [](const std::string& s) { return s.empty(); })) add(best);
        for (const std::string& scene : scenes) add(scene);
    }
    if (renders.empty()) {
        std::fprintf(stderr, "error: no renders found in given paths\n");
        return 1;
    }
    std::fprintf(stderr, "tuiforge_viewer: loaded %zu render(s)\n", renders.size());

    TForgeApp app(renders);
    app.run();
    return 0;
}
