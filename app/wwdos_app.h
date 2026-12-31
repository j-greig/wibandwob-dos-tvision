// The desktop application, for the files that make it up:
//   wwdos_app.cpp       the class: start, events, idle, and what a menu command does
//   app_menus.cpp       the menu bar's and status line's items, the Help texts
//   app_chrome.cpp      how those two bars draw
//   app_residents.cpp   what the residents, the sound and the desk's status ask of the app
//   app_scramble.cpp    Scramble's window and her replies
//   app_workspace.cpp   workspaces: save, open, manage
//   api_spawn.cpp       the api_* functions that open windows
//   api_windows.cpp     the api_* functions about any window: get_state, move, title, colour ...
//   api_content.cpp     the api_* functions about what is in one: editor, chat, terminal, figlet, browser
//   api_paint.cpp       the api_* functions for paint windows
//   api_desktop.cpp     theme, texture and gallery mode
//   game_terminals.cpp  the shells Rogue and Deep Signal open
//   pan_mode.cpp        the camera over the desk
// The api_* functions are declared in app_api.h; the ones below are shared by these files alone.
#pragma once

#define Uses_TApplication
#define Uses_TDeskTop
#define Uses_TEvent
#define Uses_TFileDialog
#define Uses_TMenuBar
#define Uses_TPalette
#define Uses_TRect
#define Uses_TStatusLine
#define Uses_TWindow
#include <tvision/tv.h>

#include "api_ipc.h"
#include "desk_windows.h"
#include "pattern_windows.h"
#include "scramble_engine.h"
#include "scramble_view.h"

#include <chrono>
#include <deque>
#include <map>
#include <string>
#include <vector>

class TPaintCanvasView;
struct BackroomsChannel;

class TWwdosApp : public TApplication
{
public:
    TWwdosApp();
    void handleEvent(TEvent& event) override;
    bool runCommand(ushort cmd, const TEvent& event);
    // Resident input (resident_input.cpp) joins the person's event stream here.
    void getEvent(TEvent& event) override;
    void putEvent(TEvent& event) override;
    void idle() override;
    void run() override;
    TPalette& getPalette() const override;
    static TMenuBar* initMenuBar(TRect);
    static TStatusLine* initStatusLine(TRect);
    static TDeskTop* initDeskTop(TRect);

    // Windows. Everything below is public for the api_* functions, the app's other half.
    TRect deskInset(int marginX, int marginY);   // the desk without its margins
    TRect nextCascade(int width, int height);    // counts a window and steps down and right for it
    std::string openOnDesk(TWindow* w);        // onto the desk; its id, "" for no window
    void newTestWindow(const TRect* bounds = nullptr);
    void newGradientWindow(TGradientWindow::GradientType type, const TRect* bounds = nullptr);
    void newBrowserWindow(const TRect* bounds = nullptr);
    void newWibWobWindow();
    void newRoomChatWindow();
    void openAnimationFilePath(const std::string& path);
    void openAnimationFilePath(const std::string& path, const TRect& bounds, bool frameless = false,
                               bool shadowless = false, const std::string& title = "");
    TRect calculateWindowBounds(const std::string& filePath);
    bool pickFile(const char* pattern, const char* title, ushort history, std::string& path);
    void openMonodrawFile(const std::string& fileName);
    void closeAll();
    std::string takeScreenshot(bool showDialog = true);
    void setPatternMode(bool continuous);
    void showApiKeyDialog();
    int windowNumber = 0;

    // Workspaces (app_workspace.cpp)
    void openWorkspace();
    void saveWorkspace();
    void saveWorkspaceAs();
    void manageWorkspaces();
    std::string loadWorkspaceFromFile(const std::string& path);   // "" or why it did not open; asks and shows nothing
    // The same from the text of a workspace. ids gets, for each window that opened, its id in the text and its id now.
    std::string loadWorkspaceText(const std::string& data, std::map<std::string, std::string>* ids = nullptr);
    bool openWorkspaceFile(const std::string& path);              // for a person: a dialog says why not
    bool saveWorkspacePath(const std::string& path);
    std::string buildWorkspaceJson();
    void rescanWorkspaces();
    std::vector<std::string> recentWorkspaces_;
    std::string currentWorkspacePath_;   // the last one loaded or saved

    // Scramble (app_scramble.cpp)
    void cycleScramble();
    void adoptScramble(TScrambleWindow* window);
    void wireScrambleInput();
    bool askScramble(const std::string& text, std::string& answer);
    void deliverScrambleReply();
    void scrambleSays(const std::string& text, ScramblePose pose = spCount);
    TScrambleWindow* scrambleWindow = nullptr;
    ScrambleEngine scrambleEngine;
    std::string pendingScrambleReply;   // waits for the event loop to deliver it
    ScrambleDisplayState scrambleState = sdsHidden;

    // What the person typed to Scramble, relayed to other desks by get_state.
    struct ChatEntry { int seq; std::string sender; std::string text; };
    std::deque<ChatEntry> chatLog_;
    int chatSeq_ = 0;
    static constexpr int kChatLogMax = 50;

    // Window ids: w1, w2 ... An id lasts as long as its window; the maps are never cleared, since a
    // window with a new id reads as a new window to a joined desk.
    std::string registerWindow(TWindow* w, bool emit_event = true);
    TWindow* findWindowById(const std::string& id);
    std::string idOf(TWindow* w) const;   // "" for a window without one
    void forgetWindow(TWindow* w);
    void forgetClosedWindows();
    std::map<TWindow*, std::string> winToId;
    std::map<std::string, TWindow*> idToWin;
    std::string lastRegisteredWindowId_;

    // The socket
    void startIpc();
    void publishWindowEvent(const char* type, const std::string& id);
    ApiIpcServer::ConnectionStatus getIpcStatus() const {
        return ipcServer ? ipcServer->getConnectionStatus() : ApiIpcServer::ConnectionStatus{};
    }
    ApiIpcServer* ipcServer = nullptr;

    // What other parts of the desktop ask of the app (app_residents.cpp)
    void wireResidents();
    void wireLife();
    void wireDeskStatus();
    void wireSound();

    bool galleryMode_ = false;

    // Theme sweep: after a theme change with sweep_ms, idle() repaints the screen in
    // bands from the top, so the new colours roll down over sweep_ms.
    void stepSweep();
    bool sweepOn_ = false;
    std::chrono::steady_clock::time_point sweepT0_;
    int sweepMs_ = 0;
    int sweepDone_ = 0;

private:
    std::string assignId(TWindow* w);
    int apiIdCounter = 1;
};

const int kMaxRecentWorkspaces = 5;
std::string recentWorkspaceLabel(const std::string& path);   // file name and window count
std::vector<std::string> savedWorkspaces(int maxCount);      // newest first

const char* windowTypeName(TWindow* w);
std::string fileNameOf(const std::string& path);             // the part after the last slash
std::string findPrimerDir();

// Runs a game's little terminal show beside it; `script` is typed into the shell (game_terminals.cpp).
void openRogueTerminal(TWwdosApp& app, bool hacked);
void openDeepSignalTerminal(TWwdosApp& app, int signal);

void showHelp(ushort command);   // app_menus.cpp: About, Keyboard Shortcuts, API Key Help, LLM Status

std::string api_window_title(TWwdosApp& app, const std::string& id, const std::string& title);
void api_whole_line(TWindow* w);
std::string api_paint_export(TWwdosApp& app, const std::string& id);
std::string api_paint_save(TWwdosApp& app, const std::string& id, const std::string& path);
std::string api_paint_load(TWwdosApp& app, const std::string& id, const std::string& path);
std::string api_tr808_action(TWwdosApp& app, const std::map<std::string, std::string>& kv);
std::string api_desktop_preset(TWwdosApp& app, const std::string& preset);
std::string api_desktop_texture(TWwdosApp& app, const std::string& ch);
std::string api_desktop_color(TWwdosApp& app, int fg, int bg);
std::string api_desktop_gallery(TWwdosApp& app, bool on);
std::string desktopChar();   // the desk's texture character in UTF-8
std::string api_figlet_set_color(TWwdosApp& app, const std::string& id, const std::string& fg, const std::string& bg);
void api_open_text_view_path(TWwdosApp& app, const std::string& path, const TRect* bounds);
void api_spawn_backrooms_tv(TWwdosApp& app, const TRect* bounds, const BackroomsChannel* channel);
void api_spawn_feed(TWwdosApp& app, const TRect* bounds, const std::string& by);
void api_spawn_figlet_text(TWwdosApp& app, const TRect* bounds, const std::string& text, const std::string& font,
                           bool frameless, bool shadowless);
void api_spawn_terminal(TWwdosApp& app, const TRect* bounds);
void api_spawn_tr808(TWwdosApp& app, const TRect* bounds, const std::map<std::string, std::string>& kv);
