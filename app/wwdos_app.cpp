// The desktop application: how it starts, the event loop, and what each menu command does.
// wwdos_app.h says which file holds the rest.

#define Uses_TKeys
#define Uses_TButton
#define Uses_TDialog
#define Uses_TFileDialog
#define Uses_TInputLine
#define Uses_TLabel
#define Uses_TStaticText
#define Uses_TText
#define Uses_MsgBox
#include "desk_clock.h"
#include "rogue_view.h"
#include "deep_signal_view.h"
#include "wwdos_app.h"

#include "animated_score_view.h"
#include "app_commands.h"
#include "ascii_image_view.h"
#include "browser_view.h"
#include "desk_feature.h"
#include "desk_mosh.h"
#include "glass.h"
#include "desk_sprites.h"
#include "desk_status.h"
#include "ega_theme.h"
#include "feed_view.h"
#include "figlet_text_view.h"
#include "figlet_utils.h"
#include "frame_file_player_view.h"
#include "llm/base/auth_config.h"
#include "llm/base/command_pipe.h"
#include "backrooms_tv_view.h"
#include "core/json_utils.h"
#include "paint/paint_window.h"
#include "pan_mode.h"
#include "resident_hands.h"
#include "resident_input.h"
#include "resident_life.h"
#include "resident_listen.h"
#include "resident_room.h"
#include "resident_senses.h"
#include "resident_teach.h"
#include "room_chat_view.h"
#include "screen_text.h"
#include "sound/sound_host.h"
#include "terminal_transport.h"
#include "text_editor_view.h"
#include "tvterm_view.h"
#include "wibwob_background.h"
#include "wibwob_view.h"
#include "window_type_registry.h"
#include "windows/frame_animation_window.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <csignal>
#include "wild.h"
#include "sun.h"
#include "carry.h"
#include "dive.h"
#include "still.h"
#include "removals.h"
#include "when_window.h"
#ifdef __EMSCRIPTEN__
#include "app_api.h"
#include "web/page_bridge.h"
#endif

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <memory>

TWindow* createAsciiGridDemoWindow(const TRect& bounds);   // ascii_grid_view.cpp
TWindow* api_open_window_type(TWwdosApp& app, const WindowTypeSpec& spec, const TRect* bounds);

// The games' headers declare these two; the rest are in app_commands.h.
const ushort cmRogueHackTerminal = 218;
const ushort cmDeepSignalTerminal = 220;

// SIGTERM or SIGHUP (a shutdown, a closed terminal): the residents write their self to disk
// from idle(), then the app quits. tvision's own SIGTERM handler chains to this one.
static volatile sig_atomic_t g_quitSignal = 0;
static void onQuitSignal(int signo) { g_quitSignal = signo; }

// After the signal the desk has one thing left to do. A dialog, a menu or a drag has an event loop of its own,
// where Exit alone would be lost, so every loop gets what ends it, over and over, until the app's own takes Exit.
static bool g_closing = false;
static void closingEvent(TEvent& event)
{
    static int turn = 0;
    event = {};
    switch (turn++ % 4) {
        case 0: event.what = evCommand; event.message.command = cmQuit; break;
        case 1: event.what = evKeyDown; event.keyDown.keyCode = kbEsc; break;
        case 2: event.what = evCommand; event.message.command = cmCancel; break;   // a dialog puts its own back for Esc
        case 3: event.what = evMouseUp; break;
    }
}
static std::string g_closeHow = "Exit";   // how the app closed, for the desk's resume report

// The key typed into Tools > API Key, shared by every chat window (wibwob_view.cpp asks for it).
static std::string g_runtimeApiKey;
std::string getAppRuntimeApiKey() { return g_runtimeApiKey; }

// The first modules-private/*/primers or modules/*/primers there is; app/primers in an old checkout.
std::string findPrimerDir()
{
    auto isDir = [](const std::string& path) {
        struct stat st;
        return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
    };
    for (const char* base : {"modules-private", "modules"}) {
        DIR* dir = opendir(base);
        if (!dir) continue;
        std::string found;
        while (struct dirent* entry = found.empty() ? readdir(dir) : nullptr) {
            const std::string candidate = std::string(base) + "/" + entry->d_name + "/primers";
            if (entry->d_name[0] != '.' && isDir(candidate)) found = candidate;
        }
        closedir(dir);
        if (!found.empty()) return found;
    }
    return isDir("app/primers") ? "app/primers" : "primers";
}

// --- Start ---

TWwdosApp::TWwdosApp() :
    TProgInit(&TWwdosApp::initStatusLine,
              &TWwdosApp::initMenuBar,
              &TWwdosApp::initDeskTop)
{
    rescanWorkspaces();

    // Sync module primers (modules-private/*/primers/) into backrooms primers/
    // so they appear in the TV dialog and the CLI can resolve them immediately.
    syncModulePrimers();

    auto openHerbarium = [this](const std::string& path, const std::string& title) {
        TRect r(0, 0, 46, 22);
        r.move(std::max(0, (deskTop->size.x - 46) / 2), std::max(0, (deskTop->size.y - 22) / 2));
        api_open_text_view_path(*this, path, &r);
        api_window_title(*this, lastRegisteredWindowId_, title);
    };
#ifdef __EMSCRIPTEN__
    // Browser build: no Unix socket API, no LLM engine, no saved layout. Open four
    // primers from the embedded library as the start screen and stop here.
    struct BootWindow { const char *title, *file; int x, y, w, h; };
    static const BootWindow bootScene[] = {
        {"the island",   "/modules/wibwob-2026/primers/place-island-sun-over-sea.txt",   4,  2, 46, 19},
        {"WWW",          "/modules/wibwob-2026/primers/place-castle-tower-www-flag.txt", 54, 3, 17, 16},
        {"Wib&Wob",      "/modules/wibwob-2026/primers/face-wib-and-wob-small-pair.txt", 75, 5, 18, 11},
        {"the wibblers", "/modules/wibwob-2026/primers/being-wibblers-im-happy.txt",     20, 23, 24, 9},
    };
    page::takeFiles();
    if (!page::startsEmpty()) for (const auto &bw : bootScene)
        openAnimationFilePath(bw.file, TRect(bw.x, bw.y, bw.x + bw.w, bw.y + bw.h), false, false, bw.title);
    wireResidents();   // they sleep and dream here too: a dream asks these hooks for its window's id
    wireSound();   // the machine's sound plays in the browser too (WebAudio, started on the first key or click)
    sprites::findWindow = [this](const std::string& id) { return findWindowById(id); };
    wild::openText = openHerbarium;
    wild::heard = page::heard;
    when::heard = page::heard;
    sun::heard = carry::heard = dive::heard = still::heard = removals::heardOutside = page::heard;
    wild::wake();
    return;
#endif

    wireResidents();
    wireLife();
    wireDeskStatus();
    startIpc();
    ww::featuresStart(*this);   // desk_feature.h
    wireSound();

    // A layout to start with: a room's own, or workspaces/sprites-default.json for sprite users
    // (scripts/sprite-user-session.sh sets the variable).
    const char* layoutPath = std::getenv("WIBWOB_LAYOUT_PATH");
    if (layoutPath && layoutPath[0] != '\0') {
        fprintf(stderr, "[wibwob] Restoring layout from WIBWOB_LAYOUT_PATH=%s\n", layoutPath);
        const std::string why = loadWorkspaceFromFile(layoutPath);
        if (!why.empty()) fprintf(stderr, "[wibwob] WARNING: Failed to restore layout from %s: %s\n", layoutPath, why.c_str());
    }

    scrambleEngine.init(".");
    // WIBWOB_SCRAMBLE_DEFAULT opens Scramble at the start, small ("smol") or tall.
    const std::string scramble = std::getenv("WIBWOB_SCRAMBLE_DEFAULT") ? std::getenv("WIBWOB_SCRAMBLE_DEFAULT") : "";
    if (!scramble.empty()) cycleScramble();
    if (scramble == "tall") cycleScramble();

    // The residents wake last, so the boot screen is in front (resident_life.cpp).
    life::wake();
    wild::openText = openHerbarium;
    wild::wake();
}

TDeskTop* TWwdosApp::initDeskTop(TRect r)
{
    r.a.y = 1;
    r.b.y--;
    TDeskTop* desktop = new TDeskTop(r);
    if (TView* plain = desktop->background) {   // Turbo Vision's own wallpaper has one colour
        TWibWobBackground::floor = [](int y, TScreenCell* row, int width) {
            return removals::paint(y, row, width) || still::paint(y, row, width) || dive::paint(y, row, width) || carry::paint(y, row, width) || sun::paint(y, row, width);
        };
        auto* bg = new TWibWobBackground(plain->getBounds(), '\xB1', 7, 1);
        desktop->remove(plain);
        destroy(plain);
        if (ww::isEga()) bg->setPreset("ega");
        bg->growMode = gfGrowHiX | gfGrowHiY;
        desktop->background = bg;
        desktop->insertBefore(bg, desktop->first());
    }
    return desktop;
}

// The app palette comes from the theme (app/ega_theme.cpp): the black-and-white palette
// by default, Turbo Vision's Borland colours in exact 24-bit EGA when the theme is ega.
// Both carry the eight window-colour families at indices 136..199.
TPalette& TWwdosApp::getPalette() const
{
    TPalette& p = ww::appPalette();
    // The frame and title of a brown window that is not in front: black, since grey on brown cannot be read. The films
    // keep the grey (app/readable.h), so this is not in ega_theme.cpp. 192 is the first of the brown window's eight.
    p[192] = ww::egaAttr(0, 6);
    return p;
}

void TWwdosApp::run()
{
    TApplication::run();
    ww::featuresStop(*this);
    wild::close();
    life::close("exit");   // the self goes back to disk while the desktop still exists
    deskstatus::shutdown(g_closeHow);
}

int main()
{
    std::signal(SIGTERM, onQuitSignal);
    std::signal(SIGHUP, onQuitSignal);
    // A write to a pipe or socket whose reader has gone (the chat's Node bridge after it exits, a
    // client that hung up) must fail with EPIPE, not end the app without a word: SIGPIPE's default.
    signal(SIGPIPE, SIG_IGN);
    // The terminal's own 16 colours, for the colour under a figure on the desk shade (docs/desk-sprites.md).
    sprites::readTermPalette();
    // Detect auth mode once before any LLM consumer initialises.
    AuthConfig::instance().detect();
    // WWDOS_THEME=ega starts in the Borland EGA colours (default: monochrome).
    ww::initThemeFromEnv();
    ww::setRepaintHook([](TView* v) {
        if (auto* tw = dynamic_cast<TWibWobTerminalWindow*>(v)) tw->markDirty();
    });

    ww::clockStart();   // before the first timer
    TWwdosApp app;
    app.run();
    return 0;
}

// --- Events ---

void TWwdosApp::getEvent(TEvent& event)
{
    if (g_closing) return closingEvent(event);
    resident::settle();   // window changes since the last event belong to its author
    if (resident::takeEvent(event)) return;
    bool fromPut = pending.what != evNothing;
    glass::look();              // what each pane of glass shows, before any layer goes on (docs/glass.md)
    deskmosh::screenBefore();   // the optional screen layer shows only while the screen flushes
    ww::featuresScreenShow();    // the features' layers go over the mosh's and come off before it (desk_feature.h)
    pan::beforeEvent();
    if (fromPut || !ww::featuresGiveEvent(event)) TApplication::getEvent(event);
    pan::afterEvent();
    ww::featuresScreenLift();
    deskmosh::screenAfter();
    // The key that wakes the residents or closes the boot screen is used up here, before it is
    // logged as the person's typing: it is logged once, as what it did.
    if (!fromPut && (event.what & (evKeyDown | evMouseDown))) deskstatus::personSeen();
    if (!fromPut && (event.what & (evKeyDown | evMouseDown | evMouseWheel))) wild::personSeen();
    if (!fromPut && (event.what & (evKeyDown | evMouse))) life::consoleInput(event);
    resident::noteOrigin(event, fromPut);
    resident::afterBase(event);
    deskmosh::noteEvent(event);   // Esc twice stops a desk mosh
    pan::handleInput(event);      // Alt+drag / Alt+wheel pan the camera (docs/pan-mode.md)
    ww::featuresAfterEvent(*this, event);   // desk_feature.h
}

void TWwdosApp::putEvent(TEvent& event)
{
    if (resident::interceptPut(event)) return;
    resident::notePut(event);
    TApplication::putEvent(event);
}

void TWwdosApp::idle()
{
    ww::featuresScreenLift();   // idle work reads and draws the true screen
    TApplication::idle();
    stepSweep();
#ifdef __EMSCRIPTEN__
    page::poll([this](const std::string& name, const std::map<std::string, std::string>& kv) -> std::string {
        if (name == "open_text") {
            auto at = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? 0 : std::atoi(it->second.c_str()); };
            TRect r(at("x"), at("y"), at("x") + std::max(12, at("w")), at("y") + std::max(5, at("h")));
            std::string path = kv.count("path") ? kv.at("path") : "";
            api_open_text_view_path(*this, path, &r);
            return api_window_title(*this, lastRegisteredWindowId_, path.substr(path.rfind('/') + 1));
        }
        return ww::deskRun(*this, name, kv);
    });
#endif
    still::tick();
    dive::tick();
    carry::tick();
    sun::tick();          // the floor, before anything that stands on it
    wild::tick();         // before the sprites: it supplies their layer
    sprites::tick();
    deskmosh::tick();
    life::tick();
    ww::deskRecordTick();
    deskstatus::tick();   // the desk's OSC 7501 status to the terminal it runs in
    sound::poll();   // MIDI input to the synth (app/sound)
    if (g_quitSignal) {
        ww::featuresStop(*this);
        wild::close();
        life::close(g_quitSignal == SIGTERM ? "SIGTERM" : "SIGHUP");
        g_closeHow = g_quitSignal == SIGTERM ? "SIGTERM" : "SIGHUP";
        g_quitSignal = 0;
        g_closing = true;
    }

    // Poll IPC server for incoming API commands
    if (ipcServer && !ww::clockStepping()) ipcServer->poll();   // a step came in through it
    // Poll Scramble async LLM calls (non-blocking)
    scrambleEngine.poll();
    // Residents inside the app answer the person's gestures (resident_hands.cpp).
    resident::tickReflexes();
    resident::tickSelftest();
    resident::tickListen();
    resident::tickRoom();
    TFeedView::tickAll();   // feeds follow the act log
    ww::featuresTick(*this);   // desk_feature.h


    // Broadcast terminal update check so tvterm windows refresh
    message(this, evBroadcast, TWibWobTerminalWindow::termConsts.cmCheckTerminalUpdates, nullptr);
}

// --- Menu commands ---

// Menu commands that open a window by type. margin: cells left free at the sides and at the
// top and bottom of the desk; 0 is the type's own size, centred.
static const struct { ushort command; const char* type; int marginX, marginY; } kWindowMenu[] = {
    {cmWhen, "when", 0, 0},
    {cmAnimatedBlocks, "blocks", 10, 5},
    {cmAnimatedGradient, "animated_gradient", 10, 5},
    {cmAnimatedScore, "score", 12, 6},
    {cmVerseField, "verse", 2, 1},
    {cmOrbitField, "orbit", 2, 1},
    {cmMyceliumField, "mycelium", 2, 1},
    {cmTorusField, "torus", 2, 1},
    {cmCubeField, "cube", 2, 1},
    {cmMonsterPortal, "monster_portal", 2, 1},
    {cmHill, "hill", 2, 1},
    {cmMonsterVerse, "monster_verse", 2, 1},
    {cmMonsterCam, "monster_cam", 2, 1},
    {cmMicropolisAscii, "micropolis_ascii", 2, 1},
    {cmQuadra, "quadra", 2, 1},
    {cmSnake, "snake", 2, 1},
    {cmRogue, "rogue", 2, 1},
    {cmDeepSignal, "deep_signal", 2, 1},
    {cmAppLauncher, "app_launcher", 0, 0},
    {cmAsciiGallery, "gallery", 0, 0},
};

// The Score view of the current window opens its colour dialog.
static void chooseScoreColour()
{
    auto* score = ww::childView<TAnimatedScoreView>(dynamic_cast<TGroup*>(TProgram::deskTop->current));
    if (score) score->openBackgroundPaletteDialog();
    else messageBox("No Animated Score view is active.", mfInformation | mfOKButton);
}

void TWwdosApp::handleEvent(TEvent& event)
{
    if (event.what != evCommand) { TApplication::handleEvent(event); return; }

    // A command's handler may run a dialog of its own (File > Open) and open windows after it closes:
    // those windows are the command's author's, not whoever the dialog's loop saw last. Hold the
    // author for the whole handler and settle before letting go.
    resident::WhoScope commandAuthor(resident::currentWho());
    struct SettleOnExit { ~SettleOnExit() { resident::settle(); } } settleOnExit;

    const ushort cmd = event.message.command;
    const size_t featureItem = cmd - ww::kFeatureMenuBase;
    // The Residents menu, the desk mosh, the terminals' transport, the logbook and the guestbook.
    if (resident::listenHandleCommand(cmd) || resident::handleCommand(cmd) || deskmosh::handleCommand(cmd) ||
        termtransport::handleCommand(cmd) || life::handleCommand(cmd)) {
        clearEvent(event);
        return;
    }
    // A desk feature's menu item runs its command line as whoever chose it (desk_feature.h).
    if (cmd >= ww::kFeatureMenuBase && featureItem < ww::featureMenuItems().size()) {
        ww::featureRunAs(*this, ww::featureMenuItems()[featureItem].line, resident::currentWho());
        clearEvent(event);
        return;
    }
    TApplication::handleEvent(event);
    if (event.what == evCommand && runCommand(cmd, event)) clearEvent(event);
}

// True when the command was one of the app's.
bool TWwdosApp::runCommand(ushort cmd, const TEvent& event)
{
    for (const auto& item : kWindowMenu) {
        if (cmd != item.command) continue;
        const TRect r = deskInset(item.marginX, item.marginY);
        api_open_window_type(*this, *find_window_type_by_name(item.type), item.marginX ? &r : nullptr);
        return true;
    }
    auto* figletWindow = dynamic_cast<TFigletTextWindow*>(deskTop->current);
    TFigletTextView* figletView = figletWindow ? figletWindow->getFigletView() : nullptr;
    if (cmd >= cmFigletCatFontBase && cmd < cmFigletCatFontBase + 200) {
        const std::string& font = figlet::fontByIndex(cmd - cmFigletCatFontBase);
        if (figletView && !font.empty()) figletView->setFont(font);
        return true;
    }
    if (cmd >= cmRecentWorkspace && cmd < cmRecentWorkspace + kMaxRecentWorkspaces) {
        const size_t i = cmd - cmRecentWorkspace;
        if (i < recentWorkspaces_.size()) openWorkspaceFile(std::string(recentWorkspaces_[i]));
        return true;
    }

    const TRect wide = deskInset(2, 1);
    std::string file;
    switch (cmd) {
        case still::cmStill: still::toggle(); break;
        case dive::cmDive: dive::toggle(); break;
        case carry::cmCarry: carry::toggle(); break;
        case sun::cmSun: sun::toggle(); break;
        case wild::cmWild: wild::handleCommand(cmd); break;
        // File
        case cmNewWindow: newTestWindow(); break;
        case cmNewGradientH: newGradientWindow(TGradientWindow::gtHorizontal); break;
        case cmNewGradientV: newGradientWindow(TGradientWindow::gtVertical); break;
        case cmNewGradientR: newGradientWindow(TGradientWindow::gtRadial); break;
        case cmNewGradientD: newGradientWindow(TGradientWindow::gtDiagonal); break;
        case cmNewDonut: openOnDesk(new TFrameAnimationWindow(nextCascade(48, 14), "", "app/donut.txt")); break;
        case cmOpenAnimation:   // the gallery sends the path with the command
            if (event.message.infoPtr) openAnimationFilePath((const char*) event.message.infoPtr);
            else if (pickFile((findPrimerDir() + "/*.txt").c_str(), "Open Text/Animation File", 100, file)) openAnimationFilePath(file);
            break;
        case cmOpenImageFile:
            if (pickFile("*.{png,jpg,jpeg}", "Open Image File", 101, file))
                openOnDesk(createAsciiImageWindowFromFile(nextCascade(68, 24), file));
            break;
        case cmOpenMonodraw: if (pickFile("*.monojson", "Open Monodraw File", 101, file)) openMonodrawFile(file); break;
        case cmSaveWorkspace: saveWorkspace(); break;
        case cmSaveWorkspaceAs: saveWorkspaceAs(); break;
        case cmOpenWorkspace: openWorkspace(); break;
        case cmManageWorkspaces: manageWorkspaces(); break;

        // Edit
        case cmScreenshot: takeScreenshot(); break;
        case cmPatternContinuous: setPatternMode(true); break;
        case cmPatternTiled: setPatternMode(false); break;
        case cmFigletEditText: if (figletView) figletView->showEditTextDialog(); break;
        case cmFigletMoreFonts: if (figletView) figletView->showFontListDialog(); break;

        // View
        case cmPanHome: pan::panTo(0, 0); break;
        case cmAsciiGridDemo: deskTop->insert(createAsciiGridDemoWindow(deskInset(10, 5))); break;
        case cmScoreBgColor: chooseScoreColour(); break;
        case cmBackroomsTv: api_spawn_backrooms_tv(*this, &wide, nullptr); break;
        case cmTr808: api_spawn_tr808(*this, nullptr, {}); break;
        case cmSynth: sound::command("open_synth", {}); break;
        case cmNewPaintCanvas:
            openOnDesk(createPaintWindow(ww::centred(deskTop->getExtent(), deskTop->size.x * 9 / 10, deskTop->size.y * 9 / 10)));
            break;
        case cmNewFigletText: api_spawn_figlet_text(*this, nullptr, "Hello", "standard", false, false); break;
        case cmScrambleCat:
        case cmScrambleExpand: cycleScramble(); break;
        case cmScrambleReply: deliverScrambleReply(); break;
        case cmScrambleCancel: if (scrambleEngine.isBusy()) scrambleEngine.haiku().cancelAsync(); break;
        case cmCtxGalleryToggle:
        case cmDeskGallery: api_desktop_gallery(*this, !galleryMode_); break;
        case cmRogueHackTerminal: openRogueTerminal(*this, event.message.infoInt != 0); break;
        case cmDeepSignalTerminal: openDeepSignalTerminal(*this, event.message.infoInt); break;

        // Window (Turbo Vision's own TApplication does Cascade and Tile)
        case cmTextEditor: {
            TWindow* w = createTextEditorWindow(deskInset(5, 3));
            deskTop->insert(w);
            registerWindow(w);
            break;
        }
        case cmBrowser: newBrowserWindow(); break;
        case cmOpenTerminal: api_spawn_terminal(*this, &wide); break;
        case cmOpenTransparentText:
            if (pickFile((findPrimerDir() + "/*.txt").c_str(), "Open Text File (Transparent BG)", 100, file))
                api_open_text_view_path(*this, file, nullptr);
            break;
        case cmSendToBack: if (deskTop->current && deskTop->background) deskTop->current->putInFrontOf((TView*) deskTop->background); break;
        case cmCloseAll: closeAll(); break;

        // Tools
        case cmFeed: api_spawn_feed(*this, nullptr, ""); break;
        case cmWibWobChat: newWibWobWindow(); break;
        case cmRoomChat: newRoomChatWindow(); break;
        case cmRoomPresence: {   // these two carry what the socket was given (api_content.cpp)
            std::unique_ptr<std::vector<RoomParticipant>> people(static_cast<std::vector<RoomParticipant>*>(event.message.infoPtr));
            TRoomChatWindow* room = getRoomChatWindow();
            if (people && room) room->updatePresence(*people);
            break;
        }
        case cmRoomChatReceive: {
            std::unique_ptr<RoomChatMessage> msg(static_cast<RoomChatMessage*>(event.message.infoPtr));
            TRoomChatWindow* room = getRoomChatWindow();
            if (msg && room) room->receiveMessage(*msg);
            break;
        }
        case cmRepaint: deskTop->drawView(); break;
        case cmQuantumPrinter:
            messageBox("🚀 QUANTUM PRINTER ACTIVATED! 🚀\n\nPrinting reality at 42Hz...", mfInformation | mfOKButton);
            break;
        case cmApiKey: showApiKeyDialog(); break;

        // Help
        case cmAbout:
        case cmKeyboardShortcuts:
        case cmApiKeyHelp:
        case cmLlmStatus: showHelp(cmd); break;
        default: return false;
    }
    return true;
}

// --- Windows ---

TRect TWwdosApp::deskInset(int marginX, int marginY)
{
    TRect r = deskTop->getExtent();
    r.grow(-marginX, -marginY);
    return r;
}

TRect TWwdosApp::nextCascade(int width, int height)
{
    const int step = windowNumber++ % 10;
    return TRect(2 + step * 2, 1 + step, 2 + step * 2 + width, 1 + step + height);
}

std::string TWwdosApp::openOnDesk(TWindow* w)
{
    if (!w) return "";
    if (w->title && !*w->title) { delete[] (char*) w->title; w->title = nullptr; }      // an empty one leaves a hole in the frame's line
    deskTop->insert(w);
    return registerWindow(w);
}

void TWwdosApp::newTestWindow(const TRect* bounds)
{
    const TRect r = nextCascade(48, 14);
    auto* w = new TTestPatternWindow(bounds ? *bounds : r);
    deskTop->insert(w);
    if (bounds) registerWindow(w);   // one opened by the menu gets its id when somebody asks (findWindowById)
}

void TWwdosApp::newGradientWindow(TGradientWindow::GradientType type, const TRect* bounds)
{
    const TRect r = nextCascade(48, 14);
    openOnDesk(new TGradientWindow(bounds ? *bounds : r, type));
}

void TWwdosApp::newBrowserWindow(const TRect* bounds)
{
    TWindow* w = createBrowserWindow(bounds ? *bounds : deskInset(3, 2));
    openOnDesk(w);
    if (auto* browser = dynamic_cast<TBrowserWindow*>(w)) browser->fetchUrl("https://symbient.life");
}

// The menu keeps one chat: it raises the one that is open.
void TWwdosApp::newWibWobWindow()
{
    if (auto* open = ww::frontWindow<TWibWobWindow>()) {
        deskTop->setCurrent(open, TDeskTop::normalSelect);
        return;
    }
    TWindow* w = createWibWobWindow(TRect(2, 1, 82, 28), "Wib&Wob Chat");
    openOnDesk(w);
    if (w) w->select();
    else messageBox("Failed to create Wib&Wob Chat window.", mfError | mfOKButton);
}

void TWwdosApp::newRoomChatWindow()
{
    const int step = windowNumber++ % 8;
    TWindow* w = createRoomChatWindow(TRect(4 + step * 2, 2 + step, 100 + step * 2, 28 + step));
    openOnDesk(w);
    if (w) w->select();
    else messageBox("Failed to create Room Chat window.", mfError | mfOKButton);
}

void TWwdosApp::openAnimationFilePath(const std::string& path)
{
    openAnimationFilePath(path, calculateWindowBounds(path));
}

void TWwdosApp::openAnimationFilePath(const std::string& path, const TRect& bounds, bool frameless, bool shadowless, const std::string& title)
{
    windowNumber++;
    openOnDesk(new TFrameAnimationWindow(bounds, title.c_str(), path, frameless, shadowless));
}

// The middle of the desk, sized to the text, or to its largest frame when the file is an animation
// (frames are divided by lines of four dashes).
TRect TWwdosApp::calculateWindowBounds(const std::string& filePath)
{
    int width = 48, height = 13;
    std::ifstream file(filePath, std::ios::in | std::ios::binary);
    const bool opened = file.is_open();
    if (opened) {
        const bool animated = hasFrameDelimiters(filePath);
        int lines = 0, total = 0;
        width = height = 0;
        for (std::string line; std::getline(file, line); ++total) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (animated && line == "----") { lines = 0; continue; }
            // Display columns (UTF-8 aware), not bytes.
            width = std::max(width, (int) TText::width(TStringView(line.c_str(), line.size())));
            height = std::max(height, ++lines);
        }
        if (!height) height = total;   // nothing but dividers
    }
    const TPoint desk = deskTop->size;
    width = std::max(20, std::min(width + 2, (int) desk.x));   // 2 for the frame
    height = std::max(5, std::min(height + 2, desk.y - 2));
    const int x = opened ? std::max(0, (desk.x - width) / 2) : 2, y = opened ? std::max(0, (desk.y - height) / 2) : 1;
    return TRect(x, y, x + width, y + height);
}

bool TWwdosApp::pickFile(const char* pattern, const char* title, ushort history, std::string& path)
{
    char name[MAXPATH];
    strcpy(name, pattern);
    if (executeDialog(new TFileDialog(pattern, title, "~N~ame", fdOpenButton, history), name) == cmCancel) return false;
    path = name;
    return true;
}

// The API server turns a Monodraw file into text and sends it to the text editor.
void TWwdosApp::openMonodrawFile(const std::string& fileName)
{
    const std::string body = "{\"file_path\": \"" + json_escape(fileName) + "\", \"target\": \"text_editor\", "
                             "\"mode\": \"replace\", \"flatten\": true, \"insert_header\": true}";
    const std::string cmd = "curl -s -X POST 'http://127.0.0.1:8089/monodraw/load' -H 'Content-Type: application/json' "
                            "-d " + shell_quote(body) + " > /dev/null 2>&1 &";
    if (std::system(cmd.c_str()) == 0) messageBox("Importing Monodraw file to text editor...", mfInformation | mfOKButton);
    else messageBox("Failed to import Monodraw file. Is API server running?", mfError | mfOKButton);
}

void TWwdosApp::closeAll()
{
    for (TWindow* w : ww::deskWindows())
        if (w->flags & wfClose) w->close();
}

void TWwdosApp::setPatternMode(bool continuous)
{
    USE_CONTINUOUS_PATTERN = continuous;
    messageBox(continuous ? "Pattern mode set to: Continuous (Diagonal)" : "Pattern mode set to: Tiled (Cropped)",
               mfInformation | mfOKButton);
}

void TWwdosApp::showApiKeyDialog()
{
    const TPoint desk = deskTop->size;
    TRect r(0, 0, 56, 14);
    r.move((desk.x - 56) / 2, (desk.y - 14) / 2);
    TDialog* dlg = new TDialog(r, "API Key");
    dlg->insert(new TStaticText(TRect(3, 2, 53, 3), "Used by Scramble (Haiku) and Wib&Wob Chat."));
    dlg->insert(new TLabel(TRect(3, 4, 53, 5), "Anthropic API key (sk-ant-...):", nullptr));
    TInputLine* input = new TInputLine(TRect(3, 5, 53, 6), 256);
    dlg->insert(input);
    dlg->insert(new TStaticText(TRect(3, 7, 53, 8), g_runtimeApiKey.empty()
        ? "No key set (or use ANTHROPIC_API_KEY env var)" : "Key configured (runtime override active)"));
    dlg->insert(new TStaticText(TRect(3, 8, 53, 9), "See Help > API Key Help for details."));
    dlg->insert(new TButton(TRect(12, 10, 24, 12), "~O~K", cmOK, bfDefault));
    dlg->insert(new TButton(TRect(30, 10, 42, 12), "Cancel", cmCancel, bfNormal));
    input->select();   // or the last one inserted has the keys
    const bool chosen = deskTop->execView(dlg) == cmOK;
    char typed[256] = "";
    if (chosen) input->getData(typed);
    TObject::destroy(dlg);
    if (!chosen) return;

    std::string key = typed;
    key.erase(0, key.find_first_not_of(' '));
    key.erase(key.find_last_not_of(' ') + 1);
    if (key.empty()) {
        messageBox("No key entered.", mfWarning | mfOKButton);
        return;
    }
    g_runtimeApiKey = key;
    scrambleEngine.setApiKey(key);
    message(deskTop, evBroadcast, cmApiKeyChanged, nullptr);   // the chats start their engine again
    fprintf(stderr, "[app] api key set via dialog (len=%zu)\n", key.size());
    if (key.compare(0, 6, "sk-ant") == 0) messageBox("API key set. Chat will use Anthropic API.", mfInformation | mfOKButton);
    else messageBox("Key set, but doesn't look like an Anthropic key (expected sk-ant-...).", mfWarning | mfOKButton);
}

// The screen as Turbo Vision holds it, as plain text and with its colours, in logs/screenshots/.
std::string TWwdosApp::takeScreenshot(bool showDialog)
{
    mkdir("logs", 0755);
    mkdir("logs/screenshots", 0755);
    char stamp[80];
    time_t now = time(nullptr);
    strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", localtime(&now));
    const std::string base = std::string("logs/screenshots/tui_") + stamp;

    std::string saved;
    auto write = [&](const std::string& path, const std::string& text) {
        std::ofstream(path) << text;
        if (access(path.c_str(), F_OK) == 0) saved += " " + path;
    };
    write(base + ".txt", ww::screenText());
    write(base + ".ans", ww::screenAnsi());
    if (!showDialog) return saved;
    if (saved.empty()) messageBox("Capture failed (screen buffer paths failed).", mfError | mfOKButton);
    else messageBox(("Saved capture:" + saved).c_str(), mfInformation | mfOKButton);
    return saved;
}

extern std::string api_preview_figlet(const std::string& text, const std::string& font, int width);
std::string api_sprite_command(const std::string& name, const std::map<std::string, std::string>& kv) {
    auto font = kv.find("font"), text = kv.find("text");
    if (font == kv.end() || text == kv.end()) return sprites::command(name, kv);
    auto big = kv;                                            // font=: the words in big letters
    big["text"] = api_preview_figlet(text->second, font->second, 1000);
    if (big["text"].rfind("err ", 0) == 0) return big["text"];
    return sprites::command(name, big);
}

// --- What a desk feature needs from the app (desk_feature.h) ---
namespace ww {
std::string deskInsert(TWwdosApp& app, TWindow* w) { return app.openOnDesk(w); }
TWindow* deskFind(TWwdosApp& app, const std::string& id) { return app.findWindowById(id); }
std::string deskIdOf(TWwdosApp& app, TWindow* w) { return app.idOf(w); }
std::string deskRun(TWwdosApp& app, const std::string& line) {
    std::string cmd, r = run_command_line(app, line, cmd);
    while (!r.empty() && (r.back() == '\n' || r.back() == '\r')) r.pop_back();
    return r;
}
// A command and its parameters as the socket writes them.
std::string commandLine(const std::string& name, const std::map<std::string, std::string>& kv) {
    std::string line = name;
    for (const auto& p : kv) {
        line += " " + p.first + "=";
        for (unsigned char c : p.second) {
            if (std::isalnum(c) || (c && std::strchr("-_.~", c))) { line += (char) c; continue; }
            char hex[4];
            std::snprintf(hex, sizeof hex, "%%%02X", c);
            line += hex;
        }
    }
    return line;
}
std::string deskRun(TWwdosApp& app, const std::string& name, const std::map<std::string, std::string>& kv) { return deskRun(app, "cmd:" + commandLine(name, kv)); }
std::string deskRunAs(TWwdosApp& app, const std::string& name, const std::map<std::string, std::string>& kv, const resident::Who& who) {
    resident::ipcAs(who);
    return deskRun(app, name, kv);
}
}  // namespace ww
