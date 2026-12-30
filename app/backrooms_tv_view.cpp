#define Uses_TKeys
#define Uses_TDialog
#define Uses_TButton
#define Uses_TLabel
#define Uses_TInputLine
#define Uses_TRadioButtons
#define Uses_TSItem
#define Uses_TListBox
#define Uses_TStringCollection
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TEditor
#include "backrooms_tv_view.h"

#include "ascii_gallery_view.h"
#include "core/files.h"
#include "llm/base/command_pipe.h"
#include "ui/ui_helpers.h"
#include "ui/input_text.h"

#include <cerrno>
#include <csignal>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <map>
#include <set>
#include <sstream>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <util.h>       // forkpty
#elif !defined(__EMSCRIPTEN__)
#include <pty.h>
#endif

using art::ink;

namespace {

void debugLog(const char* format, ...) {
    FILE* f = fopen("/tmp/bktv_debug.log", "a");
    if (!f) return;
    va_list args;
    va_start(args, format);
    vfprintf(f, format, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}

// ── Primers ─────────────────────────────────────────────────────────────────

bool isDirectory(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

// The generator's checkout: named by the environment, or next to this repo.
std::string backroomsPath() {
    const char* path = std::getenv("WIBWOB_BACKROOMS_PATH");
    if (path && *path) return path;
    const char* root = std::getenv("WIBWOB_REPO_ROOT");
    const std::string repo = root ? root : "";
    const size_t slash = repo.rfind('/');
    return slash == std::string::npos ? "../wibandwob-backrooms" : repo.substr(0, slash) + "/wibandwob-backrooms";
}

std::string ownPrimer(const std::string& name) { return backroomsPath() + "/primers/" + name + ".txt"; }

// The directory that holds modules-private: named by the environment, here, or next to the generator.
std::string modulesRoot() {
    const char* root = std::getenv("WIBWOB_REPO_ROOT");
    if (root && *root) return root;
    char here[4096];
    if (isDirectory("modules-private") && getcwd(here, sizeof here)) return here;
    const std::string rooms = backroomsPath();
    const size_t slash = rooms.rfind('/');
    if (slash != std::string::npos)
        for (const std::string& name : ww::entriesOf(rooms.substr(0, slash)))
            if (isDirectory(rooms.substr(0, slash + 1) + name + "/modules-private")) return rooms.substr(0, slash + 1) + name;
    return "";
}

std::map<std::string, std::string> modulePrimers;       // the files of the primers that came from modules, by name

std::string primerFile(const std::string& name) {
    const auto it = modulePrimers.find(name);
    return it != modulePrimers.end() ? it->second : ownPrimer(name);
}

// The names of all primers, sorted. The generator's own come before a module's of the same name.
std::vector<std::string> scanPrimers() {
    std::set<std::string> names;
    modulePrimers.clear();
    auto scan = [&](const std::string& dir, bool module) {
        for (const std::string& file : ww::entriesOf(dir)) {
            if (!ww::endsWith(file, ".txt")) continue;
            const std::string name = file.substr(0, file.size() - 4);
            if (names.insert(name).second && module) modulePrimers[name] = dir + "/" + file;
        }
    };
    scan(backroomsPath() + "/primers", false);
    const std::string root = modulesRoot();
    if (!root.empty())
        for (const std::string& module : ww::entriesOf(root + "/modules-private"))
            scan(root + "/modules-private/" + module + "/primers", true);
    return {names.begin(), names.end()};
}

void linkPrimer(const std::string& name) {
    const auto it = modulePrimers.find(name);
    struct stat st;
    if (it != modulePrimers.end() && lstat(ownPrimer(name).c_str(), &st) != 0 && symlink(it->second.c_str(), ownPrimer(name).c_str()) != 0)
        debugLog("no link for primer %s: %s", name.c_str(), strerror(errno));
}

// Cuts pasted text at the lines of three dashes or more, and writes a primer _custom_<n> for each piece
// that is not blank, from n on. Returns their names.
std::vector<std::string> writeCustomPrimers(const std::string& text, int& n) {
    std::vector<std::string> pieces(1), names;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of("- ") == std::string::npos && std::count(line.begin(), line.end(), '-') >= 3) pieces.emplace_back();
        else pieces.back() += line + "\n";
    }
    if (std::all_of(pieces.begin(), pieces.end(), [](const std::string& p) { return p.empty(); })) pieces = {text};
    for (const std::string& piece : pieces) {
        if (piece.find_first_not_of(" \t\r\n") == std::string::npos) continue;
        const std::string name = "_custom_" + std::to_string(n++);
        std::ofstream out(ownPrimer(name), std::ios::binary);
        if (out << piece) names.push_back(name);
    }
    return names;
}

std::string joined(const std::vector<std::string>& names) {
    std::string all;
    for (const std::string& name : names) all += (all.empty() ? "" : ",") + name;
    return all;
}

std::string withoutEscapes(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const char next = i + 1 < s.size() ? s[i + 1] : 0;
        if (s[i] != '\x1b' || (next != '[' && next != ']')) { out += s[i]; continue; }
        // CSI ends at a letter, OSC at BEL or the next escape.
        for (i += 2; i < s.size(); ++i)
            if (next == '[' ? std::isalpha((unsigned char)s[i]) != 0 : s[i] == '\x07' || s[i] == '\x1b') break;
    }
    return out;
}

} // namespace

void syncModulePrimers() {
    scanPrimers();
    for (const auto& primer : modulePrimers) linkPrimer(primer.first);
}

// ── The generator ───────────────────────────────────────────────────────────

bool BackroomsBridge::start(const BackroomsChannel& channel) {
    stop();

    std::istringstream names(channel.primers);
    for (std::string name; std::getline(names, name, ',');) {
        const size_t a = name.find_first_not_of(' ');
        if (a != std::string::npos) linkPrimer(name.substr(a, name.find_last_not_of(' ') - a + 1));
    }
    int n = 0;
    std::vector<std::string> primers;
    if (!channel.customText.empty()) primers = writeCustomPrimers(channel.customText, n);
    if (!channel.primers.empty()) primers.push_back(channel.primers);

    const std::string command = "export PATH=\"$HOME/.local/bin:$PATH\" && cd " + shell_quote(backroomsPath()) +
        " && TERM=dumb NO_COLOR=1 WIBWOB_AUTH_METHOD=claude-cli npx tsx src/ui/cli-v3.ts " + shell_quote(channel.theme) +
        " --turns " + std::to_string(channel.turns) + (primers.empty() ? "" : " --primers " + shell_quote(joined(primers))) +
        " --model " + shell_quote(channel.model) + " --raw 2>/dev/null";     // --raw is the text alone
    debugLog("CMD: %s", command.c_str());

#ifdef __EMSCRIPTEN__
    return false;       // no processes in the browser
#else
    // A terminal of its own: Node writes to a terminal without buffering, and cannot change the mode
    // of the desktop's, which a shared one (script(1)) did.
    struct winsize size = {25, 80, 0, 0};
    pid = forkpty(&fd, nullptr, nullptr, &size);
    if (pid < 0) return false;
    if (pid == 0) {
        const int null = open("/dev/null", O_RDONLY);
        if (null >= 0) { dup2(null, STDIN_FILENO); close(null); }
        execl("/bin/sh", "sh", "-c", command.c_str(), nullptr);
        _exit(127);
    }
    debugLog("FORK: child pid=%d (forkpty master=%d)", pid, fd);
    const int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    return true;
#endif
}

void BackroomsBridge::stop() {
    int status = 0;
    if (pid > 0 && waitpid(pid, &status, WNOHANG) == 0) {
        kill(-pid, SIGTERM);            // the group: sh, npx and node
        usleep(100000);
        if (waitpid(pid, &status, WNOHANG) == 0) {
            kill(-pid, SIGKILL);
            waitpid(pid, &status, 0);
        }
    }
    pid = -1;
    if (fd >= 0) close(fd);
    fd = -1;
}

int BackroomsBridge::readAvailable(std::string& out) {
    if (fd < 0) return -1;
    int total = 0;
    char buf[4096];
    for (;;) {
        const ssize_t n = read(fd, buf, sizeof buf);
        if (n > 0) {
            out.append(buf, n);
            total += (int)n;
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (total) debugLog("readAvailable: got %d bytes", total);
            return total;
        } else {                        // a terminal ends with an error, EIO
            debugLog("readAvailable: end (%s), total=%d", n ? strerror(errno) : "EOF", total);
            return total ? total : -1;
        }
    }
}

// ── The screen ──────────────────────────────────────────────────────────────

namespace { const int kPad = 3, kBars = 2, kMaxLines = 500; }

TBackroomsTvView::TBackroomsTvView(const TRect& bounds, TScrollBar* bar) : TScroller(bounds, nullptr, bar) {
    growMode = gfGrowHiX | gfGrowHiY;
    eventMask |= evBroadcast | evKeyboard;
}

TBackroomsTvView::~TBackroomsTvView() {
    timer(false);
    closeLog();
}

void TBackroomsTvView::timer(bool on) {
    if (on && !timerId) timerId = setTimer(50, 50);
    else if (!on && timerId) { killTimer(timerId); timerId = 0; }
}

void TBackroomsTvView::closeLog() {
    if (log >= 0) close(log);
    log = -1;
}

void TBackroomsTvView::openLog() {
    closeLog();
    mkdir("logs", 0755);
    mkdir("logs/backrooms-tv", 0755);
    char when[32];
    const time_t now = time(nullptr);
    strftime(when, sizeof when, "%Y%m%dT%H%M%S", localtime(&now));
    std::string name;
    for (char c : channel.theme) {
        if (std::isalnum((unsigned char)c) || c == '-' || c == '_') name += c;
        else if (c == ' ') name += '-';
    }
    logPath = std::string("logs/backrooms-tv/") + when + "_" + name.substr(0, 30) + ".txt";
    log = open(logPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
}

// limit is the last top line. TScroller::setLimit would give the scroll bar limit - size, which is
// below 0 while there is little text, and the bar would then stay at 0.
void TBackroomsTvView::setRange(bool toEnd) {
    const int height = size.y - kPad * 2 - kBars;
    limit.x = 0;
    limit.y = std::max(0, (int)lines.size() - height);
    if (vScrollBar) vScrollBar->setParams(vScrollBar->value, 0, limit.y, std::max(1, height - 1), 3);
    if (toEnd) scrollTo(0, limit.y);
}

void TBackroomsTvView::play(const BackroomsChannel& next) {
    channel = next;
    lines.clear();
    partial.clear();
    follow = true;
    paused = false;
    openLog();
    bridge.start(channel);
    timer(true);
    delta.x = delta.y = 0;
    limit.x = limit.y = 0;
    if (vScrollBar) vScrollBar->setParams(0, 0, 0, 1, 3);
    drawView();
}

void TBackroomsTvView::poll() {
    if (!bridge.isRunning()) return;
    std::string text;
    const int n = bridge.readAvailable(text);
    if (n == 0) return;
    if (n > 0) {
        if (log >= 0 && ::write(log, text.data(), text.size()) < 0) closeLog();
        append(text);
        setRange(follow);
    } else {
        bridge.stop();
        lines.push_back("--- end of transmission ---");
    }
    drawView();
}

void TBackroomsTvView::append(const std::string& text) {
    for (char c : text) {
        if (c == '\r') continue;
        if (c != '\n') { partial += c; continue; }
        partial = withoutEscapes(partial);
        // Code fences, bold lines and dotenv's greeting are in the log alone.
        const size_t start = std::min(partial.find_first_not_of(" \t"), partial.size());
        bool shown = true;
        for (const char* noise : {"```", "[dotenv@", "**"}) shown = shown && partial.compare(start, strlen(noise), noise) != 0;
        if (shown) lines.push_back(partial);
        partial.clear();
        while ((int)lines.size() > kMaxLines) lines.pop_front();
    }
}

void TBackroomsTvView::draw() {
    const int w = size.x, h = size.y, bars = h - kBars;
    TDrawBuffer b;
    for (int y = 0; y < bars; ++y) {
        const int line = delta.y + y - kPad;
        b.moveChar(0, ' ', ink(0, 0), w);
        if (y >= kPad && y < bars - kPad && line >= 0 && line < (int)lines.size()) b.moveStr(kPad, lines[line], ink(0xFFFFFF, 0));
        writeLine(0, y, w, 1, b);
    }
    if (bars < 0) return;

    const uint32_t bar = 0x1A1A1A;
    const TColorAttr dim = ink(0x666666, bar);
    b.moveChar(0, ' ', ink(0x888888, bar), w);
    int x = 1;
    auto add = [&](const std::string& s, TColorAttr colour) { x += b.moveStr(x, s, colour); };
    if (!bridge.isRunning()) add(" IDLE ", dim);
    else if (paused) add(" PAUSED ", ink(0xFFCC00, bar));
    else add(" LIVE ", ink(0x00FF66, bar));
    add("  " + channel.theme, ink(0xFFFFFF, bar));
    add("  " + std::to_string(channel.turns) + " turns", dim);
    if (!channel.primers.empty()) {
        std::string primers = "  primers: " + channel.primers;
        const int room = w - x - 2;
        if ((int)primers.size() > room && room > 5) primers = primers.substr(0, room - 3) + "...";
        add(primers, dim);
    }
    writeLine(0, bars, w, 1, b);

    b.moveChar(0, ' ', ink(0x888888, bar), w);
    if (!logPath.empty()) b.moveStr(1, " \xF0 " + logPath, dim);        // F0 is ≡ in code page 437
    const std::string hint = " Esc:close  Spc:pause  N:next  R:new ";
    if (w > (int)hint.size()) b.moveStr(w - (int)hint.size(), hint, dim);
    writeLine(0, bars + 1, w, 1, b);
}

void TBackroomsTvView::handleEvent(TEvent& ev) {
    if (ev.what == evBroadcast && ev.message.command == cmTimerExpired && timerId && ev.message.infoPtr == timerId) {
        poll();
        clearEvent(ev);
        return;
    }
    if (ev.what == evKeyDown) {
        const char key = ev.keyDown.charScan.charCode;
        BackroomsChannel next = channel;
        if (key == ' ') {
            paused = !paused;
            if (!paused) { follow = true; setRange(true); }
            drawView();
        } else if (key == 'n' || key == 'N') {
            play(next);
        } else if (key == 'r' || key == 'R') {
            bridge.stop();
            if (showBackroomsTvDialog(next)) play(next);
        }
        if (key && std::strchr(" nNrR", key)) { clearEvent(ev); return; }
    }
    const int before = delta.y;
    TScroller::handleEvent(ev);
    if (delta.y != before) follow = delta.y >= limit.y;
}

void TBackroomsTvView::setState(ushort state, Boolean enable) {
    TScroller::setState(state, enable);
    if (!(state & sfExposed)) return;
    timer(enable);
    if (enable) drawView();
}

void TBackroomsTvView::changeBounds(const TRect& bounds) {
    TScroller::changeBounds(bounds);
    setRange(false);
    drawView();
}

std::string TBackroomsTvView::describeState() const {
    return std::string("backrooms TV, ") + (paused ? "paused" : "playing") + ", " + std::to_string(lines.size()) +
           " lines received, auto-scroll " + ww::onOff(follow);
}
bool TBackroomsTvView::describeText(std::vector<std::string>& out) const {
    out.assign(lines.begin(), lines.end());
    return true;
}

namespace {

class TBackroomsTvWindow : public TTileWindow {
public:
    TBackroomsTvWindow(const TRect& bounds, const BackroomsChannel& channel)
        : TWindowInit(&TWindow::initFrame), TTileWindow(bounds, "Backrooms TV") {
        TRect r = inside();
        TScrollBar* bar = sideBar(r);
        auto* view = new TBackroomsTvView(r, bar);
        insert(view);
        view->play(channel);
    }
};

// ── The dialog ──────────────────────────────────────────────────────────────

const ushort cmAdd = 900, cmRemove = 901, cmRandom3 = 902, cmPlay = 903, cmMoved = 904, cmRandom6 = 905, cmRandom9 = 906,
             cmClearAll = 907, cmAddCustom = 909;

// A list that takes a range with Shift, and says when its cursor moves.
class TPrimerList : public TListBox {
public:
    TPrimerList(const TRect& r, TScrollBar* bar) : TListBox(r, 1, bar) {}
    std::vector<std::string> names;

    void refill() { newList(makeStringCollection(names)); }
    // Refills, with the cursor and the first row where they were as far as the names go.
    void refill(int cursor, int first) {
        refill();
        focused = std::max(0, std::min(cursor, (int)names.size() - 1));
        topItem = std::min(first, (int)focused);
        drawView();
    }
    const std::string* current() const { return focused >= 0 && focused < (int)names.size() ? &names[focused] : nullptr; }
    int first() const { return end < 0 ? focused : std::min(anchor, end); }
    int last() const { return end < 0 ? focused : std::max(anchor, end); }

    void handleEvent(TEvent& ev) override {
        const int before = focused;
        const bool shift = (ev.what == evKeyDown && ev.keyDown.controlKeyState & kbShift) ||
                           (ev.what == evMouseDown && ev.mouse.controlKeyState & kbShift);
        TListBox::handleEvent(ev);
        if (focused == before) return;
        if (shift) end = focused;
        else { anchor = focused; end = -1; }
        message(owner, evBroadcast, cmMoved, this);
    }
private:
    int anchor {0}, end {-1};       // of the range; no end is the cursor alone
};

class TBackroomsTvDialog : public TDialog {
public:
    TBackroomsTvDialog(const TRect& bounds) : TWindowInit(&TDialog::initFrame), TDialog(bounds, "Backrooms TV") {
        const int w = size.x, h = size.y;
        auto label = [&](int x, int y, int right, const char* text) { insert(new TLabel(TRect(x, y, right, y + 1), text, nullptr)); };
        auto button = [&](int x, int y, int right, const char* text, ushort command, ushort flags = bfNormal) {
            insert(new TButton(TRect(x, y, right, y + 2), text, command, flags));
        };
        auto bar = [&](int x, int y, int bottom) {
            auto* b = new TScrollBar(TRect(x, y, x + 1, bottom));
            insert(b);
            return b;
        };

        label(3, 2, 10, "~T~heme");
        insert(theme = new TInputLine(TRect(3, 3, w - 3, 4), 256));
        label(3, 5, 10, "T~u~rns");
        insert(turns = new TInputLine(TRect(3, 6, 13, 7), 4));
        label(16, 5, 23, "~M~odel");
        insert(model = new TRadioButtons(TRect(16, 6, 40, 9),
            new TSItem("Haiku  (fastest)", new TSItem("Sonnet (default)", new TSItem("Opus   (slowest)", nullptr)))));

        // The primers there are, the one under the cursor, and those chosen.
        const int top = 10, bottom = top + std::max(8, h - 30), side = std::max(15, w / 5);
        const int left = side + 5, right = w - side - 5;
        label(3, top - 1, 3 + side, "A~v~ailable");
        TScrollBar* b = bar(2 + side, top, bottom);
        insert(available = new TPrimerList(TRect(3, top, 2 + side, bottom), b));
        label(left, top - 1, right - 1, "Preview");
        b = bar(right - 1, top, bottom);
        insert(preview = new TGalleryPreview(TRect(left, top, right - 1, bottom), b));
        label(right + 1, top - 1, w - 3, "~S~elected");
        b = bar(w - 4, top, bottom);
        insert(chosen = new TPrimerList(TRect(right + 1, top, w - 4, bottom), b));

        int y = bottom + 1;
        button(3, y, 12, "~A~dd →", cmAdd);
        button(13, y, 24, "← ~R~emove", cmRemove);
        button(25, y, 36, "+~3~ rnd", cmRandom3);
        button(37, y, 48, "+~6~ rnd", cmRandom6);
        button(49, y, 60, "+~9~ rnd", cmRandom9);
        button(61, y, 72, "C~l~ear", cmClearAll);
        y += 3;
        button(w / 2 - 14, y, w / 2 - 2, " \x10 ~P~lay", cmPlay, bfDefault);
        button(w / 2 + 2, y, w / 2 + 14, "Cancel", cmCancel);
        y += 3;
        label(3, y, w - 22, "Custom primer text (--- splits into multiple):");
        button(w - 21, y, w - 4, "Add custom \x10", cmAddCustom);
        y += 2;
        const int end = y + std::max(4, h - y - 2);
        b = bar(w - 4, y, end);
        insert(custom = new TEditor(TRect(3, y, w - 4, end), nullptr, b, nullptr, 0x20000));

        ww::setInput(theme, "liminal spaces");
        ww::setInput(turns, "3");
        model->press(1);
        available->names = scanPrimers();
        available->refill();
        chosen->refill();
        showCurrent(available);
    }

    void handleEvent(TEvent& ev) override {
        TDialog::handleEvent(ev);
        if (ev.what == evBroadcast && ev.message.command == cmMoved) {
            showCurrent((TPrimerList*)ev.message.infoPtr);
        } else if (ev.what == evCommand) {
            switch (ev.message.command) {
                case cmAdd: add(); break;
                case cmRemove: takeOut(); break;
                case cmRandom3: addRandom(3); break;
                case cmRandom6: addRandom(6); break;
                case cmRandom9: addRandom(9); break;
                case cmClearAll: chosen->names.clear(); refillBoth(); break;
                case cmAddCustom: addCustom(); break;
                case cmPlay: endModal(cmPlay); break;
                default: return;
            }
        } else return;
        clearEvent(ev);
    }

    BackroomsChannel channel() const {
        BackroomsChannel c;
        c.theme = *theme->data ? theme->data : "liminal spaces";
        c.turns = std::max(1, std::min(20, std::atoi(turns->data)));
        ushort which = 1;
        model->getData(&which);
        c.model = which == 0 ? "haiku" : which == 2 ? "opus" : "sonnet";
        c.primers = joined(chosen->names);
        c.customText = customText();        // what was not added yet
        return c;
    }

private:
    TInputLine *theme, *turns;
    TRadioButtons* model;
    TPrimerList *available, *chosen;
    TGalleryPreview* preview;
    TEditor* custom;
    int customCount {0};

    void showCurrent(const TPrimerList* list) {
        if (const std::string* name = list->current()) preview->loadFile(primerFile(*name));
        else preview->clear();
    }
    void refillBoth() { available->refill(); chosen->refill(); }
    bool isChosen(const std::string& name) const {
        return std::find(chosen->names.begin(), chosen->names.end(), name) != chosen->names.end();
    }

    void add() {
        const int top = available->topItem, from = available->first(), to = available->last();
        int cursor = from;
        for (int i = std::max(0, from); i <= to && i < (int)available->names.size(); ++i)
            if (!isChosen(available->names[i])) { chosen->names.push_back(available->names[i]); cursor = i; }
        chosen->refill();
        available->refill(cursor, top);
    }

    void takeOut() {
        const int at = chosen->focused, top = chosen->topItem;
        if (!chosen->current()) return;
        chosen->names.erase(chosen->names.begin() + at);
        available->refill();
        chosen->refill(at, top);
    }

    void addRandom(int n) {
        std::vector<std::string> pool;
        for (const std::string& name : available->names) if (!isChosen(name)) pool.push_back(name);
        for (int i = 0; i < std::min(n, (int)pool.size()); ++i) {
            std::swap(pool[i], pool[i + std::rand() % (pool.size() - i)]);
            chosen->names.push_back(pool[i]);
        }
        refillBoth();
    }

    void addCustom() {
        const std::string text = customText();
        if (text.empty()) return;
        for (const std::string& name : writeCustomPrimers(text, customCount)) chosen->names.push_back(name);
        custom->gapLen += custom->bufLen;       // all of it is gap: empty
        custom->bufLen = custom->curPtr = custom->selStart = custom->selEnd = 0;
        custom->drawView();
        refillBoth();
    }

    // The editor's text, without the space after it.
    std::string customText() const {
        std::string s(custom->buffer, custom->curPtr);
        s.append(custom->buffer + custom->curPtr + custom->gapLen, custom->bufLen - custom->curPtr);
        return s.substr(0, s.find_last_not_of("\n\r ") + 1);
    }
};

} // namespace

TWindow* createBackroomsTvWindow(const TRect& bounds) { return createBackroomsTvWindow(bounds, BackroomsChannel()); }
TWindow* createBackroomsTvWindow(const TRect& bounds, const BackroomsChannel& channel) { return new TBackroomsTvWindow(bounds, channel); }

bool showBackroomsTvDialog(BackroomsChannel& channel) {
    const TPoint desk = TProgram::deskTop->size;
    TRect r(0, 0, std::max(70, desk.x * 7 / 10), std::max(42, desk.y * 8 / 10));
    r.move((desk.x - r.b.x) / 2, (desk.y - r.b.y) / 2);
    auto* dialog = new TBackroomsTvDialog(r);
    const bool play = TProgram::deskTop->execView(dialog) == cmPlay;
    if (play) channel = dialog->channel();
    TObject::destroy(dialog);
    return play;
}
