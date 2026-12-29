#include "desk_clock.h"
#include "script_view.h"
#include "llm/base/command_pipe.h"

#include <fstream>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

using art::ink;

namespace {

std::string upper(std::string s) {
    for (auto& c : s) c = (char)toupper((unsigned char)c);
    return s;
}

// tools/ in WIBWOB_REPO_ROOT, else beside the build (build/app/wwdos), else in the folder we run from.
std::string toolPath(const std::string& script) {
    if (const char* root = std::getenv("WIBWOB_REPO_ROOT")) return std::string(root) + "/tools/" + script;
    char exe[4096] = {0};
#if defined(__APPLE__)
    uint32_t size = sizeof(exe);
    if (_NSGetExecutablePath(exe, &size) != 0) exe[0] = 0;
#elif !defined(__EMSCRIPTEN__)
    if (readlink("/proc/self/exe", exe, sizeof(exe) - 1) < 0) exe[0] = 0;
#endif
    std::string dir = exe;
    for (int up = 0; up < 3 && dir.rfind('/') != std::string::npos; ++up) dir.resize(dir.rfind('/'));
    const std::string beside = dir + "/tools/" + script;
    return exe[0] && access(beside.c_str(), F_OK) == 0 ? beside : "tools/" + script;
}

} // namespace

TScriptView::TScriptView(const TRect& bounds, TScrollBar* bar, const char* name, const char* script)
    : TScroller(bounds, nullptr, bar), name(name), script(script) {
    growMode = gfGrowHiX | gfGrowHiY;
    eventMask |= evBroadcast | evKeyboard | evMouse;
    srand(ww::clockSeeded() ? ww::dice() : (unsigned)std::time(nullptr));
    seed = rand() % 100000;
}

TScriptView::~TScriptView() {
    stopTimer();
    stopScript();
}

const char* TScriptView::cannotRun() {
#ifdef __EMSCRIPTEN__
    return "err a web page has no python3 to draw this with: open_mycelium, open_life and open_orbit draw by themselves here";
#else
    return nullptr;
#endif
}

// ── The script ──────────────────────────────────────────────────────────────

void TScriptView::launch() {
    lines.clear();
    nextFrame.clear();
    partial.clear();
    inbox.clear();
    due = ww::Clock::now();
    statusLine.clear();
    autoScroll = true;
    scrollTo(0, 0);
    setLimit(0, 0);

    stopScript();
    if (const char* why = cannotRun()) {
        lines = {std::string("tools/") + script + " draws this, with python3.", why + 4};
        return drawView();
    }
    const std::string cmd = "WWDOS_PACE=1 python3 " + shell_quote(toolPath(script)) + " --width " + std::to_string(std::max(5, size.x - 2)) +
                            " --height " + std::to_string(std::max(5, size.y - spareRows())) + " --seed " + std::to_string(seed) +
                            arguments() + " 2>/tmp/" + name + "_bridge_err.log";
    fprintf(stderr, "[%s] cmd: %s\n", name, cmd.c_str());
    int fds[2];
    if (pipe(fds) == 0) {
        pid = fork();
        if (pid == 0) {
            setpgid(0, 0);                           // its own group, so a signal reaches the shell and the script
            dup2(fds[1], STDOUT_FILENO);
            close(fds[0]);
            close(fds[1]);
            execl("/bin/sh", "sh", "-c", cmd.c_str(), nullptr);
            _exit(127);
        }
        if (pid > 0) {
            setpgid(pid, pid);                       // here too: the child may not have got that far
            pipeFd = fds[0];
            fcntl(pipeFd, F_SETFL, fcntl(pipeFd, F_GETFL) | O_NONBLOCK);
        } else close(fds[0]);
        close(fds[1]);
    }
    startTimer();
    drawView();
}

void TScriptView::stopScript() {
    if (pid > 0) {
        int status;
        kill(-pid, SIGTERM);
        usleep(50000);
        if (waitpid(pid, &status, WNOHANG) == 0) {
            kill(-pid, SIGKILL);
            waitpid(pid, &status, 0);
        }
    }
    pid = -1;
    paused = false;
    if (pipeFd >= 0) close(pipeFd);
    pipeFd = -1;
}

void TScriptView::setPaused(bool on) {
    if (!running() || paused == on) return;
    kill(-pid, on ? SIGSTOP : SIGCONT);
    paused = on;
}

// Finished and nothing drawn: the last line of what the script complained of, so the window is not simply empty.
std::vector<std::string> TScriptView::whyNothing() const {
    std::ifstream log(std::string("/tmp/") + name + "_bridge_err.log");
    std::string line, last;
    while (std::getline(log, line)) if (!line.empty()) last = line;
    return {std::string("tools/") + script + " drew nothing.", last};
}

void TScriptView::poll() {
    if (!running() || paused) return;
    const bool byHand = ww::clockStepping() || ww::clockRate() == 0;      // no real time passes for the desk, so it waits for the script
    bool news = false;
    while (running() && ww::Clock::now() >= due) {
        const size_t wait = inbox.find('\x1D'), end = wait == std::string::npos ? wait : inbox.find('\n', wait);
        if (end != std::string::npos) {
            take(inbox.substr(0, wait));
            due += std::chrono::milliseconds(std::atoi(inbox.c_str() + wait + 1));
            due = std::max(due, ww::Clock::now() - std::chrono::seconds(1));                    // far behind, it does not catch up on it all
            inbox.erase(0, end + 1);
            news = true;
            continue;
        }
        char buf[4096];
        const ssize_t n = ::read(pipeFd, buf, sizeof buf);
        if (n > 0) { inbox.append(buf, n); continue; }
        if (n < 0) {
            pollfd ready = {pipeFd, POLLIN, 0};
            if (byHand && ::poll(&ready, 1, 5000) > 0) continue;
            break;
        }
        take(inbox);                                 // it has finished
        inbox.clear();
        stopScript();
        if (lines.empty() && nextFrame.empty()) lines = whyNothing();
        news = true;
    }
    if (!news) return;
    updateLimit();
    if (autoScroll) scrollTo(0, limit.y);
    drawView();
}

void TScriptView::take(const std::string& data) {
    std::vector<std::string>& into = framed() ? nextFrame : lines;
    for (char c : data) {
        if (c == '\x1E') {
            if (!partial.empty()) into.push_back(partial);
            if (framed()) {
                lines.swap(nextFrame);
                nextFrame.clear();
            }
        } else if (c == '\n') {
            if (partial.compare(0, 7, "STATUS:") == 0) statusLine = partial.substr(7);
            else into.push_back(partial);
        } else {
            if (c != '\r') partial += c;
            continue;
        }
        partial.clear();
    }
}

// ── Saving ──────────────────────────────────────────────────────────────────

std::string TScriptView::fileName(const char* ext) const {
    const std::string dir = std::string("exports/") + name;
    mkdir("exports", 0755);
    mkdir(dir.c_str(), 0755);
    char stamp[64];
    time_t now = ww::wallTime();
    strftime(stamp, sizeof(stamp), "%Y%m%dT%H%M%S", localtime(&now));
    std::string what = preset();
    std::replace(what.begin(), what.end(), ' ', '-');
    return dir + "/" + stamp + "_" + what + "_s" + std::to_string(seed) + ext;
}

void TScriptView::save() {
    if (lines.empty()) return;
    const std::string path = fileName(".txt");
    std::ofstream out(path);
    if (!out) return;
    out << heading() << "\n\n";
    for (const auto& line : lines) out << line << "\n";
    flash("SAVED: " + path);
    drawView();
}

// ── The screen ──────────────────────────────────────────────────────────────

void TScriptView::draw() {
    const int W = size.x, H = size.y;
    if (W <= 0 || H <= 0) return;
    if (pendingLaunch && W > 5 && H > 5) {
        pendingLaunch = false;
        launch();
    }

    static const TColorAttr paper = ink(0xCCCCCC, 0), button = ink(0xBBBBBB, 0x333333), lit = ink(0xFFFF00, 0x333333);
    static const TColorAttr bar = ink(0x888888, 0x1A1A1A), title = ink(0xFFFFFF, 0x1A1A1A), dim = ink(0x999999, 0x1A1A1A);
    static const TColorAttr news = ink(0x00FF66, 0x1A1A1A);
    TDrawBuffer b;
    for (int y = 0; y < H - 2; ++y) {
        const int i = delta.y + y - 1;
        b.moveChar(0, ' ', paper, W);
        if (y > 0 && i >= 0 && i < (int)lines.size()) b.moveStr(1, lines[i], paper);
        writeLine(0, y, W, 1, b);
    }

    b.moveChar(0, ' ', button, W);
    int x = 1;
    for (const Button& each : buttons()) {
        if (x >= W) break;
        const size_t length = each.text.find_last_not_of(' ') + 1;
        b.moveStr(x, each.text.substr(0, length), each.lit ? lit : button);
        x += (int)each.text.size();
    }
    writeLine(0, H - 2, W, 1, b);

    const std::string what = upper(preset());
    const std::string text = " " + what + "  seed:" + std::to_string(seed) + "  " + status();
    b.moveChar(0, ' ', bar, W);
    b.moveStr(0, text, dim);
    b.moveStr(1, what, title);
    const int at = W - (int)flashText.size() - 2;
    if (!flashText.empty() && ww::wallTime() - flashAt < 3 && at > (int)text.size() + 2) b.moveStr(at, flashText, news);
    writeLine(0, H - 1, W, 1, b);
}

// ── Events ──────────────────────────────────────────────────────────────────

void TScriptView::handleEvent(TEvent& ev) {
    if (ev.what == evBroadcast && ev.message.command == cmTimerExpired && ev.message.infoPtr) {
        if (ev.message.infoPtr == timer) {
            poll();
            return clearEvent(ev);
        }
        if (ev.message.infoPtr == resizeTimer) {
            killTimer(resizeTimer);
            resizeTimer = 0;
            launch();
            return clearEvent(ev);
        }
    }
    if (ev.what == evKeyDown) {
        const char ch = ev.keyDown.charScan.charCode;
        bool took = true;
        if (ch == 'r' || ch == 'R') reseed();
        else if (ch == 's' || ch == 'S') save();
        else if (ev.keyDown.keyCode == kbTab) { nextPreset(); reseed(); }
        else if (ch == ' ' && canPause()) {
            setPaused(!paused);
            flash(paused ? "PAUSED" : "RESUMED");
            drawView();
        } else took = key(ch);
        if (took) return clearEvent(ev);
    }
    // Scrolling away from the end stops following it.
    const int before = delta.y;
    TScroller::handleEvent(ev);
    if (delta.y != before) autoScroll = delta.y >= limit.y;
}

void TScriptView::stopTimer() {
    for (TTimerId* t : {&timer, &resizeTimer}) if (*t) { killTimer(*t); *t = 0; }
}

void TScriptView::setState(ushort state, Boolean enable) {
    TScroller::setState(state, enable);
    if (!(state & sfExposed)) return;
    if (enable) { startTimer(); drawView(); }
    else stopTimer();
}

// The script draws for one size: run it again, once the dragging has stopped.
void TScriptView::changeBounds(const TRect& bounds) {
    TScroller::changeBounds(bounds);
    if (!running()) return;
    if (resizeTimer) killTimer(resizeTimer);
    resizeTimer = setTimer(200, 200);
}
