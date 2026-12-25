// A desk feature: one .cpp that adds commands, window types, menu items and a tick to the desktop
// without editing wwdos_app.cpp, command_registry.cpp or window_type_registry.cpp.
//
//   static std::string exec(TWwdosApp& app, const std::string& name,
//                           const std::map<std::string, std::string>& kv, bool* handled) { ... }
//   static void tick(TWwdosApp& app) { ... }
//   WW_DESK_FEATURE(warm_spot) {
//       f.commands = {{"warm_spot", "Where the warm spot is ...", false}};
//       f.exec = exec;  f.tick = tick;
//       f.menu = {{"~W~arm spot", "warm_spot action=show"}};
//   }
//
// Add the file to app/sources.cmake (both builds read it). Rules:
// - exec sets *handled = true for a command it owns and returns the answer ("ok", "err ...", or JSON);
//   an "ok" answer after a window was registered becomes {"ok":true,"id":...} like every other command.
// - A command name must be new: built-in commands and earlier features win, and a clash is refused at start
//   (stderr) rather than silently shadowed.
// - A menu item the person chooses runs as theirs, and an "err" answer from a feature's command is shown in a
//   box. An item a resident chooses with resident_menu goes to the socket's dispatcher in process.
// - Window types join create_window, the capabilities manifest and the taught grammar; each window class
//   still needs a describer (app/describe.h).
// - says writes the act log's line for a call, for arguments the log should not hold or reads it need not
//   mention; without it the log shows the command and its first arguments.
// - A window that embeds a paint canvas derives from ww::CanvasHost, and the paint_* commands reach it by id.
// - tick runs once per TWwdosApp::idle(); afterEvent sees every event after the base getEvent and the
//   residents' hooks, and may read it but should not clear it unless the event is its own.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "command_registry.h"
#include "window_type_registry.h"

class TWwdosApp;
class TPaintCanvasView;
struct TEvent;

namespace ww {

struct DeskMenuItem {
    const char* label;   // Turbo Vision label, "~N~ame"
    const char* line;    // a command line: "name key=value ..."
};

struct DeskFeature {
    const char* name = "";
    std::vector<CommandCapability> commands;
    std::string (*exec)(TWwdosApp&, const std::string& name,
                        const std::map<std::string, std::string>& kv, bool* handled) = nullptr;
    // How a call reads in the act log. "" is a call that only reads: it is not logged, and WITNESS and FOLLOW
    // do not hold it back. The answers of a feature that sets this stay out of the stderr log too.
    std::string (*says)(const std::string& name, const std::map<std::string, std::string>& kv) = nullptr;
    std::vector<WindowTypeSpec> windowTypes;
    std::vector<DeskMenuItem> menu;
    void (*start)(TWwdosApp&) = nullptr;                 // once, after the desktop and the socket exist
    void (*tick)(TWwdosApp&) = nullptr;                  // every idle()
    void (*afterEvent)(TWwdosApp&, TEvent&) = nullptr;   // every event
    void (*stop)(TWwdosApp&) = nullptr;                  // once, as the app closes cleanly
    // A layer over the finished screen (docs/desk-weather.md). show writes its cells into the screen buffer just
    // before a flush; lift puts back the true ones just after it, and before idle work, so the socket and the
    // residents read the desk without the layer. Both may be called twice running.
    void (*screenShow)() = nullptr;
    void (*screenLift)() = nullptr;
};

// A window that is not a paint window but holds a paint canvas.
class CanvasHost {
public:
    virtual ~CanvasHost() = default;
    virtual TPaintCanvasView* paintCanvas() const = 0;
};

// The features in registration order. A feature registers before main() through WW_DESK_FEATURE.
std::vector<DeskFeature>& deskFeatures();
bool addDeskFeature(const char* name, void (*fill)(DeskFeature&));

// Called by the app and the registries.
void featuresStart(TWwdosApp& app);
void featuresTick(TWwdosApp& app);
void featuresAfterEvent(TWwdosApp& app, TEvent& event);
void featuresStop(TWwdosApp& app);
void featuresScreenShow();
void featuresScreenLift();   // in reverse order, so stacked layers come off as they went on
std::string featuresExec(TWwdosApp& app, const std::string& name,
                         const std::map<std::string, std::string>& kv, bool* handled);
// True when a feature writes this command's act line itself (DeskFeature::says); line receives it.
bool featuresSay(const std::string& name, const std::map<std::string, std::string>& kv, std::string& line);
// Runs a feature's command line as the author of the event in hand; logged as their act. For keys and menus.
std::string featureRunAs(TWwdosApp& app, const std::string& line);
void featuresAppendCommands(std::vector<CommandCapability>& out);
void featuresAppendWindowTypes(std::vector<WindowTypeSpec>& out);
// Menu: every feature's items in order; command id = kFeatureMenuBase + index.
const unsigned short kFeatureMenuBase = 9800;   // 9800-9839 are the features' menu commands (9990-9994 are the terminal's)
const std::vector<DeskMenuItem>& featureMenuItems();

// What a feature needs from the app (defined in wwdos_app.cpp).
std::string deskInsert(TWwdosApp& app, TWindow* w);             // onto the desktop; returns its id (w1, w2 ...)
TWindow* deskFind(TWwdosApp& app, const std::string& id);       // nullptr when there is none
std::string deskIdOf(TWwdosApp& app, TWindow* w);               // "" for a window the app does not know
std::string deskRun(TWwdosApp& app, const std::string& line);   // a socket line in process: "cmd:name key=value"

}  // namespace ww

#define WW_DESK_FEATURE(ident)                                                        \
    static void ww_feature_fill_##ident(ww::DeskFeature& f);                          \
    static const bool ww_feature_reg_##ident =                                        \
        ww::addDeskFeature(#ident, ww_feature_fill_##ident);                          \
    static void ww_feature_fill_##ident(ww::DeskFeature& f)
