// The functions that open windows, for the window type registry and the commands. A window with parameters of its
// own has one here; the rest open through api_open_window_type from their row in window_type_registry.cpp.

#include "wwdos_app.h"

#include "ascii_image_view.h"
#include "backrooms_tv_view.h"
#include "browser_view.h"
#include "feed_view.h"
#include "figlet_text_view.h"
#include "figlet_utils.h"
#include "room_chat_view.h"
#include "text_editor_view.h"
#include "tr808_view.h"
#include "transparent_text_view.h"
#include "tvterm_view.h"
#include "wibwob_view.h"
#include "window_type_registry.h"

#include <algorithm>
#include <sstream>

// The caller's bounds, or a size in the middle of the desk.
static TRect boundsOr(TWwdosApp& app, const TRect* bounds, int width, int height)
{
    return bounds ? *bounds : ww::centred(app.deskTop->getExtent(), width, height);
}

// Opens a window that takes nothing but its bounds; the registry row says what and how big (0: nine tenths of the desk).
TWindow* api_open_window_type(TWwdosApp& app, const WindowTypeSpec& spec, const TRect* bounds)
{
    const TPoint desk = app.deskTop->size;
    TWindow* w = spec.create(boundsOr(app, bounds, spec.width ? spec.width : desk.x * 9 / 10,
                                      spec.width ? spec.height : desk.y * 9 / 10));
    app.openOnDesk(w);
    return w;
}

void api_spawn_test(TWwdosApp& app, const TRect* bounds) { app.newTestWindow(bounds); }

void api_spawn_gradient(TWwdosApp& app, const std::string& kind, const TRect* bounds)
{
    app.newGradientWindow(TGradientWindow::kindOf(kind), bounds);
}

void api_spawn_browser(TWwdosApp& app, const TRect* bounds) { app.newBrowserWindow(bounds); }

bool api_open_ascii_image(TWwdosApp& app, const std::string& path, const std::string& title, const TRect* bounds)
{
    try {
        app.openOnDesk(createAsciiImageWindow(bounds ? *bounds : app.nextCascade(68, 24), path, title));
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

void api_open_animation_path(TWwdosApp& app, const std::string& path, const TRect* bounds,
                             bool frameless, bool shadowless, const std::string& title)
{
    if (bounds) app.openAnimationFilePath(path, *bounds, frameless, shadowless, title);
    else if (frameless || shadowless) app.openAnimationFilePath(path, app.calculateWindowBounds(path), frameless, shadowless, title);
    else app.openAnimationFilePath(path);
}

void api_open_text_view_path(TWwdosApp& app, const std::string& path, const TRect* bounds)
{
    if (path.empty()) return;
    TRect r = app.nextCascade(80, 24);
    if (bounds && bounds->b.x > bounds->a.x && bounds->b.y > bounds->a.y) r = *bounds;
    app.openOnDesk(new TTransparentTextWindow(r, fileNameOf(path) + " (Transparent)", path));
}

void api_spawn_text_editor(TWwdosApp& app, const TRect* bounds, const std::string& title)
{
    TRect r = app.deskTop->getBounds();
    r.grow(-5, -3);
    if (bounds) r = *bounds;
    app.openOnDesk(createTextEditorWindow(r, title.empty() ? "Text Editor" : title.c_str()));
}

void api_spawn_room_chat(TWwdosApp& app, const TRect* bounds)
{
    app.openOnDesk(createRoomChatWindow(boundsOr(app, bounds, 100, 28)));
}

void api_spawn_feed(TWwdosApp& app, const TRect* bounds, const std::string& by)
{
    app.openOnDesk(createFeedWindow(boundsOr(app, bounds, 100, 18), by));
}

void api_spawn_wibwob(TWwdosApp& app, const TRect* bounds)
{
    const std::string title = "Wib&Wob Chat " + std::to_string(++app.windowNumber);
    TWindow* w = createWibWobWindow(bounds ? *bounds : TRect(2, 1, 82, 28), title);
    if (!w) return;
    app.openOnDesk(w);
    w->select();
}

// Without a channel, a dialog asks for one.
void api_spawn_backrooms_tv(TWwdosApp& app, const TRect* bounds, const BackroomsChannel* ch)
{
    BackroomsChannel channel;
    if (ch) channel = *ch;
    else if (!showBackroomsTvDialog(channel)) return;
    app.openOnDesk(createBackroomsTvWindow(boundsOr(app, bounds, 100, 35), channel));
}
void api_spawn_backrooms_tv(TWwdosApp& app, const TRect* bounds) { api_spawn_backrooms_tv(app, bounds, nullptr); }

void api_spawn_tr808(TWwdosApp& app, const TRect* bounds, const std::map<std::string, std::string>& kv)
{
    TWindow* w = createTR808Window(boundsOr(app, bounds, 118, 28), kv);
    app.openOnDesk(w);
    auto play = kv.find("play");
    if (play != kv.end() && (play->second == "1" || play->second == "true"))
        if (auto* tw = dynamic_cast<TTR808Window*>(w)) tw->view()->play();
}

void api_spawn_terminal(TWwdosApp& app, const TRect* bounds)
{
    app.openOnDesk(createTerminalWindow(boundsOr(app, bounds, 80, 24)));
}

// open_terminal with exec/title/hold: the window runs `exec` instead of a shell (no
// prompt, no echo) and keeps `title`. Returns {"ok":true,"id":"wN"}.
std::string api_spawn_terminal_exec(TWwdosApp& app, const TRect* bounds, const std::string& exec,
                                    const std::string& title, bool hold)
{
    const TRect r = boundsOr(app, bounds, 80, 24);
    TWindow* w = exec.empty() ? createTerminalWindow(r) : createTerminalWindowExec(r, exec, hold);
    if (!w) return "err terminal failed (tools/term_exec.sh not found from the app's cwd, or pty error)";
    if (!title.empty())
        if (auto* tw = dynamic_cast<TWibWobTerminalWindow*>(w)) tw->setFixedTitle(title);
    return "{\"ok\":true,\"id\":\"" + app.openOnDesk(w) + "\"}";
}

// The size of a window that holds the text on one row of letters, with room so that figlet does not wrap it.
static TPoint figletWindowSize(const TRect& desk, const std::string& text, const std::string& font)
{
    std::istringstream drawn(figlet::render(text, font, 0));
    int width = 0, lines = 0;
    for (std::string line; std::getline(drawn, line); ++lines) width = std::max(width, (int) line.size());
    const int letter = figlet::fontHeight(font);
    if (letter > 0) lines = std::min(lines, letter);   // more lines than a letter has: figlet wrapped
    TPoint size;
    size.x = std::min(width + 6, desk.b.x - 2);
    size.y = std::min(lines + 3, desk.b.y - 2);
    return size;
}

static void openFiglet(TWwdosApp& app, const TRect& r, const std::string& text, const std::string& font,
                       bool frameless, bool shadowless)
{
    app.openOnDesk(new TFigletTextWindow(r, text, font, frameless, shadowless));
}

void api_spawn_figlet_text(TWwdosApp& app, const TRect* bounds, const std::string& text, const std::string& font,
                           bool frameless, bool shadowless)
{
    if (bounds) { openFiglet(app, *bounds, text, font, frameless, shadowless); return; }
    const TRect desk = app.deskTop->getExtent();
    const TPoint size = figletWindowSize(desk, text, font);
    const int x = (desk.b.x - size.x) / 2, y = (desk.b.y - size.y) / 2;
    openFiglet(app, TRect(x, y, x + size.x, y + size.y), text, font, frameless, shadowless);
}

void api_spawn_figlet_text_at(TWwdosApp& app, const std::string& text, const std::string& font, int x, int y,
                              bool frameless, bool shadowless)
{
    const TPoint size = figletWindowSize(app.deskTop->getExtent(), text, font);
    openFiglet(app, TRect(x, y, x + size.x, y + size.y), text, font, frameless, shadowless);
}
