// What the residents, the machine's sound and the desk's status ask of the application: each of those parts
// takes a struct of functions once, at start, so none of them needs to know the class.

#define Uses_TView
#include "wwdos_app.h"

#include "command_registry.h"
#include "core/file_text.h"
#include "describe.h"
#include "desk_mosh.h"
#include "desk_sprites.h"
#include "desk_status.h"
#include "frame_file_player_view.h"
#include "llm/base/auth_config.h"
#include "paint/paint_window.h"
#include "resident_hands.h"
#include "resident_life.h"
#include "resident_listen.h"
#include "resident_senses.h"
#include "rex_sense.h"
#include "sound/sound_host.h"
#include "sound/stream.h"
#include "text_editor_view.h"
#include "tr808_view.h"
#include "tvterm_view.h"
#include "wibwob_view.h"
#include "window_type_registry.h"
#include "windows/frame_animation_window.h"

#include <sys/stat.h>
#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <fstream>

// Frame-player windows: their classes are shared byte for byte with the film engine, so their
// describer lives here (describe.h, ExternalDescriber), from the views' public getters.
static bool isFrameWindow(TWindow* w) { return dynamic_cast<TFrameAnimationWindow*>(w) != nullptr; }
static std::string frameWindowState(TWindow* w)
{
    if (auto* fp = ww::childView<FrameFilePlayerView>(w)) {
        if (!fp->ok()) return "frame player that failed to load " + fp->getFilePath() + ": " + fp->error();
        return "frame player animating " + fp->getFilePath() + ", " + std::to_string(fp->getFrameCount()) +
               " frames, one every " + std::to_string(fp->getPeriodMs()) + " ms";
    }
    if (auto* tf = ww::childView<TTextFileView>(w)) {
        if (!tf->ok()) return "text file view that failed to load " + tf->getFilePath() + ": " + tf->error();
        return "text file " + tf->getFilePath() + ", " + std::to_string(tf->getContentLines()) + " lines";
    }
    return "frame window with nothing loaded";
}

// A command and its parameters as the socket writes them.
static std::string commandLine(const std::string& name, const resident::KV& kv)
{
    std::string line = "cmd:" + name;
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

void TWwdosApp::wireResidents()
{
    sprites::findWindow = [this](const std::string& id) { return findWindowById(id); };

    resident::Hooks hooks;
    hooks.findWindow = [this](const std::string& id) { return findWindowById(id); };
    hooks.idOf = [this](TWindow* w) {
        findWindowById("");   // gives unregistered windows (dialogs) a stable id without an event
        return idOf(w);
    };
    hooks.typeOf = [](TWindow* w) { return std::string(windowTypeName(w)); };
    // look_read's text and look_glance's sentence both come from the window's describer (describe.h).
    hooks.textOf = [](TWindow* w, std::vector<std::string>& out) {
        std::string state, cls;
        bool model = false;
        return ww::describeWindow(w, state, out, model, cls) && model;
    };
    hooks.stateOf = [](TWindow* w) {
        std::string state, cls;
        std::vector<std::string> text;
        bool model = false;
        return ww::describeWindow(w, state, text, model, cls) ? state : std::string();
    };
    hooks.exec = [this](const std::string& name, const resident::KV& kv) {
        // The socket's own dispatcher, in process: every command a socket caller can send, with the
        // same authorship (actor=, source=) and the same act log.
        std::string r = ipcServer ? ipcServer->runLine(commandLine(name, kv)) : exec_registry_command(*this, name, kv);
        while (!r.empty() && (r.back() == '\n' || r.back() == '\r')) r.pop_back();
        return r;
    };
    resident::setHooks(hooks);
    ww::addExternalDescriber({"TFrameAnimationWindow", isFrameWindow, frameWindowState, nullptr});
    resident::listenStart();
    // Residents that live in the app: a reflex script chosen by whoever starts the app.
    const char* script = std::getenv("WWDOS_RESIDENTS");
    std::string err;
    if (script && *script && !resident::loadReflexes(script, err)) fprintf(stderr, "[residents] %s\n", err.c_str());
}

// A text editor the residents' life opened (LOG.TXT, a guestbook sign page): onClose gets what it
// holds when it closes (resident_life.cpp).
struct TLifeEditorWindow : public TTextEditorWindow {
    std::function<void(const std::vector<std::string>&)> onClose;
    TLifeEditorWindow(const TRect& r, const char* t) : TWindowInit(&TWindow::initFrame), TTextEditorWindow(r, t) {}
    void close() override {
        if (onClose && getEditorView()) {
            auto f = onClose;
            onClose = nullptr;
            f(getEditorView()->getLines());
        }
        TTextEditorWindow::close();
    }
};

static TWindow* openLifeEditor(TWwdosApp& app, const std::string& title, const std::vector<std::string>& lines,
                               std::function<void(const std::vector<std::string>&)> onClose)
{
    TRect r = app.deskInset(6, 3);
    r.b.x = std::min(r.b.x, r.a.x + 84);
    auto* w = new TLifeEditorWindow(r, title.c_str());
    w->setup();
    w->onClose = onClose;
    std::string text;
    for (size_t i = 0; i < lines.size(); ++i) text += (i ? "\n" : "") + lines[i];
    if (!text.empty() && w->getEditorView()) w->getEditorView()->sendText(text, "replace");
    app.openOnDesk(w);
    return w;
}

// Writes what a window holds to dir/base.<ext> for the next waking; the file's name, "" when there is nothing to keep.
static std::string saveWindowState(TWwdosApp& app, TWindow* w, const std::string& dir, const std::string& base)
{
    const std::string at = dir + "/" + base;
    if (auto* editor = dynamic_cast<TTextEditorWindow*>(w)) {
        if (!editor->getEditorView()) return "";
        std::ofstream f(at + ".TXT", std::ios::trunc);
        for (auto& l : editor->getEditorView()->getLines()) f << l << "\n";
        return f ? base + ".TXT" : "";
    }
    if (auto* primer = dynamic_cast<TFrameAnimationWindow*>(w)) {
        // Keep a reference, so edits to the source survive a restart too.
        char path[PATH_MAX];
        if (!realpath(primer->getFilePath().c_str(), path)) return "";
        std::ofstream f(at + ".PRIMER", std::ios::trunc);
        f << primer->isFrameless() << " " << !primer->getState(sfShadow) << "\n" << path;
        return f ? base + ".PRIMER" : "";
    }
    if (dynamic_cast<TPaintWindow*>(w)) {
        const std::string id = app.registerWindow(w, false);
        std::ofstream txt(at + ".TXT", std::ios::trunc);   // the drawing as text, for a person
        txt << api_paint_export(app, id) << "\n";
        return api_paint_save(app, id, at + ".WWP").rfind("ok", 0) == 0 ? base + ".WWP" : "";
    }
    return "";
}

// Opens a window again as it was. err says why not, or what of it was lost.
static TWindow* restoreWindow(TWwdosApp& app, const std::string& type, const TRect& at, const std::string& title,
                              const std::string& stateFile, std::string& err)
{
    const WindowTypeSpec* spec = find_window_type_by_name(type);
    if (!spec || !spec->spawnable()) { err = "no way to open a " + type; return nullptr; }
    std::map<std::string, std::string> kv{{"x", std::to_string(at.a.x)}, {"y", std::to_string(at.a.y)},
                                          {"w", std::to_string(at.b.x - at.a.x)}, {"h", std::to_string(at.b.y - at.a.y)}};
    if (!title.empty()) kv["title"] = title;
    if (type == "frame_player") {
        std::ifstream f(stateFile);
        bool frameless, shadowless;
        std::string path;
        struct stat st;
        if (!(f >> frameless >> shadowless) || f.get() != '\n' || !std::getline(f, path, '\0') ||
            stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode) || !std::ifstream(path)) {
            err = "its primer file was not found or could not be read";
            return nullptr;
        }
        kv["path"] = path;
        kv["frameless"] = frameless ? "1" : "0";
        kv["shadowless"] = shadowless ? "1" : "0";
    }
    app.lastRegisteredWindowId_.clear();
    if (const char* e = spec->open(app, kv)) { err = e; return nullptr; }
    const std::string id = app.lastRegisteredWindowId_;
    TWindow* win = id.empty() ? nullptr : app.findWindowById(id);
    if (!win) { err = "it opened no window"; return nullptr; }
    TRect bounds = at;
    win->locate(bounds);
    const char* shown = win->getTitle(0);
    if (!title.empty() && title != (shown ? shown : "")) api_window_title(app, id, title);
    if (stateFile.empty()) return win;
    if (auto* editor = dynamic_cast<TTextEditorWindow*>(win)) {
        std::string text;
        if (!readFileText(stateFile, text)) err = "its text was not found";
        while (!text.empty() && text.back() == '\n') text.pop_back();
        if (!text.empty() && editor->getEditorView()) editor->getEditorView()->sendText(text, "replace");
    } else if (dynamic_cast<TPaintWindow*>(win)) {
        const std::string r = api_paint_load(app, id, stateFile);
        if (r.rfind("ok", 0) != 0) err = r;
    }
    return win;
}

void TWwdosApp::wireLife()
{
    life::Hooks hooks;
    hooks.insertWindow = [this](TWindow* w) { openOnDesk(w); };
    hooks.modelPresent = [] { return AuthConfig::instance().mode() != AuthMode::NoAuth; };
    hooks.modelCli = [] {
        const AuthConfig& auth = AuthConfig::instance();
        return auth.isClaudeCode() ? auth.claudePath() : std::string();
    };
    hooks.openEditor = [this](const std::string& title, const std::vector<std::string>& lines,
                              std::function<void(const std::vector<std::string>&)> onClose) {
        return openLifeEditor(*this, title, lines, onClose);
    };
    hooks.saveState = [this](TWindow* w, const std::string& dir, const std::string& base) { return saveWindowState(*this, w, dir, base); };
    hooks.restoreWindow = [this](const std::string& type, int x, int y, int w, int h, const std::string& title,
                                 const std::string& stateFile, std::string& err) {
        return restoreWindow(*this, type, TRect(x, y, x + w, y + h), title, stateFile, err);
    };
    hooks.mute = [](bool on) { sound::mixer().setMuted(on); };
    hooks.setSafe = [](bool on) { AuthConfig::instance().setSafe(on); };
    hooks.registry = [this](const std::string& name, const life::KV& kv) { return exec_registry_command(*this, name, kv); };
    hooks.takeEditor = [](TWindow* w, std::vector<std::string>& lines) {
        auto* editor = dynamic_cast<TLifeEditorWindow*>(w);
        if (!editor || !editor->getEditorView()) return false;
        lines = editor->getEditorView()->getLines();
        editor->onClose = nullptr;
        return true;
    };
    life::setHooks(hooks);
}

// The desk's own OSC 7501 status (docs/program-status.md): what is running, read each tick.
void TWwdosApp::wireDeskStatus()
{
    deskstatus::setPublish([this](const char* type, const std::string& json) {
        if (ipcServer) ipcServer->publish_event(type, json);
    });
    // Scramble remarks on what happens in the person's other Rex tabs (rex_sense.cpp).
    rexsense::setSay([this](const std::string& line) { scrambleSays(line); });
    deskstatus::setProbe([this](deskstatus::Live& live) {
        auto working = [&live](const std::string& id, const char* app, const char* msg) {
            pstatus::Record r;
            r.id = id; r.state = "working"; r.app = app; r.msg = msg;
            live.jobs.push_back(r);
        };
        live.asleep = life::asleep();
        if (scrambleEngine.isBusy()) working("scramble", "scramble", "Scramble is thinking");
        for (TWindow* w : ww::deskWindows()) {
            const std::string id = idOf(w);
            if (id.empty()) continue;
            if (auto* chat = dynamic_cast<TWibWobWindow*>(w)) {
                if (chat->isReplying()) working(id, "wibwob", "Wib&Wob are replying");
            } else if (auto* term = dynamic_cast<TWibWobTerminalWindow*>(w)) {
                // Nested status: a program in a desk terminal reports to the desk, the desk to Rex.
                pstatus::Record head;
                std::string app;
                if (!term->statusHeadline(head, app) || head.state == "idle") continue;
                head.id = id;
                head.app = app;
                const char* t = term->getTitle(0);
                if (t && *t) head.title = std::string(t).substr(0, 60);
                live.jobs.push_back(head);
            }
        }
    });
}

void TWwdosApp::wireSound()
{
    sound::Host host;
    host.insert = [this](TWindow* w) { return openOnDesk(w); };
    host.find = [this](const std::string& id) { return findWindowById(id); };
    host.idOf = [this](TWindow* w) { return idOf(w); };
    host.tr808 = [this](const sound::KV& kv) { return api_tr808_action(*this, kv); };
    host.exec = [this](const std::string& n, const sound::KV& kv) { return exec_registry_command(*this, n, kv); };
    sound::setHost(host);
}

// Publishes a TR-808 event with the window's API id (tr808_step, tr808_transport).
static void tr808Event(TWindow* w, const char* type, const std::string& body)
{
    deskmosh::noteTr808(type, body);   // the drum steps move a desk mosh
    if (std::strcmp(type, "tr808_tick") == 0) return;   // silent steps are for the app alone
    auto* app = dynamic_cast<TWwdosApp*>(TProgram::application);
    if (app && app->ipcServer) app->ipcServer->publish_event(type, "{\"id\":\"" + app->idOf(w) + "\"," + body + "}");
}

// Socket path: /tmp/wwdos.sock (default) or /tmp/wibwob_N.sock (multi-instance). Without it the desk runs on.
void TWwdosApp::startIpc()
{
    std::string path = "/tmp/wwdos.sock";
    const char* instance = std::getenv("WIBWOB_INSTANCE");
    if (instance && *instance) path = std::string("/tmp/wibwob_") + instance + ".sock";
    setenv("WWDOS_SOCKET", path.c_str(), 1);   // the chat's bridge (app/llm/sdk_bridge) reaches the desktop through it
    ipcServer = new ApiIpcServer(this);
    if (ipcServer->start(path)) {
        fprintf(stderr, "[wibwob] IPC server started on %s\n", path.c_str());
    } else {
        fprintf(stderr, "[wibwob] ERROR: IPC server failed to start on %s\n", path.c_str());
        delete ipcServer;
        ipcServer = nullptr;
    }
    tr808SetEventSink(&tr808Event);
}
