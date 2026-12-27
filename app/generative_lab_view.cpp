#define Uses_TDialog
#define Uses_TButton
#define Uses_TLabel
#define Uses_TListBox
#define Uses_TInputLine
#define Uses_TSItem
#define Uses_TRadioButtons
#include "generative_lab_view.h"

#include "core/files.h"
#include "llm/base/command_pipe.h"
#include "ui/ui_helpers.h"
#include "ui/input_text.h"

#include <fstream>
#include <set>

#include <unistd.h>

extern std::string findPrimerDir();   // wwdos_app.cpp

namespace {

// The names generative_stream.py knows, in its order. Dots: its grid is half the screen each way.
struct Preset { const char* name; const char* label; bool dots; };
const Preset kPresets[] = {
    {"game-of-life", "Life", true},   {"corners-bleed", "Corners", false}, {"eno-bloom", "Bloom", true},
    {"coral-reef", "Coral", false},   {"mycelium", "Mycelium", true},      {"crystal", "Crystal", true},
    {"tidal", "Tidal", false},        {"erosion", "Erosion", false},       {"aurora", "Aurora", false},
    {"spiral-life", "Spiral", false}};
const int kRandom = sizeof(kPresets) / sizeof(kPresets[0]);

struct Primer { std::string name, path; };

// The primers of every folder there is, by name; the first folder that has a name keeps it.
std::vector<Primer> primers() {
    std::vector<Primer> all;
    std::set<std::string> seen;
    for (const std::string& dir : {std::string("modules-private/wibwob-primers/primers"), std::string("modules/example-primers/primers"), findPrimerDir()})
        for (const std::string& file : dir.empty() ? std::vector<std::string>() : ww::namesIn(dir, ".txt")) {
            const std::string name = file.substr(0, file.size() - 4);
            if (seen.insert(name).second) all.push_back({name, dir + "/" + file});
        }
    std::sort(all.begin(), all.end(), [](const Primer& a, const Primer& b) { return a.name < b.name; });
    return all;
}

// A primer without its # comments.
std::vector<std::string> primerLines(const std::string& path) {
    std::vector<std::string> lines;
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);) {
        const size_t first = line.find_first_not_of(" \t");
        if (first == std::string::npos || line[first] != '#') lines.push_back(line);
    }
    return lines;
}

// Where on the grid a stamp goes. The order is the dialog's.
enum Spot { Centre, Random, TopLeft, TopRight, BottomRight, BottomLeft, Custom };
void putStamp(GenStamp& s, int spot, TPoint grid) {
    if (spot == Custom) return;
    int w = 0, h = 0;
    for (const auto& line : primerLines(s.path)) { w = std::max(w, (int)line.size()); ++h; }
    const int right = std::max(0, grid.x - w), bottom = std::max(0, grid.y - h);
    if (spot == Random) {
        s.x = rand() % std::max(1, grid.x - w);
        s.y = rand() % std::max(1, grid.y - h);
        return;
    }
    s.x = spot == Centre ? right / 2 : spot == TopRight || spot == BottomRight ? right : 0;
    s.y = spot == Centre ? bottom / 2 : spot == BottomRight || spot == BottomLeft ? bottom : 0;
}

// ── The stamp picker ────────────────────────────────────────────────────────

const ushort cmStampAdd = 1100, cmStampRemove = 1101, cmStampGo = 1102, cmStampRnd3 = 1103, cmStampClear = 1104, cmStampFocus = 1105;

class TStampPreview : public TScroller {
public:
    TStampPreview(const TRect& bounds, TScrollBar* bar) : TScroller(bounds, nullptr, bar) { growMode = gfGrowHiX | gfGrowHiY; }
    void load(const std::string& path) {
        lines = primerLines(path);
        setLimit(0, std::max(0, (int)lines.size() - size.y));
        scrollTo(0, 0);
        drawView();
    }
    void draw() override {
        const TColorAttr a = art::ink(0x000000, 0xFFFFFF);
        TDrawBuffer b;
        for (int y = 0; y < size.y; ++y) {
            b.moveChar(0, ' ', a, size.x);
            if (delta.y + y < (int)lines.size()) b.moveStr(0, lines[delta.y + y], a);
            writeLine(0, y, size.x, 1, b);
        }
    }
private:
    std::vector<std::string> lines;
};

// Enter and a double click add the focused primer; every move says so, for the preview.
class TStampListBox : public TListBox {
public:
    TStampListBox(const TRect& bounds, TScrollBar* bar) : TListBox(bounds, 1, bar) { eventMask |= evMouseWheel; }
    void handleEvent(TEvent& ev) override {
        const int before = focused;
        const bool enter = ev.what == evKeyDown && ev.keyDown.keyCode == kbEnter;
        const bool twice = ev.what == evMouseDown && (ev.mouse.eventFlags & meDoubleClick);
        // Turbo Vision also reports mwLeft and mwRight.
        if (ev.what == evMouseWheel && (ev.mouse.wheel == mwUp || ev.mouse.wheel == mwDown)) {
            focusItem(std::max(0, std::min((int)range - 1, focused + (ev.mouse.wheel == mwUp ? -3 : 3))));
            message(owner, evBroadcast, cmStampFocus, this);
            clearEvent(ev);
        } else if (enter || twice) {
            if (twice) TListBox::handleEvent(ev);    // it focuses the item clicked
            message(owner, evCommand, cmStampAdd, this);
            clearEvent(ev);
        } else {
            TListBox::handleEvent(ev);
            if (focused != before) message(owner, evBroadcast, cmStampFocus, this);
        }
    }
};

class TStampDialog : public TDialog {
public:
    TStampDialog(const TRect& bounds, const std::vector<Primer>& primers)
        : TWindowInit(&TStampDialog::initFrame), TDialog(bounds, "Stamp Primers"), available(primers) {
        // Available | Preview | Selected, then the buttons, where to put them, and how.
        const int W = size.x, top = 2, rows = std::max(6, size.y - 15), side = std::max(15, (W - 6) / 4);
        const int left = 3 + side + 1, right = W - 3 - side - 1;
        auto column = [&](int x1, int x2, const char* label) {
            insert(new TLabel(TRect(x1, top - 1, x2, top), label, nullptr));
            auto* bar = new TScrollBar(TRect(x2 - 1, top, x2, top + rows));
            insert(bar);
            return bar;
        };
        auto* bar = column(3, 3 + side, "~A~vailable");
        insert(availList = new TStampListBox(TRect(3, top, 2 + side, top + rows), bar));
        bar = column(left, right, "Preview");
        insert(preview = new TStampPreview(TRect(left, top, right - 1, top + rows), bar));
        bar = column(right + 1, W - 3, "~S~elected");
        insert(selectedList = new TListBox(TRect(right + 1, top, W - 4, top + rows), 1, bar));

        auto button = [&](int x1, int x2, int y, const char* label, ushort command, ushort flags = bfNormal) {
            insert(new TButton(TRect(x1, y, x2, y + 2), label, command, flags));
        };
        int y = top + rows + 1;
        button(3, 14, y, "~A~dd ->", cmStampAdd);
        button(15, 28, y, "<- ~R~emove", cmStampRemove);
        button(29, 42, y, "+~3~ random", cmStampRnd3);
        button(43, 54, y, "C~l~ear", cmStampClear);

        y += 3;
        ushort first = 0;
        insert(new TLabel(TRect(3, y, 12, y + 1), "Position:", nullptr));
        spot = new TRadioButtons(TRect(12, y, W - 14, y + 3),
            new TSItem("~C~entre", new TSItem("Rando~m~", new TSItem("~T~op-left", new TSItem("Top-ri~g~ht",
            new TSItem("~B~ottom-right", new TSItem("Bottom-le~f~t", new TSItem("C~u~stom X,Y", nullptr))))))));
        spot->setData(&first);
        insert(spot);
        auto number = [&](int row, const char* label) {
            insert(new TLabel(TRect(W - 13, row, W - 11, row + 1), label, nullptr));
            auto* input = new TInputLine(TRect(W - 11, row, W - 5, row + 1), 6);
            ww::setInput(input, "0");
            insert(input);
            return input;
        };
        xInput = number(y, "X:");
        yInput = number(y + 1, "Y:");

        y += 4;
        mode = new TRadioButtons(TRect(3, y, W - 3, y + 1),
            new TSItem("~L~ocked (immune to rules)", new TSItem("Se~e~ded (rules can modify)",
            new TSItem("Can~v~as (primer IS the grid — art evolves)", nullptr))));
        mode->setData(&first);
        insert(mode);

        button(W / 2 - 12, W / 2 - 2, y + 2, " Stamp! ", cmStampGo, bfDefault);
        button(W / 2 + 2, W / 2 + 12, y + 2, "Cancel", cmCancel);
        rebuildLists();
        updatePreview();
    }

    // Gray, where the desktop's own dialogs take the theme.
    TPalette& getPalette() const override {
        static TPalette pal(cpGrayDialog, sizeof(cpGrayDialog) - 1);
        return pal;
    }

    void handleEvent(TEvent& ev) override {
        TDialog::handleEvent(ev);
        if (ev.what == evBroadcast && ev.message.command == cmStampFocus && ev.message.infoPtr == availList) {
            updatePreview();
            clearEvent(ev);
        }
        if (ev.what != evCommand) return;
        const int from = availList->focused, gone = selectedList->focused;
        switch (ev.message.command) {
            case cmStampAdd: add(from); break;
            case cmStampRemove: if (gone >= 0 && gone < (int)selected.size()) selected.erase(selected.begin() + gone); break;
            case cmStampRnd3: for (int i = 0; i < 3; ++i) add(rand() % (int)available.size()); break;
            case cmStampClear: selected.clear(); break;
            case cmStampGo:
                if (selected.empty()) add(from);     // the one looked at is enough
                if (!selected.empty()) endModal(cmStampGo);
                break;
            default: return;
        }
        if (ev.message.command != cmStampGo) rebuildLists();
        clearEvent(ev);
    }

    bool canvas() const { return choice(mode) == 2; }
    std::vector<GenStamp> stamps(TPoint grid) const {
        char x[8] = {}, y[8] = {};
        xInput->getData(x);
        yInput->getData(y);
        std::vector<GenStamp> out;
        for (const Primer& p : selected) {
            out.push_back({p.path, std::atoi(x), std::atoi(y), choice(mode) == 0});
            putStamp(out.back(), choice(spot), grid);
        }
        return out;
    }

    std::vector<Primer> selected;

private:
    static int choice(TRadioButtons* r) {
        ushort v = 0;
        r->getData(&v);
        return v;
    }
    void add(int i) { if (i >= 0 && i < (int)available.size()) selected.push_back(available[i]); }
    void updatePreview() {
        const int i = availList->focused;
        if (i >= 0 && i < (int)available.size()) preview->load(available[i].path);
    }
    void rebuildLists() {
        static const char* const spots[] = {" @C", " @?", " @TL", " @TR", " @BR", " @BL", " @XY"};
        std::vector<std::string> a, s;
        for (const Primer& p : available) a.push_back(p.name);
        for (const Primer& p : selected) s.push_back(p.name + spots[choice(spot)]);
        availList->newList(makeStringCollection(a));
        selectedList->newList(makeStringCollection(s));
    }

    const std::vector<Primer> available;
    TStampListBox* availList;
    TListBox* selectedList;
    TStampPreview* preview;
    TRadioButtons *spot, *mode;
    TInputLine *xInput, *yInput;
};

} // namespace

// ── The lab ─────────────────────────────────────────────────────────────────

TGenerativeLabView::TGenerativeLabView(const TRect& bounds, TScrollBar* bar)
    : TScriptView(bounds, bar, "generative", "generative_stream.py") {}

const char* const TGenerativeLabView::kNoPreset =
    "err preset is game-of-life, corners-bleed, eno-bloom, coral-reef, mycelium, crystal, tidal, erosion, aurora, spiral-life or random";
bool TGenerativeLabView::isPreset(const std::string& name) {
    if (name.empty() || name == "random") return true;
    for (const Preset& p : kPresets) if (name == p.name) return true;
    return false;
}
void TGenerativeLabView::start(const std::string& name, int with) {
    if (name == "random") presetIndex = kRandom;
    for (int i = 0; i < kRandom; ++i) if (name == kPresets[i].name) presetIndex = i;
    if (with >= 0) seed = with;
    if (!name.empty() || with >= 0) launch();
}

std::string TGenerativeLabView::preset() const { return presetIndex < kRandom ? kPresets[presetIndex].name : "random"; }
void TGenerativeLabView::nextPreset() { presetIndex = (presetIndex + 1) % (kRandom + 1); }

std::string TGenerativeLabView::arguments() const {
    std::string s = " --preset " + preset() + " --max-ticks " + std::to_string(maxTicks) + " --snapshot " + shell_quote(fileName(".yml"));
    for (const GenStamp& st : stamps)
        s += " --stamp " + shell_quote(st.path + ":" + std::to_string(st.x) + ":" + std::to_string(st.y) + (st.locked ? ":locked" : ":seeded"));
    return canvasMode ? s + " --canvas" : s;
}

std::vector<TScriptView::Button> TGenerativeLabView::buttons() const {
    std::vector<Button> b;
    for (int i = 0; i < kRandom; ++i)
        b.push_back({"[" + std::to_string((i + 1) % 10) + ":" + kPresets[i].label + "] ", i == presetIndex});
    b.push_back({"[0:???] ", presetIndex == kRandom});
    b.push_back({"[Spc:Pause] ", paused});
    b.push_back({"[M:Mutate] ", false});
    b.push_back({stamps.empty() ? "[P:Stamp] " : "[P:Stamp(" + std::to_string(stamps.size()) + ")] ", !stamps.empty()});
    if (!stamps.empty()) b.push_back({"[X:Clear] ", false});
    b.push_back({"[R:New] [S:Save] [I:Info]", false});
    return b;
}

std::string TGenerativeLabView::status() const {
    return (!running() ? "DONE" : paused ? "PAUSED" : "RUNNING") + (statusLine.empty() ? "" : "  " + statusLine);
}

std::string TGenerativeLabView::heading() const { return "Generative Lab -- " + preset() + " -- seed " + std::to_string(seed); }

bool TGenerativeLabView::key(char ch) {
    if (ch >= '0' && ch <= '9') {
        presetIndex = ch == '0' ? kRandom : ch - '1';
        reseed();
        return true;
    }
    switch (ch) {
        case 'm': case 'M': mutate(); break;
        case 'p': case 'P': pickStamps(); break;
        case 'x': case 'X': clearStamps(); break;
        case '.':
            if (!running() || !paused) return false;
            stepOnce();
            break;
        case 'i': case 'I':
            flash("1-9=preset 0=random r=new m=mutate p=stamp x=clear s=save");
            drawView();
            break;
        case '+': case '=': case '-': case '_':
            setSpeed((int)periodMs + (ch == '+' || ch == '=' ? -10 : 10));
            flash("Speed: " + std::to_string(periodMs) + "ms");
            drawView();
            break;
        default: return false;
    }
    return true;
}

void TGenerativeLabView::mutate() {
    seed = rand() % 100000;
    flash("MUTATED seed:" + std::to_string(seed));
    launch();
}

// Lets the script go for as long as one tick takes.
void TGenerativeLabView::stepOnce() {
    setPaused(false);
    usleep(50000);
    setPaused(true);
    poll();
    drawView();
}

void TGenerativeLabView::setSpeed(int ms) {
    periodMs = (unsigned)std::max(10, std::min(500, ms));
    stopTimer();
    startTimer();
}

// ── Stamps ──────────────────────────────────────────────────────────────────

TPoint TGenerativeLabView::grid(bool canvas) const {
    const int by = !canvas && presetIndex < kRandom && kPresets[presetIndex].dots ? 2 : 1;
    return {(size.x - 2) / by, (size.y - 3) / by};
}

void TGenerativeLabView::addStamps(const std::vector<GenStamp>& more, bool canvas) {
    canvasMode = canvas;
    if (canvas) stamps.assign(1, more[0]);
    else stamps.insert(stamps.end(), more.begin(), more.end());
}

void TGenerativeLabView::clearStamps() {
    stamps.clear();
    canvasMode = false;
    flash("Stamps cleared");
    launch();
}

void TGenerativeLabView::pickStamps() {
    const std::vector<Primer> all = primers();
    if (all.empty()) {
        flash("No primer files found");
        return drawView();
    }
    const int w = std::max(70, size.x * 9 / 10), h = std::max(28, size.y * 9 / 10);
    TRect r(0, 0, w, h);
    r.move((size.x - w) / 2, (size.y - h) / 2);
    auto* dialog = new TStampDialog(r, all);
    dialog->selectNext(False);
    if (owner->execView(dialog) == cmStampGo) {
        const bool canvas = dialog->canvas();
        const auto picked = dialog->stamps(grid(canvas));
        addStamps(picked, canvas);
        flash(canvas ? "Canvas: " + dialog->selected[0].name + " (art evolves)"
                     : "Stamped " + std::to_string(picked.size()) + " primer" + (picked.size() > 1 ? "s" : ""));
        launch();
    }
    TObject::destroy(dialog);
}

// ── Commands ────────────────────────────────────────────────────────────────

namespace {
std::string yes(bool b) { return b ? "true" : "false"; }
std::string no(const std::string& why) { return "{\"ok\":false,\"error\":\"" + why + "\"}"; }
}

std::string TGenerativeLabView::info() const {
    std::string s = "{\"preset\":\"" + preset() + "\",\"preset_index\":" + std::to_string(presetIndex) + ",\"seed\":" + std::to_string(seed) +
                    ",\"speed_ms\":" + std::to_string(periodMs) + ",\"running\":" + yes(running()) + ",\"paused\":" + yes(paused) +
                    ",\"canvas_mode\":" + yes(canvasMode) + ",\"stamp_count\":" + std::to_string(stamps.size()) + ",\"max_ticks\":" +
                    std::to_string(maxTicks) + ",\"line_count\":" + std::to_string(lines.size()) + ",\"status\":\"" + statusLine +
                    "\",\"stamps\":[";
    for (size_t i = 0; i < stamps.size(); ++i)
        s += std::string(i ? "," : "") + "{\"path\":\"" + stamps[i].path + "\",\"x\":" + std::to_string(stamps[i].x) + ",\"y\":" +
             std::to_string(stamps[i].y) + ",\"locked\":" + yes(stamps[i].locked) + "}";
    s += "],\"presets\":[";
    for (const Preset& p : kPresets) s += std::string("\"") + p.name + "\",";
    return s + "\"random\"]}";
}

std::string TGenerativeLabView::handleApiAction(const std::string& action, const std::map<std::string, std::string>& params) {
    auto text = [&](const char* key, const char* otherwise = "") -> std::string {
        auto it = params.find(key);
        return it != params.end() ? it->second : otherwise;
    };
    auto number = [&](const char* key, int otherwise) {
        auto it = params.find(key);
        return it != params.end() ? std::atoi(it->second.c_str()) : otherwise;
    };
    const auto withSeed = [&](const std::string& before = "") { return "{\"ok\":true" + before + ",\"seed\":" + std::to_string(seed) + "}"; };
    const auto withPreset = [&] { return withSeed(",\"preset\":\"" + preset() + "\""); };

    if (action == "get_info") return info();
    if (action == "set_preset") {
        const std::string wanted = text("name");
        const int index = number("index", -1);
        if (!isPreset(wanted)) return no(kNoPreset + 4);
        if (wanted == "random") presetIndex = kRandom;
        else if (!wanted.empty()) { for (int i = 0; i < kRandom; ++i) if (wanted == kPresets[i].name) presetIndex = i; }
        else if (index >= 0 && index <= kRandom) presetIndex = index;
        else return no("need name or index");
        reseed();
        return withPreset();
    }
    if (action == "cycle_preset") { nextPreset(); reseed(); return withPreset(); }
    if (action == "set_seed") { seed = number("seed", rand() % 100000); launch(); return withSeed(); }
    if (action == "new_seed") { reseed(); return withSeed(); }
    if (action == "mutate") { mutate(); return withSeed(); }
    if (action == "pause" || action == "resume" || action == "toggle_pause") {
        const bool on = action == "toggle_pause" ? !paused : action == "pause";
        if (running() && paused != on) {
            setPaused(on);
            flash(on ? "PAUSED" : "RESUMED");
            drawView();
        }
        return "{\"ok\":true,\"paused\":" + yes(action == "toggle_pause" ? paused : on) + "}";
    }
    if (action == "step") { if (running() && paused) stepOnce(); return "{\"ok\":true}"; }
    if (action == "save") { save(); return "{\"ok\":true}"; }
    if (action == "set_speed") { setSpeed(number("ms", (int)periodMs)); return "{\"ok\":true,\"speed_ms\":" + std::to_string(periodMs) + "}"; }
    if (action == "set_max_ticks") {
        maxTicks = number("ticks", maxTicks);
        return "{\"ok\":true,\"max_ticks\":" + std::to_string(maxTicks) + "}";
    }
    if (action == "stamp") {
        const std::string path = text("path"), mode = text("mode", "locked"), where = text("position", "custom");
        if (path.empty()) return no("need path");
        GenStamp st {path, number("x", 0), number("y", 0), mode != "seeded" && mode != "canvas"};
        putStamp(st, where == "centre" || where == "center" ? Centre : where == "random" ? Random : Custom, grid());
        addStamps({st}, mode == "canvas");
        flash("Stamped: " + path);
        launch();
        return "{\"ok\":true,\"stamp_count\":" + std::to_string(stamps.size()) + ",\"canvas_mode\":" + yes(canvasMode) + "}";
    }
    if (action == "clear_stamps") { clearStamps(); return "{\"ok\":true,\"stamp_count\":0}"; }
    if (action == "list_primers") {
        std::string s = "{\"ok\":true,\"primers\":[";
        for (const Primer& p : primers()) s += std::string(s.back() == '[' ? "" : ",") + "{\"name\":\"" + p.name + "\",\"path\":\"" + p.path + "\"}";
        return s + "]}";
    }
    return no("unknown action: " + action);
}

std::string TGenerativeLabView::describeState() const {
    std::string s = "generative lab, preset " + (presetIndex == kRandom ? std::string("random") : std::to_string(presetIndex)) + ", seed " +
                    std::to_string(seed) + ", " + std::to_string(stamps.size()) + " primers stamped, canvas mode " + ww::onOff(canvasMode) +
                    ", " + std::to_string(lines.size()) + " lines drawn";
    if (!statusLine.empty()) s += "; status: " + ww::clipText(statusLine, 60);
    return s;
}

TGenerativeLabWindow::TGenerativeLabWindow(const TRect& bounds)
    : TWindowInit(&TWindow::initFrame), TTileWindow(bounds, "Generative Lab") {
    TRect r = inside();
    TScrollBar* bar = sideBar(r);
    insert(view = new TGenerativeLabView(r, bar));
}

TWindow* createGenerativeLabWindow(const TRect& bounds) { return new TGenerativeLabWindow(bounds); }
