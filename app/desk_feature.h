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
// A menu letter that an earlier feature has goes to that feature, and yours gets the next free one of its label.
// Add the file to app/sources.cmake (both builds read it). What a feature can count on:
// - Commands. exec sets *handled = true for a command it owns and returns the answer ("ok", "err ...", or JSON);
//   an "ok" after a window was registered becomes {"ok":true,"id":...} like every other command. Built-in
//   commands and earlier features keep their names: a later clash is dropped at start with a line on stderr.
// - Menu. Items go to Tools > Desk things in registration order; give each its own letter. An item runs its
//   command line as whoever chose it, the person or a resident (resident_menu), and shows the person an "err" in a
//   box. A key of the feature's own does the same through featureRunAs.
// - Window types join create_window, the capabilities manifest and the taught grammar. Each window class needs a
//   describer (app/describe.h); one that embeds a paint canvas derives from ww::CanvasHost, and the paint_*
//   commands reach it by id.
// - The act log shows a command and its first arguments, unless says writes the line itself.
// - Time. start, then tick in every idle() and afterEvent for every event the person or the app made (not a
//   resident's), after the base getEvent and the residents' hooks; it may read the event but should not clear it
//   unless the event is its own. stop comes before the residents' self is written.
// - Screen. screenShow and screenLift put a layer over the finished screen while it flushes, and nothing else sees it.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "command_registry.h"
#include "resident_senses.h"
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
    // An event of the feature's own, taken in place of one from the terminal: true when it filled event.
    bool (*giveEvent)(TEvent&) = nullptr;
    // The arguments of open_<type> that bring this window back as it is; nothing for a window that is not the feature's.
    // Workspaces and tapes save them.
    std::map<std::string, std::string> (*keep)(TWindow*) = nullptr;
    // What a saved desk keeps besides its windows: a text, and that text again once the windows are open. ids gives the
    // id a window has now for the one it was saved with. A desk without the text opens with "".
    std::string (*keepDesk)() = nullptr;
    void (*openDesk)(TWwdosApp&, const std::string& kept, const std::map<std::string, std::string>& ids) = nullptr;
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
bool featuresGiveEvent(TEvent& event);
std::map<std::string, std::string> featuresKeep(TWindow* w);
std::map<std::string, std::string> featuresKeepDesk();   // by feature name; only those with something to keep
void featuresOpenDesk(TWwdosApp& app, const std::map<std::string, std::string>& kept, const std::map<std::string, std::string>& ids);
void featuresScreenShow();
void featuresScreenLift();   // in reverse order, so stacked layers come off as they went on
// Asked after the built-in table and before the open_<type> and mosh_ families (command_registry.cpp).
std::string featuresExec(TWwdosApp& app, const std::string& name,
                         const std::map<std::string, std::string>& kv, bool* handled);
// True when a feature writes this command's act line itself (DeskFeature::says); line receives it.
bool featuresSay(const std::string& name, const std::map<std::string, std::string>& kv, std::string& line);
// A command line, "name key=value ..." with its values percent-encoded, taken apart and put together.
std::map<std::string, std::string> commandWords(const std::string& line, std::string& name);
std::string commandLine(const std::string& name, const std::map<std::string, std::string>& kv);
// Runs a command line as who, logged as their act. For keys and menus.
std::string featureRunAs(TWwdosApp& app, const std::string& line, const resident::Who& who);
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
std::string deskRun(TWwdosApp& app, const std::string& name, const std::map<std::string, std::string>& kv);
std::string deskRunAs(TWwdosApp& app, const std::string& name, const std::map<std::string, std::string>& kv, const resident::Who& who);

}  // namespace ww

#define WW_DESK_FEATURE(ident)                                                        \
    static void ww_feature_fill_##ident(ww::DeskFeature& f);                          \
    static const bool ww_feature_reg_##ident =                                        \
        ww::addDeskFeature(#ident, ww_feature_fill_##ident);                          \
    static void ww_feature_fill_##ident(ww::DeskFeature& f)
