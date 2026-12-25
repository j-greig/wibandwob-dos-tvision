// Left for you: a window that holds one small drawing for whoever sits down next, with a line saying who
// left it and when. Wib & Wob asked for it. Docs: docs/leave-and-notebook.md.
//
// The sheet is the paint canvas (app/paint), so the person draws in it with the keys and the mouse and
// everyone else with the paint_* commands and this window's id. A sheet is saved as a .wwp file in
// WWDOS_HOME/LEFT the moment it changes, and LEFT.TXT there says who made each one.
//
// A drawing is never lost by someone else's hand: a mark on a signed sheet, on an older one, or on one left
// in an earlier sitting goes on a copy at the top of the stack. The last 16 sheets are kept.
#include "desk_feature.h"

#include "core/json_utils.h"
#include "describe.h"
#include "ega_theme.h"
#include "paint/paint_canvas.h"
#include "paint/paint_wwp_codec.h"
#include "paste_keys.h"
#include "resident_life.h"
#include "resident_senses.h"

#define Uses_TDeskTop
#define Uses_TDrawBuffer
#define Uses_TEvent
#define Uses_TFrame
#define Uses_TKeys
#define Uses_TProgram
#define Uses_TWindow
#define Uses_MsgBox
#include <tvision/tv.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

namespace {

using KV = std::map<std::string, std::string>;

const int kCols = 40, kRows = 12;   // the sheet
const int kBar = 2;                 // the line under it, and the inks
const size_t kKeep = 16;

// ---------------------------------------------------------------- the stack on disk

struct Sheet {
    int n;               // N.WWP
    std::string when;    // "2026-12-25 14:02"
    bool done;           // signed, or left behind: it does not change any more
    std::string who;
};
std::vector<Sheet> g_sheets;   // oldest first
int g_rev = 0;                 // grows with every change
int g_offered = 0;             // the rev the desk last opened by itself for someone
bool g_open = false;           // the window was open when the index was last written
bool g_saved = true;           // the last write reached the disk
bool g_stopped = false;        // the desk is closing: the window's end is not the reader closing it

std::string dir() { return life::home() + "/LEFT"; }
std::string fileOf(int n) { return dir() + "/" + std::to_string(n) + ".WWP"; }

std::string stampNow() {
    char b[32];
    std::time_t t = std::time(nullptr);
    std::strftime(b, sizeof b, "%Y-%m-%d %H:%M", std::localtime(&t));
    return b;
}

// "2026-12-25 14:02" as a person says it: "25 Dec 14:02".
std::string saidWhen(const std::string& stamp) {
    static const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int y, m, d, hh, mm;
    if (std::sscanf(stamp.c_str(), "%d-%d-%d %d:%d", &y, &m, &d, &hh, &mm) != 5 || m < 1 || m > 12) return stamp;
    char b[48];
    std::snprintf(b, sizeof b, "%d %s %02d:%02d", d, months[m - 1], hh, mm);
    return b;
}

void writeIndex() {
    mkdir(dir().c_str(), 0755);
    std::string path = dir() + "/LEFT.TXT";
    {
        std::ofstream f(path + ".tmp", std::ios::trunc);
        f << "; drawings left on the desk, oldest first: N.WWP<TAB>when<TAB>done or open<TAB>who\n"
          << "rev " << g_rev << " offered " << g_offered << " open " << g_open << "\n";
        for (const auto& s : g_sheets) f << s.n << "\t" << s.when << "\t" << (s.done ? "done" : "open") << "\t" << s.who << "\n";
        f.close();
        if (!f) { g_saved = false; return; }
    }
    if (std::rename((path + ".tmp").c_str(), path.c_str()) != 0) g_saved = false;
}

void readIndex() {
    std::ifstream f(dir() + "/LEFT.TXT");
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == ';') continue;
        int open = 0;
        if (std::sscanf(line.c_str(), "rev %d offered %d open %d", &g_rev, &g_offered, &open) == 3) { g_open = open != 0; continue; }
        std::istringstream is(line);
        std::string n, when, done, who;
        if (!std::getline(is, n, '\t') || !std::getline(is, when, '\t') || !std::getline(is, done, '\t') || !std::getline(is, who)) continue;
        if (std::atoi(n.c_str()) > 0) g_sheets.push_back(Sheet{std::atoi(n.c_str()), when, true, who});   // what was left is left
    }
}

int freeNumber() {
    int n = g_sheets.empty() ? 1 : g_sheets.back().n + 1;
    struct stat st;
    while (stat(fileOf(n).c_str(), &st) == 0) ++n;   // never write over a drawing the index lost
    return n;
}

// ---------------------------------------------------------------- the canvas's cells

bool inked(const PaintCell& c) { return c.uOn || c.lOn || c.qMask || c.textChar; }
bool sameCell(const PaintCell& a, const PaintCell& b) {
    if (!inked(a) && !inked(b)) return true;
    return a.uOn == b.uOn && a.lOn == b.lOn && a.qMask == b.qMask && a.textChar == b.textChar &&
           (!a.uOn || a.uFg == b.uFg) && (!a.lOn || a.lFg == b.lFg) && (!a.qMask || a.qFg == b.qFg) &&
           (!a.textChar || (a.textFg == b.textFg && a.textBg == b.textBg));
}

std::vector<PaintCell> cellsOf(const TPaintCanvasView& c) {
    std::vector<PaintCell> out;
    for (int y = 0; y < c.getRows(); ++y)
        for (int x = 0; x < c.getCols(); ++x) out.push_back(c.cellAt(x, y));
    return out;
}

// The sheet as UTF-8 rows. exportText writes a text cell as its raw CP437 byte, which is not UTF-8 above 127.
std::vector<std::string> rowsOf(const TPaintCanvasView& c) {
    static const char* high =
        "ÇüéâäàåçêëèïîìÄÅÉæÆôöòûùÿÖÜ¢£¥₧ƒáíóúñÑªº¿⌐¬½¼¡«»░▒▓│┤╡╢╖╕╣║╗╝╜╛┐└┴┬├─┼╞╟╚╔╩╦╠═╬╧╨╤╥╙╘╒╓╫╪┘┌█▄▌▐▀"
        "αßΓπΣσµτΦΘΩδ∞φε∩≡±≥≤⌠⌡÷≈°∙·√ⁿ²■ ";
    static std::vector<std::string> glyphs;
    if (glyphs.empty())
        for (const char* p = high; *p; ++p) {
            if ((*p & 0xC0) != 0x80) glyphs.emplace_back();
            glyphs.back() += *p;
        }
    const std::string raw = c.exportText();
    std::vector<std::string> out;
    size_t at = 0;
    for (int y = 0; y < c.getRows(); ++y, ++at) {   // ++at: the row's newline
        std::string row;
        for (int x = 0; x < c.getCols(); ++x) {
            if (unsigned char t = (unsigned char)c.cellAt(x, y).textChar) {
                ++at;
                row += t < 32 || t == 127 ? std::string(" ") : t < 128 ? std::string(1, (char)t) : glyphs[t - 128];
            } else {
                size_t len = at < raw.size() && (raw[at] & 0x80) ? 3 : 1;   // a block element or a space
                row += raw.substr(at, len);
                at += len;
            }
        }
        while (!row.empty() && row.back() == ' ') row.pop_back();
        out.push_back(row);
    }
    while (!out.empty() && out.back().empty()) out.pop_back();
    return out;
}

bool loadSheet(const Sheet& s, TPaintCanvasView* canvas) {
    std::ifstream in(fileOf(s.n));
    std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    canvas->clear();
    if (data.empty() || !loadWwpFromString(data, canvas)) return false;
    // The codec looks for a missing field past the end of its cell and takes the next cell's, so a block
    // before a letter comes back with the letter on it. What a cell does not say, it does not have.
    for (size_t p = data.find('{', data.find("\"cells\"")); p != std::string::npos; p = data.find('{', p + 1)) {
        const std::string one = data.substr(p, data.find('}', p) - p);
        const int x = parseIntAfter(one, 0, "x"), y = parseIntAfter(one, 0, "y");
        if (x < 0 || y < 0 || x >= canvas->getCols() || y >= canvas->getRows()) continue;
        PaintCell& c = canvas->cellAt(x, y);
        c.uOn = parseBoolAfter(one, 0, "uOn");
        c.lOn = parseBoolAfter(one, 0, "lOn");
        c.qMask = (uint8_t)std::max(0, parseIntAfter(one, 0, "qMask"));
        c.textChar = (char)std::max(0, parseIntAfter(one, 0, "textChar"));
    }
    return true;
}

// ---------------------------------------------------------------- the window

class TLeaveWindow;

// Under the sheet: who left it and where it is in the stack, then the inks and the four things to do.
class TLeaveBar : public TView {
public:
    TLeaveBar(const TRect& r, TLeaveWindow* w) : TView(r), win(w) { eventMask |= evMouseDown; }
    void draw() override;
    void handleEvent(TEvent& ev) override;
private:
    TLeaveWindow* win;
};

struct Deed { const char* label; int x; char key; };
const Deed kDeeds[] = {{"Text", 18, 't'}, {"Erase", 23, 'e'}, {"New", 29, 'n'}, {"Sign", 33, 's'}};
const int kInkX = 1;

class TLeaveWindow : public TWindow, public ww::Describable, public ww::CanvasHost {
public:
    explicit TLeaveWindow(const TRect& r);
    void shutDown() override;
    void handleEvent(TEvent& ev) override;
    // The sheet is its size: a window that shrank would cut the drawing it saves.
    void sizeLimits(TPoint& min, TPoint& max) override { min.x = max.x = kCols + 2; min.y = max.y = kRows + kBar + 2; }
    void changeBounds(const TRect& r) override {
        TWindow::changeBounds(TRect(r.a.x, r.a.y, r.a.x + kCols + 2, r.a.y + kRows + kBar + 2));
    }
    WW_COLOUR_PALETTE_OVERRIDE

    TPaintCanvasView* paintCanvas() const override { return canvas; }
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override { out = rowsOf(*canvas); return true; }

    bool clean() const { return at >= g_sheets.size(); }
    void show(size_t i);                  // i == g_sheets.size() is a clean sheet
    void keep(const std::string& hand);   // saves what changed since the last call; hand "" asks the act log whose it was
    void fresh(const std::string& who);   // a clean sheet; who's own unsigned scrawl on top goes in the bin
    void begin();                         // a clean sheet; the one on top is done
    std::string sign(const std::string& who);
    void press(char key);

    size_t at = 0;
    std::string id;
    PaintContext ctx;
    TPaintCanvasView* canvas;
private:
    void changed();
    std::string lastHand() const;
    std::vector<PaintCell> seen;          // the canvas as last saved or loaded
    TLeaveBar* bar;
};

TLeaveWindow* g_window = nullptr;

TLeaveWindow::TLeaveWindow(const TRect& r)
    : TWindowInit(&TWindow::initFrame),
      TWindow(TRect(r.a.x, r.a.y, r.a.x + kCols + 2, r.a.y + kRows + kBar + 2), "Left for you", wnNoNumber) {
    flags &= ~(wfGrow | wfZoom);
    canvas = new TPaintCanvasView(TRect(1, 1, 1 + kCols, 1 + kRows), kCols, kRows, &ctx);
    canvas->growMode = 0;
    canvas->options &= ~ofFramed;
    insert(canvas);
    bar = new TLeaveBar(TRect(1, 1 + kRows, 1 + kCols, 1 + kRows + kBar), this);
    insert(bar);
    canvas->select();
    show(g_sheets.empty() ? 0 : g_sheets.size() - 1);
    g_window = this;
    if (!g_open) { g_open = true; writeIndex(); }
}

void TLeaveWindow::shutDown() {
    if (canvas) keep("");
    canvas = nullptr;
    if (g_window == this) {
        g_window = nullptr;
        if (!g_stopped) { g_open = false; writeIndex(); }
    }
    TWindow::shutDown();
}

void TLeaveWindow::show(size_t i) {
    at = std::min(i, g_sheets.size());
    if (clean()) canvas->clear();
    else loadSheet(g_sheets[at], canvas);
    seen = cellsOf(*canvas);
    canvas->drawView();
    bar->drawView();
}

// Whoever last put a mark in this window, from the act log: commands and the person's input are both there
// before the desk's next tick.
std::string TLeaveWindow::lastHand() const {
    std::vector<resident::ActRecord> acts;
    resident::lastActs(60, acts);
    static const char* marks[] = {"paint_", "click", "double-click", "drag", "typed", "key"};
    for (auto a = acts.rbegin(); a != acts.rend(); ++a) {
        if (a->window != id) continue;
        for (const char* m : marks) if (a->what.rfind(m, 0) == 0) return a->actor;
    }
    return resident::currentWho().actor;
}

void TLeaveWindow::changed() {
    ++g_rev;
    writeIndex();
    bar->drawView();
}

void TLeaveWindow::keep(const std::string& hand) {
    std::vector<PaintCell> now = cellsOf(*canvas);
    if (now.size() == seen.size() && std::equal(now.begin(), now.end(), seen.begin(), sameCell)) return;
    seen = now;
    const bool blank = std::none_of(now.begin(), now.end(), inked);
    const std::string who = hand.empty() ? lastHand() : hand;
    if (blank) {   // wiped
        if (!clean()) fresh(who);
        return;
    }
    if (at + 1 == g_sheets.size() && !g_sheets[at].done) {
        Sheet& s = g_sheets[at];
        if ((" " + s.who + " ").find(" " + who + " ") == std::string::npos && s.who.size() < 40) s.who += " and " + who;
        s.when = stampNow();
    } else {
        if (!g_sheets.empty()) g_sheets.back().done = true;
        g_sheets.push_back(Sheet{freeNumber(), stampNow(), false, who});
        while (g_sheets.size() > kKeep) {
            std::remove(fileOf(g_sheets.front().n).c_str());
            g_sheets.erase(g_sheets.begin());
        }
        at = g_sheets.size() - 1;
    }
    mkdir(dir().c_str(), 0755);
    g_saved = saveWwpFile(fileOf(g_sheets[at].n), buildWwpJson(canvas));
    changed();
}

void TLeaveWindow::fresh(const std::string& who) {
    if (!g_sheets.empty() && at + 1 == g_sheets.size()) {
        Sheet& s = g_sheets.back();
        if (!s.done && s.who == who) {
            std::remove(fileOf(s.n).c_str());
            g_sheets.pop_back();
        }
    }
    begin();
}

void TLeaveWindow::begin() {
    if (!g_sheets.empty()) g_sheets.back().done = true;
    show(g_sheets.size());
    writeIndex();   // not a change someone should be shown: nothing is drawn yet
}

std::string TLeaveWindow::sign(const std::string& who) {
    if (clean()) return "err nothing is drawn on this sheet yet";
    Sheet& s = g_sheets[at];
    if (s.done) return "err this sheet is already left by " + s.who + "; a mark on it starts a sheet of your own";
    s.who = who;
    s.when = stampNow();
    s.done = true;
    changed();
    return "";
}

// A name on one line of the index: no tabs or line ends, 40 bytes at most.
std::string plainName(std::string s) {
    for (auto& c : s) if ((unsigned char)c < 32) c = ' ';
    s = ww::clipText(s, 40);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    while (!s.empty() && s.front() == ' ') s.erase(0, 1);
    return s;
}

void TLeaveWindow::press(char key) {
    keep("");
    switch (key) {
        case 't': ctx.tool = ctx.tool == PaintContext::Text ? PaintContext::Pencil : PaintContext::Text; break;
        case 'e': ctx.tool = ctx.tool == PaintContext::Eraser ? PaintContext::Pencil : PaintContext::Eraser; break;
        case 'n': ctx.tool = PaintContext::Pencil; begin(); break;
        case 's': {
            if (clean() || g_sheets[at].done) break;
            static char name[41] = "";   // the last name signed here is offered again
            if (inputBox("Sign", "Left by", name, 40) != cmOK) return;
            if (g_window == this && !plainName(name).empty()) sign(plainName(name));   // it may have closed meanwhile
            return;
        }
        case '[': canvas->setFg((uint8_t)((canvas->getFg() + 15) % 16)); break;
        case ']': canvas->setFg((uint8_t)((canvas->getFg() + 1) % 16)); break;
        default: return;
    }
    bar->drawView();
}

void TLeaveWindow::handleEvent(TEvent& ev) {
    ww::normalisePaste(ev);
    if (ev.what == evKeyDown) {
        const char c = ev.keyDown.charScan.charCode;
        if (ev.keyDown.keyCode == kbPgUp || ev.keyDown.keyCode == kbPgDn) {
            keep("");
            if (ev.keyDown.keyCode == kbPgUp ? at > 0 : at + 1 < g_sheets.size()) show(ev.keyDown.keyCode == kbPgUp ? at - 1 : at + 1);
            clearEvent(ev);
            return;
        }
        if (ctx.tool == PaintContext::Text) {
            if (ev.keyDown.keyCode == kbEsc) { press('t'); clearEvent(ev); return; }
        } else if (c && std::string("tens[]").find(c) != std::string::npos) {
            press(c);
            clearEvent(ev);
            return;
        }
    }
    TWindow::handleEvent(ev);
}

std::string TLeaveWindow::describeState() const {
    if (clean()) return "a clean sheet to draw on" + (g_sheets.empty() ? std::string() : ", " + std::to_string(g_sheets.size()) + " beneath it");
    const Sheet& s = g_sheets[at];
    return "a drawing left by " + s.who + ", " + saidWhen(s.when) + "; sheet " + std::to_string(at + 1) + " of " +
           std::to_string(g_sheets.size()) + (s.done ? "" : ", not signed yet");
}

// The byte count of a string is not its width: a name may hold accents.
int cellsWide(const std::string& s) { return strwidth(s.c_str()); }

void TLeaveBar::draw() {
    TColorAttr dim(TColorBIOS(7), TColorBIOS(0)), lit(TColorBIOS(0), TColorBIOS(7));
    ww::contentAttr(this, 15, dim);
    TDrawBuffer b;
    b.moveChar(0, ' ', dim, size.x);
    std::string left = "a clean sheet", right;
    if (!win->clean()) {
        const Sheet& s = g_sheets[win->at];
        left = (s.done ? "left by " : "from ") + s.who + ", " + saidWhen(s.when);
    }
    if (!g_saved) left = "not saved: WWDOS_HOME cannot be written";
    if (!g_sheets.empty()) right = "\xE2\x80\xB9 " + (win->clean() ? "-" : std::to_string(win->at + 1)) + "/" + std::to_string(g_sheets.size()) + " \xE2\x80\xBA";
    b.moveStr(1, left.c_str(), dim, size.x - 3 - cellsWide(right));
    b.moveStr(ushort(size.x - 1 - cellsWide(right)), right.c_str(), dim);
    writeLine(0, 0, size.x, 1, b);

    b.moveChar(0, ' ', dim, size.x);
    for (int i = 0; i < 16; ++i) {
        // The ink in hand carries a dot; black on black would be no swatch at all, so it is a shade.
        const bool inHand = win->canvas && win->canvas->getFg() == i;
        TColorAttr a(TColorBIOS(uint8_t(i)), TColorBIOS(0));
        if (inHand) a = TColorAttr(TColorBIOS(uint8_t(i < 8 && i != 7 ? 15 : 0)), TColorBIOS(uint8_t(i)));
        else if (i == 0) a = TColorAttr(TColorBIOS(8), TColorBIOS(0));
        b.moveStr(ushort(kInkX + i), inHand ? "\xE2\x80\xA2" : i ? "\xE2\x96\x88" : "\xE2\x96\x91", a);
    }
    for (const auto& d : kDeeds) {
        const bool on = (d.key == 't' && win->ctx.tool == PaintContext::Text) || (d.key == 'e' && win->ctx.tool == PaintContext::Eraser);
        b.moveStr(ushort(d.x), d.label, on ? lit : dim);
    }
    writeLine(0, 1, size.x, 1, b);
}

void TLeaveBar::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);
    if (ev.what != evMouseDown) return;
    TPoint m = makeLocal(ev.mouse.where);
    TLeaveWindow* w = win;
    clearEvent(ev);
    w->canvas->select();
    if (m.y == 0) {
        w->keep("");
        std::string n = std::to_string(g_sheets.size());
        int wide = 5 + (w->clean() ? 1 : (int)std::to_string(w->at + 1).size()) + (int)n.size();
        if (m.x >= size.x - 3 && w->at + 1 < g_sheets.size()) w->show(w->at + 1);
        else if (m.x < size.x - 3 && m.x >= size.x - 1 - wide && w->at > 0) w->show(w->at - 1);
        return;
    }
    if (m.x >= kInkX && m.x < kInkX + 16) { w->canvas->setFg((uint8_t)(m.x - kInkX)); drawView(); return; }
    for (const auto& d : kDeeds)
        if (m.x >= d.x && m.x < d.x + (int)std::string(d.label).size()) { w->press(d.key); return; }
}

// ---------------------------------------------------------------- commands

std::string get(const KV& kv, const char* k, const std::string& def = "") {
    auto it = kv.find(k);
    return it == kv.end() ? def : it->second;
}

TLeaveWindow* openWindow(TWwdosApp& app, const KV& kv) {
    if (g_window) return g_window;
    TRect d = TProgram::deskTop->getExtent();
    int x = kv.count("x") ? std::atoi(get(kv, "x").c_str()) : std::max(0, (d.b.x - kCols - 2) / 2);
    int y = kv.count("y") ? std::atoi(get(kv, "y").c_str()) : std::max(0, (d.b.y - kRows - kBar - 2) / 2);
    auto* w = new TLeaveWindow(TRect(x, y, x + kCols + 2, y + kRows + kBar + 2));
    w->id = ww::deskInsert(app, w);
    return w;
}

std::string stateJson() {
    const size_t at = g_window ? g_window->at : g_sheets.empty() ? 0 : g_sheets.size() - 1;
    const bool clean = at >= g_sheets.size();
    std::vector<std::string> rows;
    if (g_window) rows = rowsOf(*g_window->canvas);
    else if (!clean) {
        PaintContext ctx;
        auto* c = new TPaintCanvasView(TRect(0, 0, kCols, kRows), kCols, kRows, &ctx);   // read, never shown
        loadSheet(g_sheets[at], c);
        rows = rowsOf(*c);
        TObject::destroy(c);
    }
    std::ostringstream os;
    os << "{\"id\":\"" << (g_window ? g_window->id : "") << "\",\"open\":" << (g_window ? "true" : "false")
       << ",\"sheet\":" << (clean ? 0 : at + 1) << ",\"sheets\":" << g_sheets.size() << ",\"keeps\":" << kKeep
       << ",\"who\":\"" << json_escape(clean ? "" : g_sheets[at].who) << "\",\"when\":\"" << (clean ? "" : g_sheets[at].when)
       << "\",\"done\":" << (!clean && g_sheets[at].done ? "true" : "false") << ",\"cols\":" << kCols << ",\"rows\":" << kRows
       << ",\"saved\":" << (g_saved ? "true" : "false") << ",\"lines\":[";
    for (size_t i = 0; i < rows.size(); ++i) os << (i ? "," : "") << "\"" << json_escape(rows[i]) << "\"";
    os << "]}";
    return os.str();
}

// "" when text fits the sheet at x, y.
std::string fits(const std::vector<std::string>& lines, int x, int y) {
    if (x < 0 || y < 0 || y + (int)lines.size() > kRows) return "err the sheet is 40x12 cells, x 0-39 and y 0-11; that drawing does not fit";
    for (const auto& l : lines) {
        for (unsigned char c : l) if (c < 32 || c > 126) return "err text= takes plain ASCII; for blocks and line-drawing use paint_grid with this window's id";
        if (x + (int)l.size() > kCols) return "err the sheet is 40x12 cells, x 0-39 and y 0-11; a line of that drawing does not fit";
    }
    return "";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    if (name == "open_leave") {
        openWindow(app, kv)->select();
        return "{\"ok\":true,\"id\":\"" + g_window->id + "\"}";
    }
    const std::string action = get(kv, "action", "state");
    if (g_window) g_window->keep("");
    if (action == "state") return stateJson();
    std::string who = plainName(get(kv, "who"));
    if (who.empty()) who = plainName(resident::currentWho().actor);
    if (action == "draw") {
        auto lines = ww::splitText(get(kv, "text"));
        const int x = std::atoi(get(kv, "x", "0").c_str()), y = std::atoi(get(kv, "y", "0").c_str());
        std::string err = fits(lines, x, y);
        if (!err.empty()) return err;
        TLeaveWindow* w = openWindow(app, kv.count("text") ? KV{} : kv);   // x and y are the text's
        w->begin();
        const int fg = std::atoi(get(kv, "fg", "15").c_str()) & 15, bg = std::atoi(get(kv, "bg", "0").c_str()) & 15;
        for (size_t i = 0; i < lines.size(); ++i) w->canvas->putText(x, y + (int)i, lines[i], (uint8_t)fg, (uint8_t)bg);
        w->keep(who);
    } else if (action == "sign") {
        std::string err = openWindow(app, {})->sign(who);
        if (!err.empty()) return err;
    } else if (action == "prev" || action == "next") {
        TLeaveWindow* w = openWindow(app, {});
        if (action == "prev" && w->at > 0) w->show(w->at - 1);
        if (action == "next" && w->at + 1 < g_sheets.size()) w->show(w->at + 1);
    } else if (action == "clear") {
        TLeaveWindow* w = openWindow(app, {});
        if (!w->clean()) w->fresh(who);
    } else {
        return "err action is state, draw, sign, next, prev or clear";
    }
    return stateJson();
}

std::string says(const std::string& name, const KV& kv) {
    if (name == "open_leave") return name;
    const std::string action = get(kv, "action", "state");
    return action == "state" ? "" : "leave action=" + ww::clipText(action, 12) + (kv.count("who") ? " who=" + ww::clipText(get(kv, "who"), 24) : "");
}

// ---------------------------------------------------------------- the desk's day

bool g_look = false;   // the desk has started and not yet looked whether something was left

void start(TWwdosApp&) {
    readIndex();
    const char* rs = std::getenv("WWDOS_RESTORE");
    g_look = !(rs && std::string(rs) == "0");
}

void tick(TWwdosApp& app) {
    if (g_window) g_window->keep("");
    if (!g_look) return;
    bool boot = false;   // the boot screen stays in front until somebody is there
    if (TView* first = TProgram::deskTop->first()) {
        TView* v = first;
        do {
            if (auto* w = dynamic_cast<TWindow*>(v)) boot = boot || life::isBootWindow(w);
            v = v->next;
        } while (v != first);
    }
    if (boot) return;
    g_look = false;
    if (g_window || g_sheets.empty() || (g_rev <= g_offered && !g_open)) return;
    resident::WhoScope asApp(resident::Who{"app", resident::Source::App});
    openWindow(app, {});
    g_offered = g_rev;
    writeIndex();
    resident::settle();
}

void stop(TWwdosApp&) {
    if (g_window) g_window->keep("");
    g_stopped = true;
}

const char* spawn(TWwdosApp& app, const KV& kv) {
    if (g_window) g_window->select();
    else openWindow(app, kv);
    return nullptr;
}
bool matches(TWindow* w) { return dynamic_cast<TLeaveWindow*>(w) != nullptr; }

}  // namespace

WW_DESK_FEATURE(leave) {
    f.commands = {
        {"open_leave", "Open \"Left for you\": a 40x12 sheet holding one drawing for whoever sits down next; it survives a restart (optional x, y)", false},
        {"leave", "The drawing left on the desk. action=state (default: who, when, lines, id), draw (a clean sheet on top; optional who=, text= of ASCII lines, x, y, fg, bg), "
                  "sign who= (it is finished), prev or next (page through the last 16), clear. Draw on it with paint_cell, paint_text, paint_grid, paint_line and paint_rect using its id; "
                  "marks on a finished sheet go on a copy, so nobody's drawing is lost", false},
    };
    f.exec = exec;
    f.says = says;
    f.windowTypes = {{"leave", spawn, matches, nullptr, kCols + 2, kRows + kBar + 2}};
    f.menu = {{"~L~eft for you", "open_leave"}};
    f.start = start;
    f.tick = tick;
    f.stop = stop;
}
