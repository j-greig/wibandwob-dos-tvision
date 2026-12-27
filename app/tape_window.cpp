// The tape in a window: the desk as it was, a line of time under it, and what was being done.
//
//   Space play, stop      Left Right a second      PgUp PgDn ten seconds     Up Down the act before, after
//   Home End the ends     F fork from here         E a text film of it       the mouse drags the line of time
//
// A window smaller than the desk it shows draws it small: each character stands for a block of cells, in two halves.
#include "desk_clock.h"
#include "tape.h"

#define Uses_TDrawBuffer
#define Uses_TEvent
#define Uses_TKeys
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TWindow
#include "art_view.h"

#include <chrono>
#include <memory>

#include "command_params.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_windows.h"

namespace {

using KV = std::map<std::string, std::string>;
KV g_fork;                                    // asked for with F; a fork closes the window that asked, so it waits for the tick
const int kFoot = 2;                          // rows under the picture

class TTapeView : public TArtView {
public:
    TTapeView(const TRect& r, std::unique_ptr<tape::Tape> t) : TArtView(r, "tape", 100), film(std::move(t)) {}

    std::string describeState() const override {
        const int n = film->actBefore(at);
        return "tape " + film->name + " at " + tape::clock(at) + " of " + tape::clock(film->length) + (playing ? ", playing" : ", still") + ", " +
               std::to_string(film->acts.size()) + " acts" + (n < 0 ? "" : "; last: " + tape::says(film->acts[(size_t)n]));
    }
    bool describeText(std::vector<std::string>& out) const override {
        for (const auto& row : film->at(at)) { std::string s; for (const auto& c : row) s += c.glyph; out.push_back(s); }
        return true;
    }
    void seek(double t) { at = std::max(0.0, std::min(film->length, t)); said.clear(); drawView(); }
    void play(bool on) { if (on && at >= film->length) at = 0; playing = on; last = Clock::now(); said.clear(); drawView(); }

    void draw() override {
        const auto& screen = film->at(at);
        const int rows = std::max(1, size.y - kFoot);
        // A desk of this size, seen in a window on it, loses only its edges: its menu bar and a row or two at the foot.
        const bool nearly = film->width <= size.x + 2 && film->height <= rows + 6;
        const int dx = nearly && film->width > size.x, dy = nearly && film->height > rows;
        const int small = nearly ? 1 : std::max({1, (film->width + size.x - 1) / size.x, (film->height + rows - 1) / rows});
        for (int y = 0; y < rows; ++y) {
            TDrawBuffer b;
            b.moveChar(0, ' ', art::ink(ww::kSgrInk, 0), size.x);
            for (int x = 0; x < size.x; ++x) {
                if (small == 1) {
                    if (y + dy < film->height && x + dx < film->width && !screen[(size_t)(y + dy)][(size_t)(x + dx)].glyph.empty()) {
                        const auto& c = screen[(size_t)(y + dy)][(size_t)(x + dx)];
                        b.moveStr((ushort)x, c.glyph, art::ink(c.fg, c.bg));
                    }
                } else if (x * small < film->width && y * small < film->height) {
                    const int half = small / 2;
                    b.moveStr((ushort)x, "\xE2\x96\x80", art::ink(shade(screen, x * small, y * small, small, std::max(1, half)),
                                                                 shade(screen, x * small, y * small + half, small, small - half)));
                }
            }
            writeLine(0, y, size.x, 1, b);
        }
        drawFoot(rows);
    }

    void handleEvent(TEvent& ev) override {
        if (ev.what == evMouseDown && makeLocal(ev.mouse.where).y == size.y - kFoot && inBar(makeLocal(ev.mouse.where).x)) {
            playing = false;
            do { seek((makeLocal(ev.mouse.where).x - barFrom) * film->length / std::max(1, barWide - 1)); } while (mouseEvent(ev, evMouseMove));
            clearEvent(ev);
            return;
        }
        TArtView::handleEvent(ev);
    }

    const std::unique_ptr<tape::Tape> film;
    double at = 0;
    bool playing = false;
    bool marksOnly = false;                   // line=marks: the words somebody wrote, and no commands

protected:
    using Clock = ww::Clock;
    void step() override {
        if (!playing) return;
        const auto now = Clock::now();
        at += std::chrono::duration<double>(now - last).count();
        last = now;
        if (at >= film->length) { at = film->length; playing = false; }
    }
    void restart() override { last = Clock::now(); }
    bool press(const KeyDownEvent& k) override {
        const int n = film->actBefore(at);
        switch (k.keyCode) {
            case kbLeft: seek(at - 1); return true;
            case kbRight: seek(at + 1); return true;
            case kbPgUp: seek(at - 10); return true;
            case kbPgDn: seek(at + 10); return true;
            case kbHome: seek(0); return true;
            case kbEnd: seek(film->length); return true;
            case kbUp: seek(n > 0 ? film->acts[(size_t)n - 1].t : 0); return true;
            case kbDown: seek(n + 1 < (int)film->acts.size() ? film->acts[(size_t)n + 1].t : film->length); return true;
            default: break;
        }
        const char c = (char)std::tolower(k.charScan.charCode);
        if (c == ' ') { play(!playing); return true; }
        if (c == 'f') { g_fork = {{"called", film->name}, {"at", std::to_string(at)}}; return true; }
        if (c == 'e') { exportFilm(); return true; }
        return false;
    }

private:
    // The mean colour of a block of cells: a cell with a mark in it is half its ink.
    static uint32_t shade(const tape::Tape::Screen& s, int x, int y, int w, int h) {
        long r = 0, g = 0, b = 0, n = 0;
        for (int j = y; j < y + h && j < (int)s.size(); ++j)
            for (int i = x; i < x + w && i < (int)s[(size_t)j].size(); ++i) {
                const auto& c = s[(size_t)j][(size_t)i];
                for (uint32_t v : {c.glyph == " " ? c.bg : c.fg, c.bg}) { r += v >> 16; g += v >> 8 & 255; b += v & 255; ++n; }
            }
        return n ? (uint32_t)(r / n) << 16 | (uint32_t)(g / n) << 8 | (uint32_t)(b / n) : 0;
    }
    bool inBar(int x) const { return x >= barFrom && x < barFrom + barWide; }
    int column(double t) const { return barFrom + (int)(t / std::max(0.001, film->length) * (barWide - 1) + 0.5); }
    void exportFilm();

    void drawFoot(int y) {
        const TColorAttr plain(TColorBIOS(7), TColorBIOS(0)), bright(TColorBIOS(15), TColorBIOS(0)), dim(TColorBIOS(8), TColorBIOS(0)), hot(TColorBIOS(14), TColorBIOS(0));
        TDrawBuffer b;
        b.moveChar(0, ' ', plain, size.x);
        const std::string left = (playing ? "\xE2\x96\xBA " : "\xE2\x96\xA0 ") + tape::clock(at), right = tape::clock(film->length);
        b.moveStr(0, left.c_str(), bright);
        barFrom = 9;
        barWide = std::max(1, size.x - barFrom - 7);
        b.moveStr((ushort)(size.x - 6), right.c_str(), plain);
        for (int x = 0; x < barWide; ++x) b.moveStr((ushort)(barFrom + x), "\xE2\x94\x80", x + barFrom <= column(at) ? plain : dim);
        if (!marksOnly) for (const auto& a : film->acts) b.moveStr((ushort)column(a.t), "\xE2\x94\xB4", a.source == "console" ? bright : plain);
        for (const auto& m : film->marks) b.moveStr((ushort)column(m.t), "\xE2\x96\xBC", hot);
        b.moveStr((ushort)column(at), "\xE2\x97\x8F", bright);
        writeLine(0, y, size.x, 1, b);
        b.moveChar(0, ' ', plain, size.x);
        const int n = film->actBefore(at);
        std::string line = said;
        if (line.empty()) for (const auto& m : film->marks) if (m.t <= at && (marksOnly || (at - m.t < 3 && (n < 0 || film->acts[(size_t)n].t < m.t)))) line = m.text;
        if (line.empty() && n >= 0 && !marksOnly) line = tape::says(film->acts[(size_t)n]);
        if (line.empty() && !marksOnly) line = "Space plays   Up Down acts   F fork from here   E film";
        b.moveStr(0, line.c_str(), plain, size.x);
        writeLine(0, y + 1, size.x, 1, b);
    }

    Clock::time_point last = Clock::now();
    int barFrom = 9, barWide = 1;
    std::string said;
};

class TTapeWindow : public TTileWindow {
public:
    TTapeWindow(const TRect& r, std::unique_ptr<tape::Tape> t) : TWindowInit(&TWindow::initFrame), TTileWindow(r, ("Tape: " + t->name).c_str()) {
        insert(view = new TTapeView(inside(), std::move(t)));
    }
    void sizeLimits(TPoint& lo, TPoint& hi) override { TWindow::sizeLimits(lo, hi); lo = TPoint{30, 8}; }
    TTapeView* view;
};

void TTapeView::exportFilm() {
    const std::string r = tape::exportTo(*film, "film", 0, film->length, 10);
    said = r.rfind("err", 0) == 0 ? r.substr(4) : "written: " + json_string_field(r, "file");
    drawView();
}

void tick(TWwdosApp& app) {
    if (g_fork.empty()) return;
    const KV kv = std::move(g_fork);
    g_fork.clear();
    exec_registry_command(app, "tape_fork", kv);
}

// line=acts: what was done, under the picture. line=marks: only what tape action=mark wrote.
const char* setLine(TTapeView& v, const Params& p) {
    if (!p.has("line")) return nullptr;
    const std::string line = p.str("line");
    if (line != "acts" && line != "marks") return "err line is acts or marks";
    v.marksOnly = line == "marks";
    v.drawView();
    return nullptr;
}

bool matches(TWindow* w) { return dynamic_cast<TTapeWindow*>(w) != nullptr; }

const char* spawn(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    std::string name = p.str("called");
    const auto have = tape::shelf().list();
    if (name.empty() && !have.empty()) name = have[tape::recording() && have.size() > 1 ? 1 : 0].name;
    auto t = std::unique_ptr<tape::Tape>(new tape::Tape);
    if (!t->load(name)) return "err no tape to show: Tools > Desk things > Record makes one";
    const TPoint desk = TProgram::deskTop->size;
    TRect r;
    if (!p.bounds(r)) {
        const int half = t->width + 2 > desk.x || t->height + kFoot + 2 > desk.y ? 2 : 1;
        const int w = std::min(desk.x, (t->width + half - 1) / half + 2), h = std::min(desk.y, (t->height + half - 1) / half + kFoot + 2);
        r = TRect((desk.x - w) / 2, (desk.y - h) / 2, (desk.x - w) / 2 + w, (desk.y - h) / 2 + h);
    }
    auto* w = new TTapeWindow(r, std::move(t));
    if (const char* err = setLine(*w->view, p)) { TObject::destroy(w); return err; }
    if (p.has("at")) w->view->at = std::atof(p.str("at").c_str());
    w->view->play(p.on("play"));
    ww::deskInsert(app, w);
    return nullptr;
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    if (name == "open_tape") { const char* err = spawn(app, kv); return err ? err : "ok"; }
    const Params p(kv);
    auto* w = p.has("id") ? dynamic_cast<TTapeWindow*>(ww::deskFind(app, p.str("id"))) : ww::frontWindow<TTapeWindow>();
    if (!w) return "err no tape window" + (p.has("id") ? " " + p.str("id") : std::string());
    if (const char* err = setLine(*w->view, p)) return err;
    if (p.has("at")) w->view->seek(std::atof(p.str("at").c_str()));
    if (p.has("play")) w->view->play(p.on("play"));
    return "{\"id\":\"" + ww::deskIdOf(app, w) + "\",\"tape\":\"" + json_escape(w->view->film->name) + "\",\"at\":" + std::to_string(w->view->at) + ",\"playing\":" +
           (w->view->playing ? "true" : "false") + "}";
}

KV keep(TWindow* w) {
    auto* t = dynamic_cast<TTapeWindow*>(w);
    return t ? KV{{"called", t->view->film->name}, {"at", std::to_string(t->view->at)}, {"line", t->view->marksOnly ? "marks" : "acts"}} : KV{};
}

}  // namespace

WW_DESK_FEATURE(tape_window) {
    f.commands = {
        {"open_tape", "Open a tape in a window with a line of time under it: called= (the newest without) at= seconds play=1 line=acts|marks (under the picture: what was done, or only the marks) x= y= w= h=", false},
        {"tape_show", "Move the tape in a window: id= at= seconds play=0|1 line=acts|marks; with none, where it is", false},
    };
    f.exec = exec;
    f.windowTypes = {{"tape", spawn, matches, nullptr, 82, 29}};
    f.menu = {{"T~a~pes", "open_tape"}};
    f.keep = keep;
    f.tick = tick;
}
