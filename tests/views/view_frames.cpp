// Draws the desktop's animated windows with a stopped clock and fixed chance, and prints every frame.
//
// Two builds of the same views print the same text, so a refactor is checked with diff:
//   tests/compare_builds.sh origin/main
//
// Time, rand() seeds and std::random_device are replaced below, and timers fire only when this
// program says so. A view that reads anything else (the network, the self on disk) does not belong here.

#define Uses_TApplication
#define Uses_TDeskTop
#define Uses_TWindow
#define Uses_TKeys
#define Uses_TEvent
#define Uses_TScreen
#define Uses_TScreenCell
#define Uses_TPalette
#include <tvision/tv.h>

#include "describe.h"

#include <sys/time.h>
#include <time.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

// ── A clock and dice that only move when told ───────────────────────────────
static long long g_nowMs = 1000000;
extern "C" int clock_gettime(clockid_t, struct timespec* ts) noexcept {
    ts->tv_sec = g_nowMs / 1000;
    ts->tv_nsec = (g_nowMs % 1000) * 1000000L;
    return 0;
}
extern "C" time_t time(time_t* out) noexcept {
    time_t t = (time_t) (g_nowMs / 1000);
    if (out) *out = t;
    return t;
}
std::random_device::result_type std::random_device::_M_getval() { return 1993; }

// What the views ask of wwdos_app.cpp, which is not linked here.
extern const ushort cmRogueHackTerminal = 218;
extern const ushort cmDeepSignalTerminal = 220;
std::string findPrimerDir() { return "modules/wibwob-2026/primers"; }

// ── The windows ─────────────────────────────────────────────────────────────
TWindow* createGenerativeVerseWindow(const TRect&);
TWindow* createGenerativeMyceliumWindow(const TRect&);
TWindow* createGenerativeOrbitWindow(const TRect&);
TWindow* createGenerativeTorusWindow(const TRect&);
TWindow* createGenerativeCubeWindow(const TRect&);
TWindow* createGenerativeMonsterCamWindow(const TRect&);
TWindow* createGenerativeMonsterPortalWindow(const TRect&);
TWindow* createGenerativeMonsterVerseWindow(const TRect&);
TWindow* createGenerativeLabWindow(const TRect&);
TWindow* createContourMapWindow(const TRect&, int, int, int, bool, bool);
TWindow* createGameOfLifeWindow(const TRect&);
TWindow* createAnimatedBlocksWindow(const TRect&);
TWindow* createAnimatedGradientWindow(const TRect&);
TWindow* createAnimatedScoreWindow(const TRect&);
TWindow* createAnimatedAsciiWindow(const TRect&);
TWindow* createQuadraWindow(const TRect&);
TWindow* createSnakeWindow(const TRect&);
TWindow* createRogueWindow(const TRect&);
TWindow* createDeepSignalWindow(const TRect&);
TWindow* createMicropolisAsciiWindow(const TRect&);
static TWindow* contour(const TRect& r) { return createContourMapWindow(r, 0, 5, 5, false, false); }

struct Item { const char* name; TWindow* (*make)(const TRect&); };
static const Item kItems[] = {
    {"verse", createGenerativeVerseWindow},
    {"mycelium", createGenerativeMyceliumWindow},
    {"orbit", createGenerativeOrbitWindow},
    {"torus", createGenerativeTorusWindow},
    {"cube", createGenerativeCubeWindow},
    {"monster_cam", createGenerativeMonsterCamWindow},
    {"monster_portal", createGenerativeMonsterPortalWindow},
    {"monster_verse", createGenerativeMonsterVerseWindow},
    {"generative_lab", createGenerativeLabWindow},
    {"contour_map", contour},
    {"life", createGameOfLifeWindow},
    {"blocks", createAnimatedBlocksWindow},
    {"animated_gradient", createAnimatedGradientWindow},
    {"score", createAnimatedScoreWindow},
    {"ascii", createAnimatedAsciiWindow},
    {"quadra", createQuadraWindow},
    {"snake", createSnakeWindow},
    {"rogue", createRogueWindow},
    {"deep_signal", createDeepSignalWindow},
    {"city", createMicropolisAsciiWindow},
};

// ── The desktop, and its hand-cranked timers ────────────────────────────────
class FrameApp : public TApplication {
public:
    FrameApp() : TProgInit(&TProgram::initStatusLine, &TProgram::initMenuBar, &TProgram::initDeskTop) {}
    struct Timer { long long due; int period; };
    std::map<size_t, Timer> timers;
    size_t next = 0;
    std::string log;   // timers started and stopped since the last frame
    TTimerId setTimer(uint ms, int period) override {
        timers[++next] = {g_nowMs + (long long) ms, period};
        log += " +" + std::to_string(ms) + "/" + std::to_string(period);
        return (TTimerId) next;
    }
    void killTimer(TTimerId id) override {
        if (timers.erase((size_t) id)) log += " -";
    }
    // Only a dialog that a key opened asks for events here: note it and cancel it.
    void getEvent(TEvent& e) override {
        log += " dialog";
        e = TEvent();
        e.what = evCommand;
        e.message.command = cmCancel;
    }
    // Moves the clock to the next timer that is due and fires it. False when none is running.
    bool crank() {
        size_t id = 0;
        for (auto& t : timers) if (!id || t.second.due < timers[id].due) id = t.first;
        if (!id) return false;
        Timer& t = timers[id];
        if (t.due > g_nowMs) g_nowMs = t.due;
        if (t.period >= 0) t.due = g_nowMs + t.period; else timers.erase(id);
        message(deskTop, evBroadcast, cmTimerExpired, (void*) id);
        return true;
    }
};

static unsigned hash(const std::string& s) {
    unsigned h = 2166136261u;
    for (unsigned char c : s) h = (h ^ c) * 16777619u;
    return h;
}

// The screen as text, one hash of its colours, and what the window says it is.
static void frame(FrameApp& app, const Item& it, const char* moment, FILE* out, bool cells, TWindow* w) {
    std::string text, colours;
    TRect r = w->getBounds();
    r.move(app.deskTop->origin.x, app.deskTop->origin.y);
    for (int y = r.a.y; y < r.b.y && y < TScreen::screenHeight; ++y) {
        for (int x = r.a.x; x < r.b.x && x < TScreen::screenWidth; ++x) {
            const TScreenCell& c = TScreen::screenBuffer[y * TScreen::screenWidth + x];
            if (!c.character.isWideCharTrail()) {
                TStringView t = c.character.getText();
                text.append(t.data(), t.size());
            }
            colours.append((const char*) &c.attribute, sizeof(c.attribute));
        }
        text += "\n";
    }
    std::string state;
    TView* v = w->first();
    if (v) do { if (auto* d = dynamic_cast<ww::Describable*>(v)) state += d->describeState() + "|"; v = v->next; } while (v != w->first());
    std::fprintf(out, "%s %s text %08x colour %08x timers%s\n  %s\n", it.name, moment, hash(text), hash(colours), app.log.c_str(), state.c_str());
    app.log.clear();
    if (cells) std::fputs(text.c_str(), out);
}

int main(int argc, char** argv) {
    // view_frames <out.txt> [cells] [name]
    FILE* out = std::fopen(argc > 1 ? argv[1] : "/dev/null", "w");
    if (!out) return 2;
    bool cells = argc > 2 && !std::strcmp(argv[2], "cells");
    const char* only = argc > 3 ? argv[3] : nullptr;
    FrameApp app;
    int sheets = 0;
    for (const Item& it : kItems) {
        if (only && std::strcmp(only, it.name)) continue;
        g_nowMs = 1000000;
        std::srand(1993);
        app.timers.clear();
        app.next = 0;
        app.log.clear();
        TWindow* w = it.make(TRect(2, 1, 98, 31));
        app.deskTop->insert(w);
        frame(app, it, "open", out, cells, w);
        auto run = [&](int n) { for (int i = 0; i < n; ++i) if (!app.crank()) break; };
        for (int n : {1, 9, 60}) { run(n); frame(app, it, ("tick" + std::to_string(n)).c_str(), out, cells, w); }
        // Every printable key, and the arrows, each followed by two ticks. Escape and Enter are left to the dialogs.
        std::vector<ushort> keys;
        for (int c = ' '; c < 127; ++c) keys.push_back((ushort) c);
        for (ushort k : {kbUp, kbDown, kbLeft, kbRight, kbPgUp, kbPgDn, kbHome, kbEnd}) keys.push_back(k);
        for (char c : std::string("5 6 7 8 9 3 4 2 ")) { keys.push_back((ushort) (uchar) c); keys.push_back(c == ' ' ? kbLeft : kbRight); }   // builds in the city
        for (ushort k : keys) {
            TEvent e {};
            e.what = evKeyDown;
            e.keyDown.keyCode = k;
            app.deskTop->handleEvent(e);
            if (!w->owner) break;   // a key closed it
            run(2);
            char name[24];
            std::snprintf(name, sizeof(name), "key%04x", k);
            frame(app, it, name, out, cells, w);
        }
        if (w->owner) {
            TRect small(5, 3, 45, 15);
            w->changeBounds(small);
            run(3);
            frame(app, it, "small", out, cells, w);
            w->hide(); run(2); w->show(); run(2);
            frame(app, it, "shown", out, cells, w);
            app.deskTop->remove(w);
            TObject::destroy(w);
        }
        std::fprintf(out, "%s closed, %d timers left\n", it.name, (int) app.timers.size());
        ++sheets;
    }
    std::fclose(out);
    return sheets ? 0 : 1;
}
