// Prof. Mycelium's Personal HyphaeComputer (1985): a tuiforge render at 80x50 with a life of its own.
//
//   mycelium_pc [render-dir]        default $HOME/Repos/tuiforge/renders/mycelium-pc-1985/default
//
// The render is the background. apply_overlay() paints the state of the machine on it: the
// calculator, the rotating palette, the Sporensi (Reversi) board, the catalogue, his blinking
// glasses, the lights. idle() moves that state along, and a key or a click pokes at it.
// The places are those of scenes/mycelium-pc-1985/scene.yaml in tuiforge; a tui.regions file in
// the render directory ("region <name> x0 y0 x1 y1") moves the ones a click looks for.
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
#include "tuiforge_grid.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <random>
#include <sstream>

namespace {

const int kHeight = 50;
using Clock = std::chrono::steady_clock;
using Ms = std::chrono::milliseconds;

struct Region { int x0, y0, x1, y1; };      // corners included
using Regions = std::map<std::string, Region>;

void load_regions(const std::string& dir, Regions& regions) {
    std::ifstream in(dir + "/tui.regions");
    if (!in) {
        std::fprintf(stderr, "mycelium_pc: tui.regions not found, using built-in defaults\n");
        return;
    }
    for (std::string line; std::getline(in, line);) {
        std::istringstream words(line.substr(0, line.find('#')));
        std::string kind, name;
        Region r;
        if (words >> kind >> name >> r.x0 >> r.y0 >> r.x1 >> r.y1 && kind == "region") regions[name] = r;
    }
    std::fprintf(stderr, "mycelium_pc: loaded %zu named regions from tui.regions\n", regions.size());
}

const int kNumbers[] = {9, 42, 128, 1024, 1985, 640, 16, 256};              // what the calculator shows in turn
const uchar kRainbow[] = {0xC, 0x4, 0xE, 0xA, 0xB, 0x1, 0xD, 0x5};          // the palette window, top to bottom
const struct { int row, col; } kKeys[] = {                                  // the calculator's: 789 456 123 0.=
    {13, 58}, {13, 60}, {13, 62}, {15, 58}, {15, 60}, {15, 62}, {17, 58}, {17, 60}, {17, 62}, {19, 58}, {19, 60}, {19, 62}};
const struct { int from, to; } kButtons[] = {{44, 50}, {52, 57}, {59, 65}, {67, 73}};   // the taskbar's, on row 26
const char* const kBlack = "●";
const char* const kWhite = "○";
const struct { int row, col; const char* glyph; } kSpores[] = {             // the game, on empty squares of the board
    {19, 47, kBlack}, {19, 49, kWhite}, {19, 51, kBlack}, {21, 51, kWhite}, {22, 53, kBlack},
    {22, 55, kWhite}, {23, 45, kBlack}, {23, 51, kWhite}, {18, 47, kWhite}, {18, 49, kBlack}};
const int kNumberCount = 8, kKeyCount = 12, kButtonCount = 4, kSporeCount = 10, kCatalogue = 6;

struct AppState {
    int calc_value {9}, palette_shift {0}, catalog_idx {0}, spores_placed {0}, taskbar_active {0};
    int calc_key_flash {-1};                    // the key that is lit, or -1
    int scan_row {8};                           // the row of the CRT's scan line, 8 to 27
    int glitch_row {-1}, glitch_col {-1};       // the cell whose colours are swapped, or -1
    bool led_on {true}, eyes_closed {false}, spore_pulse {false}, floppy_a_on {false}, floppy_b_on {false};
    bool autoplay {false};

    int more_blinks {0};                        // he blinks in bursts, as people do
    Clock::time_point led, scan, pulse, clock;                          // last done
    Clock::time_point auto_calc, auto_palette, auto_catalog, auto_spore;
    Clock::time_point blink, open_eyes, nudge, taskbar, floppy_a, floppy_b, key_up, glitch, glitch_end;     // due
};

void apply_overlay(const TuiGrid& base, const AppState& s, const Regions& regions, TuiGrid& out) {
    out = base;
    auto paint = [&](int row, int from, int to, int fg, int bg) {
        for (int col = from; col <= to; ++col) { out.at(row, col).fg = (uchar)fg; out.at(row, col).bg = (uchar)bg; }
    };
    auto write = [&](int row, int col, const char* text) { for (; *text; ++text) out.at(row, col++).glyph = *text; };
    auto swap = [&](int row, int from, int to) { for (int col = from; col <= to; ++col) out.at(row, col).swapColours(); };
    char text[16];

    std::snprintf(text, sizeof text, "%7d", s.calc_value);
    write(11, 58, text);
    paint(11, 58, 64, 0x0, 0x7);
    for (int i = 0; i < 8; ++i) paint(10 + i, 66, 73, kRainbow[(i + s.palette_shift + 1) % 8], kRainbow[(i + s.palette_shift) % 8]);
    for (int i = 0; i < std::min(s.spores_placed, kSporeCount); ++i) {
        TuiCell& c = out.at(kSpores[i].row, kSpores[i].col);
        c.glyph = kSpores[i].glyph;
        c.fg = kSpores[i].glyph == kBlack ? 0x0 : 0xF;
    }
    swap(10 + s.catalog_idx, 43, 55);
    if (s.eyes_closed) for (int col : {11, 12, 13, 21, 22, 23}) out.at(14, col).glyph = "─";
    if (!s.led_on) for (int col : {46, 70}) out.at(33, col).glyph = " ";
    if (s.floppy_a_on) { out.at(33, 49).glyph = kBlack; out.at(33, 49).fg = 0xA; }
    if (s.floppy_b_on) { out.at(33, 67).glyph = kBlack; out.at(33, 67).fg = 0xA; }
    paint(26, kButtons[s.taskbar_active].from, kButtons[s.taskbar_active].to, 0x0, 0xB);
    if (s.calc_key_flash >= 0) paint(kKeys[s.calc_key_flash].row, kKeys[s.calc_key_flash].col, kKeys[s.calc_key_flash].col, 0xF, 0xC);

    const auto board = regions.find("board");
    if (s.spore_pulse && board != regions.end())            // the spores on the board breathe
        for (int row = board->second.y0; row <= board->second.y1; ++row)
            for (int col = board->second.x0; col <= board->second.x1; ++col) {
                std::string& glyph = out.at(row, col).glyph;
                if (glyph == kBlack) glyph = "◉";
                else if (glyph == kWhite) glyph = "◎";
            }
    if (s.glitch_row >= 0) swap(s.glitch_row, s.glitch_col, s.glitch_col);
    for (int col = 43; col <= 73; ++col) out.at(s.scan_row, col).fg |= 8;

    // The time, over the masthead's NOV 1985.
    const std::time_t t = std::time(nullptr);
    std::strftime(text, sizeof text, "%H:%M:%S", std::localtime(&t));
    write(0, 27, text);
}

const ushort cmCalcCycle = 2001, cmPalRotate = 2002, cmBoardPlace = 2003, cmCatalogNext = 2004, cmMycBlink = 2005,
             cmReset = 2006, cmToggleAuto = 2007;
const struct { const char* keys; ushort command; } kPokes[] = {
    {"cC", cmCalcCycle}, {"pP", cmPalRotate}, {"sS", cmBoardPlace}, {"kKlL", cmCatalogNext}, {"bB", cmMycBlink},
    {"rR", cmReset}, {"aA", cmToggleAuto}};
const struct { const char* region; ushort command; } kPlaces[] = {
    {"calc", cmCalcCycle}, {"palette", cmPalRotate}, {"board", cmBoardPlace}, {"catalog", cmCatalogNext}, {"face", cmMycBlink}};

struct Machine {
    TuiGrid base {kHeight};
    AppState state;
    Regions regions;
};

class TMachineView : public TView {
public:
    TMachineView(const TRect& r, const Machine& machine) : TView(r), machine(machine) {
        options |= ofFramed;
        eventMask = evMouseDown | evKeyDown;
    }
    void draw() override {
        TuiGrid now(kHeight);
        apply_overlay(machine.base, machine.state, machine.regions, now);
        now.draw(*this);
    }
    void handleEvent(TEvent& ev) override {
        TView::handleEvent(ev);
        if (ev.what != evMouseDown) return;
        const TPoint p = makeLocal(ev.mouse.where);
        clearEvent(ev);
        for (const auto& place : kPlaces) {
            const Region& r = machine.regions.at(place.region);
            if (p.x < r.x0 || p.x > r.x1 || p.y < r.y0 || p.y > r.y1) continue;
            message(TProgram::application, evCommand, place.command, nullptr);
            return;
        }
    }
private:
    const Machine& machine;
};

class MyceliumApp : public TApplication {
public:
    MyceliumApp(const std::string& dir)
        : TProgInit(&MyceliumApp::initStatusLine, &MyceliumApp::initMenuBar, &MyceliumApp::initDeskTop),
          rng(std::random_device{}()) {
        if (!m.base.load(dir)) std::fprintf(stderr, "error: missing tui.txt/tui.fg/tui.bg in %s\n", dir.c_str());
        m.regions = {{"calc", {57, 10, 65, 21}}, {"palette", {66, 9, 73, 17}}, {"board", {43, 17, 55, 24}},
                     {"catalog", {43, 10, 55, 15}}, {"face", {8, 12, 29, 16}}};
        load_regions(dir, m.regions);
        reset();
        auto* window = new TuiGridWindow(centredOn(deskTop->getExtent(), TuiGrid::width + 2, kHeight + 2), "Prof. Mycelium -- HyphaeCom-1");
        TRect inside = window->getExtent();
        inside.grow(-1, -1);
        window->insert(view = new TMachineView(inside, m));
        deskTop->insert(window);
    }

    static TMenuBar* initMenuBar(TRect r) {
        r.b.y = r.a.y + 1;
        return new TMenuBar(r,
            *new TSubMenu("~F~ile", kbAltF) +
                *new TMenuItem("~R~eset", cmReset, kbAltR, hcNoContext, "Alt-R") +
                *new TMenuItem("Toggle ~A~utoplay", cmToggleAuto, kbAltA, hcNoContext, "Alt-A") +
                newLine() +
                *new TMenuItem("E~x~it", cmQuit, kbAltX, hcNoContext, "Alt-X") +
            *new TSubMenu("~P~oke", kbAltP) +
                *new TMenuItem("~C~alc cycle", cmCalcCycle, kbCtrlC) +
                *new TMenuItem("~P~alette rotate", cmPalRotate, kbCtrlP) +
                *new TMenuItem("~S~porensi move", cmBoardPlace, kbCtrlS) +
                *new TMenuItem("Catalog ~n~ext", cmCatalogNext, kbCtrlN) +
                *new TMenuItem("~B~link Mycelium", cmMycBlink, kbCtrlB));
    }

    static TStatusLine* initStatusLine(TRect r) {
        r.a.y = r.b.y - 1;
        return new TStatusLine(r,
            *new TStatusDef(0, 0xFFFF) +
                *new TStatusItem("~Alt-X~ Exit", kbAltX, cmQuit) +
                *new TStatusItem("~C~alc", 0, cmCalcCycle) +
                *new TStatusItem("~P~alette", 0, cmPalRotate) +
                *new TStatusItem("~S~pore", 0, cmBoardPlace) +
                *new TStatusItem("Cata~l~og", 0, cmCatalogNext) +
                *new TStatusItem("~B~link", 0, cmMycBlink) +
                *new TStatusItem("~A~uto", 0, cmToggleAuto) +
                *new TStatusItem("~R~eset", 0, cmReset));
    }

    void handleEvent(TEvent& ev) override {
        TApplication::handleEvent(ev);
        ushort command = ev.what == evCommand ? ev.message.command : 0;
        const char key = ev.what == evKeyDown ? ev.keyDown.charScan.charCode : 0;
        if (key) for (const auto& poke : kPokes) if (std::strchr(poke.keys, key)) command = poke.command;
        if (command && act(command)) clearEvent(ev);
    }

    void idle() override {
        TApplication::idle();
        const Clock::time_point now = Clock::now();
        bool changed = false;
        auto every = [&](Clock::time_point& last, int ms) {
            if (now - last < Ms(ms)) return false;
            last = now;
            return changed = true;
        };
        auto due = [&](Clock::time_point when) { return now >= when && (changed = true); };

        if (every(s.led, 1000)) s.led_on = !s.led_on;
        if (!s.eyes_closed && due(s.blink)) {
            s.eyes_closed = true;
            s.open_eyes = now + soon(180, 280);
        }
        if (s.eyes_closed && due(s.open_eyes)) {
            s.eyes_closed = false;
            if (s.more_blinks > 0) --s.more_blinks;
            nextBlink(now);
        }
        // Every so often one thing changes by itself. Autoplay has its own beat.
        if (!s.autoplay && due(s.nudge)) {
            nudge();
            s.nudge = now + soon(12000, 20000);
        }
        if (every(s.scan, 150) && ++s.scan_row > 27) s.scan_row = 8;
        if (every(s.pulse, 1200)) s.spore_pulse = !s.spore_pulse;
        every(s.clock, 1000);
        if (due(s.taskbar)) {
            s.taskbar_active = (s.taskbar_active + 1) % kButtonCount;
            s.taskbar = now + soon(1500, 3000);
        }
        // Two disk lights with rhythms of their own.
        if (due(s.floppy_a)) {
            s.floppy_a_on = !s.floppy_a_on;
            s.floppy_a = now + (s.floppy_a_on ? soon(200, 800) : soon(700, 2400));
        }
        if (due(s.floppy_b)) {
            s.floppy_b_on = !s.floppy_b_on;
            s.floppy_b = now + (s.floppy_b_on ? soon(150, 600) : soon(900, 3000));
        }
        if (s.calc_key_flash >= 0 && due(s.key_up)) s.calc_key_flash = -1;
        if (s.glitch_row < 0 && due(s.glitch)) {
            s.glitch_row = pick(1, kHeight - 4);        // not the masthead or the caption
            s.glitch_col = pick(0, TuiGrid::width - 1);
            s.glitch_end = now + Ms(100);
            s.glitch = now + soon(20000, 40000);
        }
        if (s.glitch_row >= 0 && due(s.glitch_end)) s.glitch_row = s.glitch_col = -1;
        if (s.autoplay) {
            if (every(s.auto_calc, 1500)) s.calc_value = kNumbers[++played % kNumberCount];
            if (every(s.auto_palette, 500)) turnPalette();
            if (every(s.auto_catalog, 900)) turnCatalogue();
            if (every(s.auto_spore, 2200)) dropSpore();
        }
        if (changed) view->drawView();
    }

private:
    Machine m;
    AppState& s {m.state};
    TMachineView* view;
    std::mt19937 rng;
    int asked {0}, played {0};      // the calculator's place in kNumbers, for the person and for autoplay

    int pick(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); }
    Ms soon(int lo, int hi) { return Ms(pick(lo, hi)); }

    void turnPalette() { s.palette_shift = (s.palette_shift + 1) % 8; }
    void turnCatalogue() { s.catalog_idx = (s.catalog_idx + 1) % kCatalogue; }
    void dropSpore() { s.spores_placed = (s.spores_placed + 1) % (kSporeCount + 1); }     // a full board clears

    void reset() {
        const Clock::time_point now = Clock::now();
        s = AppState();
        s.led = s.scan = s.pulse = s.clock = now;
        s.auto_calc = s.auto_palette = s.auto_catalog = s.auto_spore = now;
        s.blink = now + soon(3500, 8000);
        s.nudge = now + soon(12000, 20000);
        s.taskbar = now + soon(1500, 3000);
        s.floppy_a = now + soon(400, 1200);
        s.floppy_b = now + soon(700, 1800);
        s.glitch = now + soon(20000, 40000);
    }

    // One blink in five is double, one in twenty triple.
    void nextBlink(Clock::time_point now) {
        const int roll = pick(1, 100);
        if (s.more_blinks > 0) { s.blink = now + soon(150, 400); return; }
        s.blink = now + soon(3500, 8000);
        s.more_blinks = roll <= 20 ? 1 : roll <= 25 ? 2 : 0;
    }

    void blink() {
        s.eyes_closed = true;
        s.open_eyes = Clock::now() + soon(180, 280);
        if (s.blink < s.open_eyes) s.blink = s.open_eyes + soon(2500, 6000);
    }

    void nudge() {
        const int roll = pick(1, 100);
        if (roll <= 40) turnPalette();
        else if (roll <= 60) turnCatalogue();
        else if (roll <= 75) s.calc_value = kNumbers[pick(0, kNumberCount - 1)];
        else if (roll <= 88) dropSpore();
        else blink();
    }

    bool act(ushort command) {
        switch (command) {
            case cmCalcCycle:
                s.calc_value = kNumbers[++asked % kNumberCount];
                s.calc_key_flash = pick(0, kKeyCount - 1);
                s.key_up = Clock::now() + Ms(160);
                break;
            case cmPalRotate: turnPalette(); break;
            case cmBoardPlace: dropSpore(); break;
            case cmCatalogNext: turnCatalogue(); break;
            case cmMycBlink: blink(); break;
            case cmReset: reset(); break;
            case cmToggleAuto:
                s.autoplay = !s.autoplay;
                s.auto_calc = s.auto_palette = s.auto_catalog = s.auto_spore = Clock::now();
                break;
            default: return false;
        }
        view->drawView();
        return true;
    }
};

}  // namespace

int main(int argc, char** argv) {
    const char* home = std::getenv("HOME");
    std::string dir = argc >= 2 ? argv[1] : home ? std::string(home) + "/Repos/tuiforge/renders/mycelium-pc-1985/default" : "";
    if (dir.empty()) {
        std::fprintf(stderr,
            "usage: mycelium_pc [render-dir]\n"
            "  render-dir must contain tui.txt / tui.fg / tui.bg\n"
            "  (default: $HOME/Repos/tuiforge/renders/mycelium-pc-1985/default)\n");
        return 2;
    }
    while (dir.size() > 1 && dir.back() == '/') dir.pop_back();
    std::fprintf(stderr, "mycelium_pc: loading %s\n", dir.c_str());
    MyceliumApp app(dir);
    app.run();
    return 0;
}
