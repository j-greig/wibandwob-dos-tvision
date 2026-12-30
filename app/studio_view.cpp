#include "desk_clock.h"
#include "studio_view.h"

#include <fstream>

#include <sys/stat.h>

using art::ink;

namespace {

std::string upper(std::string s) {
    for (auto& c : s) c = (char)toupper((unsigned char)c);
    return s;
}

} // namespace

TStudioView::TStudioView(const TRect& bounds, TScrollBar* bar, const char* name)
    : TScroller(bounds, nullptr, bar), name(name) {
    growMode = gfGrowHiX | gfGrowHiY;
    eventMask |= evBroadcast | evKeyboard | evMouse;
    srand(ww::clockSeeded() ? ww::dice() : (unsigned)std::time(nullptr));
    seed = rand() % 100000;
}

TStudioView::~TStudioView() {
    stopTimer();
}

// ── The picture ─────────────────────────────────────────────────────────────

void TStudioView::launch() {
    lines.clear();
    statusLine.clear();
    autoScroll = true;
    paused = false;
    scrollTo(0, 0);
    picture = drawing(std::max(5, size.x - 2), std::max(5, size.y - spareRows()));
    due = ww::Clock::now();
    startTimer();
    poll();
    show();
}

bool TStudioView::frame() {
    if (!picture) return false;
    if (picture->next()) {
        lines = picture->lines;
        statusLine = picture->status;
        due += std::chrono::milliseconds(picture->waitMs);
        return true;
    }
    if (lines.empty()) lines = {"Nothing to draw.", picture->error};
    picture.reset();
    return false;
}

void TStudioView::poll() {
    if (!running() || paused || ww::Clock::now() < due) return;
    due = std::max(due, ww::Clock::now() - std::chrono::seconds(1));        // far behind, it does not catch up on it all
    while (ww::Clock::now() >= due && frame()) {}
    show();
}

void TStudioView::show() {
    updateLimit();
    if (autoScroll) scrollTo(0, limit.y);
    drawView();
}

// ── Saving ──────────────────────────────────────────────────────────────────

std::string TStudioView::fileName(const char* ext) const {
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

void TStudioView::save() {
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

void TStudioView::draw() {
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

void TStudioView::handleEvent(TEvent& ev) {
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

void TStudioView::stopTimer() {
    for (TTimerId* t : {&timer, &resizeTimer}) if (*t) { killTimer(*t); *t = 0; }
}

void TStudioView::setState(ushort state, Boolean enable) {
    TScroller::setState(state, enable);
    if (!(state & sfExposed)) return;
    if (enable) { startTimer(); drawView(); }
    else stopTimer();
}

// A picture is made for one size: run it again, once the dragging has stopped.
void TStudioView::changeBounds(const TRect& bounds) {
    TScroller::changeBounds(bounds);
    if (!running()) return;
    if (resizeTimer) killTimer(resizeTimer);
    resizeTimer = setTimer(200, 200);
}
