// Pass the kitchen on the desk (removals.h, docs/removals.md). removals/house.cpp knows where every room is and what is said;
// here each room is a window of the desktop, the weather behind them is its floor, and what somebody says is a small window.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TBackground
#define Uses_TWindow
#define Uses_TFrame
#define Uses_TEvent
#include "desk_clock.h"
#include "removals.h"
#include "ask.h"
#include "cell_canvas.h"
#include "command_params.h"
#include "describe.h"
#include "desk_feature.h"
#include "removals/house.h"
#include "resident_life.h"
#include "shelf.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <fstream>
#include <memory>
#include <sstream>

namespace removals {

void (*heardOutside)(const std::string& what) = nullptr;

namespace {

using Clock = ww::Clock;
const double kStep = 1. / 25;

class TRoomWindow;
class TSaysWindow;
struct State {
    std::unique_ptr<House> house;
    std::vector<TRoomWindow*> windows;          // one for each room, in the house's order
    std::vector<TSaysWindow*> says, overs;
    std::vector<TScreenCell> floor;
    std::vector<int> z;
    int W {0}, H {0}, beat {0};
    double due {0}, saved {0};
    bool closing {false}, own {false};          // own: its clock was set by hand
    Clock::time_point last;
} g;

void tell(const std::string& s) { if (heardOutside) heardOutside(s); }
std::string keepAt() { return life::home() + "/REMOVALS.TXT"; }

void copy(const Cell* from, TScreenCell* to, int n) {
    char b[5];
    static const TColor ink[16] = {TColor(ww::egaRGB(0)), TColor(ww::egaRGB(1)), TColor(ww::egaRGB(2)), TColor(ww::egaRGB(3)), TColor(ww::egaRGB(4)), TColor(ww::egaRGB(5)), TColor(ww::egaRGB(6)), TColor(ww::egaRGB(7)),
                                   TColor(ww::egaRGB(8)), TColor(ww::egaRGB(9)), TColor(ww::egaRGB(10)), TColor(ww::egaRGB(11)), TColor(ww::egaRGB(12)), TColor(ww::egaRGB(13)), TColor(ww::egaRGB(14)), TColor(ww::egaRGB(15))};
    for (int i = 0; i < n; ++i) {
        const char32_t c = from[i].ch;
        int k = 0;
        if (c < 0x80) b[k++] = (char) c;
        else if (c < 0x800) { b[k++] = (char) (0xC0 | c >> 6); b[k++] = (char) (0x80 | (c & 63)); }
        else { b[k++] = (char) (0xE0 | c >> 12); b[k++] = (char) (0x80 | (c >> 6 & 63)); b[k++] = (char) (0x80 | (c & 63)); }
        b[k] = 0;
        TText::drawStr(TSpan<TScreenCell>(&to[i], 1), 0, b, 0, TColorAttr(0));
        to[i].attribute = TColorAttr(ink[from[i].fg & 15], ink[from[i].bg & 15]);
    }
}

void shutRoom(TWindow* w);

// The whole of a window is one picture, frame and all, and it can be picked up anywhere.
class TPictureFrame : public TFrame {
public:
    explicit TPictureFrame(const TRect& r) : TFrame(r) {}
    Picture now;
    void draw() override {
        std::vector<TScreenCell> row(std::max<int>(size.x, 1));
        for (int y = 0; y < size.y; ++y) {
            if (y < now.H && now.W >= size.x) copy(&now.c[(size_t) y * now.W], row.data(), size.x);
            writeBuf(0, y, size.x, 1, row.data());
        }
    }
    void handleEvent(TEvent& event) override {
        if (event.what == evMouseDown && ((TWindow*) owner)->flags & wfMove) {
            const TPoint at = makeLocal(event.mouse.where);
            if (at.y == 0 && at.x >= 2 && at.x <= 4) { shutRoom((TWindow*) owner); clearEvent(event); return; }
            TRect limits = owner->owner->getExtent();
            owner->dragView(event, dmDragMove, limits, owner->size, owner->size);
            clearEvent(event);
        }
        else TFrame::handleEvent(event);
    }
};
TFrame* pictureFrame(TRect r) { return new TPictureFrame(r); }

class TPlainWindow : public TWindow {
public:
    TPlainWindow(const TRect& r, const std::string& title) : TWindowInit(&pictureFrame), TWindow(r, title.c_str(), wnNoNumber) {
        flags = 0;
        options &= ~(ofSelectable | ofTileable);
        setState(sfShadow, False);
    }
    void show(Picture&& p) { auto* f = (TPictureFrame*) frame; f->now = std::move(p); f->drawView(); }
    void sizeLimits(TPoint& min, TPoint& max) override { min.x = min.y = 1; max.x = max.y = 400; }
};

class TRoomWindow : public TPlainWindow, public ww::Describable {
public:
    TRoomWindow(const TRect& r, int room) : TWindowInit(&pictureFrame), TPlainWindow(r, g.house->rooms[room].kind->title), room(room) { flags = wfMove; dragMode = 0; }
    ~TRoomWindow() override { if (room < (int) g.windows.size() && g.windows[room] == this) g.windows[room] = nullptr; }
    const int room;
    std::string describeState() const override {
        const House& h = *g.house;
        const Room& r = h.rooms[room];
        std::ostringstream o;
        o << "a room of the house, " << (r.hand == 1 ? "being carried by Wib" : r.hand == 2 ? "being carried by Wob" : r.floor ? "on floor " + std::to_string(r.floor) : "on the ground");
        static const char* const names[] = {"Wib", "Wob", "Scramble", "Niff", "Bartholomew", "the mech", "a wibbler", "a wibbler"};
        for (int w = 0; w < kEverybody; ++w) if (h.who[w].room == room) o << ", " << names[w] << (h.who[w].asleep ? " asleep in it" : " in it");
        for (int s = 0; s < 2; ++s) if (r.door[s] > 1) o << ", open on the " << (s ? "right" : "left");
        return o.str();
    }
};

class TSaysWindow : public TPlainWindow, public ww::Describable {
public:
    TSaysWindow(const TRect& r, const Speech& s) : TWindowInit(&pictureFrame), TPlainWindow(r, s.title), who(s.who), text(s.text) {}
    ~TSaysWindow() override { for (auto* list : {&g.says, &g.overs}) for (auto*& w : *list) if (w == this) w = nullptr; }
    const int who;
    const std::string text;
    std::string describeState() const override { return who < 0 ? "a menu, a box or the pointer of the house" : "what somebody in the house is saying"; }
    bool describeText(std::vector<std::string>& out) const override { out.push_back(text); return true; }
};

void shutRoom(TWindow* w) { for (size_t i = 0; i < g.windows.size(); ++i) if (g.windows[i] == w) g.house->shutBy((int) i); }

// ---------------------------------------------------------------- the desk

void floorNow() {
    Picture p(g.W, g.H);
    g.house->outside(p);
    g.floor.resize(p.c.size());
    copy(p.c.data(), g.floor.data(), (int) p.c.size());
    if (TProgram::deskTop->background) TProgram::deskTop->background->drawView();
}

void show() {
    House& h = *g.house;
    TDeskTop* desk = TProgram::deskTop;
    if (g.beat++ % 3 == 0) floorNow();
    desk->lock();
    for (size_t i = 0; i < g.windows.size(); ++i) {
        TRoomWindow* w = g.windows[i];
        Room& r = h.rooms[i];
        if (r.shut == !!(w->state & sfVisible)) { if (r.shut) w->hide(); else w->TView::show(); }
        if (r.shut) continue;
        const int tall = std::max(1, (int) std::lround(r.H() * r.down));
        const bool sized = w->size.y != tall;
        if (sized) { TRect b = w->getBounds(); b.b.y = b.a.y + tall; w->locate(b); }
        if ((r.hand && tall > 1) != !!(w->state & sfShadow)) w->setState(sfShadow, r.hand && tall > 1);
        if (g.z[i] != r.z) { g.z[i] = r.z; if (w != desk->first()) w->makeFirst(); }
        const int x = (int) std::lround(r.x), y = (int) std::lround(r.y);
        if (!(w->state & sfDragging) && (w->origin.x != x || w->origin.y != y)) w->moveTo(x, y);
        // The dark, empty and still ones are drawn less often.
        if (sized || r.hand || (int) i == h.active || (g.beat + i) % (h.who[kWib].room == (int) i || h.who[kWob].room == (int) i ? 2 : 4) == 0) w->show(h.draw((int) i));
    }
    for (size_t k = 0; k < g.says.size(); ++k) {
        bool still = false;
        for (const Speech& s : h.said) still = still || (g.says[k] && g.says[k]->who == s.who && g.says[k]->text == s.text);
        if (!still) { TSaysWindow* w = g.says[k]; g.says.erase(g.says.begin() + k--); if (w) { desk->remove(w); TObject::destroy(w); } }
    }
    for (const Speech& s : h.said) if (s.who == removals::kDonkey || h.who[s.who].room >= 0) {
        TSaysWindow* w = nullptr;
        for (auto* q : g.says) if (q->who == s.who && q->text == s.text) w = q;
        Picture p = h.bubble(s);
        int x, y;
        h.bubblePlace(s, x, y);
        if (!w) { w = new TSaysWindow(TRect(x, y, x + p.W, y + p.H), s); g.says.push_back(w); desk->insert(w); }
        if (w->origin.x != x || w->origin.y != y) w->moveTo(x, y);
        w->show(std::move(p));
    }
    // The menu, the dialog and the pointer, above all of it.
    const auto overs = h.overs();
    while (g.overs.size() > overs.size()) { TSaysWindow* w = g.overs.back(); g.overs.pop_back(); if (w) { desk->remove(w); TObject::destroy(w); } }
    if (!overs.empty() && !(g.overs.size() == overs.size() && desk->first() == g.overs.back())) g.overs.resize(overs.size(), nullptr);
    for (size_t k = 0; k < overs.size(); ++k) {
        const Over& o = overs[k];
        TSaysWindow*& w = g.overs[k];
        TRect b(o.x, o.y, o.x + o.p.W, o.y + o.p.H);
        if (!w) { w = new TSaysWindow(b, {-1, "", "pointer", 0, 0, false}); desk->insert(w); if (o.p.H > 1) w->setState(sfShadow, True); }
        else if (desk->first() != g.overs.back() && w != desk->first()) w->makeFirst();
        if (w->getBounds() != b) w->locate(b);
        w->show(Picture(o.p));
    }
    desk->unlock();
}

void keepIt() { if (g.house && !g.own) ww::writeWhole(keepAt(), g.house->state() + "\n"); }

void turn(TWwdosApp& app, bool to, unsigned seed, double at, double pace) {
    TDeskTop* desk = TProgram::deskTop;
    if (g.house) {
        keepIt();
        g.closing = true;
        for (auto* w : g.says) if (w) { desk->remove(w); TObject::destroy(w); }
        g.says.clear();
        for (auto* w : g.overs) if (w) { desk->remove(w); TObject::destroy(w); }
        g.overs.clear();
        for (auto* w : std::vector<TRoomWindow*>(g.windows)) if (w) w->close();
        g.windows.clear();
        g.house.reset();
        g.closing = false;
        if (desk->background) desk->background->drawView();
    }
    if (!to) return;
    g.house = std::make_unique<House>();
    House& h = *g.house;
    g.own = at > 0;
    h.heard = tell;
    h.understand = [](const std::string& line) {        // the desk's own model reads the sentence (ask.h)
        const auto p = ask::plan(line).program();
        const size_t a = p.find("title \" "), b = p.find("title \" ", a == std::string::npos ? a : a + 8);
        if (p.compare(0, 6, "layout") || b == std::string::npos) return std::pair<std::string, std::string>();
        auto word = [&](size_t i) { i += 8; return p.substr(i, p.find(' ', i) - i); };
        return std::pair<std::string, std::string>(word(a), word(b));
    };
    h.setTime(at > 0 ? at : ww::wallSeconds(), pace);
    g.W = desk->size.x; g.H = desk->size.y;
    h.begin(g.W, g.H, seed);
    if (!g.own) { std::ifstream in(keepAt()); std::string s; if (std::getline(in, s)) h.restore(s); }
    g.windows.assign(h.rooms.size(), nullptr);
    g.z.assign(h.rooms.size(), 0);
    for (size_t i = 0; i < h.rooms.size(); ++i) {
        const Room& r = h.rooms[i];
        g.windows[i] = new TRoomWindow(TRect((int) r.x, (int) r.y, (int) r.x + r.W(), (int) r.y + r.H()), (int) i);
        ww::deskInsert(app, g.windows[i]);
        g.windows[i]->show(h.draw((int) i));
    }
    g.beat = 0; g.due = g.saved = 0;
    g.last = Clock::now();
    show();
    tell("shot wide");
}

void tick(TWwdosApp& app) {
    if (!g.house || !TProgram::deskTop) return;
    TDeskTop* desk = TProgram::deskTop;
    for (auto* w : g.windows) if (!w) { turn(app, false, 0, 0, 1); return; }      // somebody shut a room: the house is off
    if (desk->size.x != g.W || desk->size.y != g.H) { const double at = g.own ? g.house->now() : 0; turn(app, true, 1, at, 1); return; }
    House& h = *g.house;
    const auto now = Clock::now();
    const double gone = std::chrono::duration<double>(now - g.last).count();
    if (gone < kStep) return;
    g.last = now;
    if (gone > 5 && !g.own) h.setTime(ww::wallSeconds(), 1);   // the page was asleep
    g.due = std::min(.4, g.due + gone);
    for (size_t i = 0; i < g.windows.size(); ++i) {
        TRoomWindow* w = g.windows[i];
        if (w->state & sfDragging) h.hold((int) i, true, w->origin.x, w->origin.y);
        else if (h.rooms[i].hand == 3) h.drop((int) i, w->origin.x, w->origin.y);
    }
    for (; g.due >= kStep; g.due -= kStep) h.step(kStep);
    show();
    if ((g.saved += gone) > 20) { g.saved = 0; keepIt(); }
}

std::string exec(TWwdosApp& app, const std::string& name, const std::map<std::string, std::string>& kv, bool* handled) {
    *handled = name == "removals" || name.rfind("removals_", 0) == 0;
    if (!*handled) return "";
    auto num = [&](const char* k, double d) { auto i = kv.find(k); return i == kv.end() || i->second.empty() ? d : std::atof(i->second.c_str()); };
    auto str = [&](const char* k) { auto i = kv.find(k); return i == kv.end() ? std::string() : i->second; };
    if (name == "removals") turn(app, kv.count("on") ? num("on", 1) != 0 : !g.house, (unsigned) num("seed", (double) ((ww::clockSeeded() ? ww::dice() : (unsigned) std::time(nullptr)) % 100000)), num("at", 0), num("pace", 1));
    if (!g.house) return name == "removals" || name == "removals_state" ? "{\"on\":false}" : "err the house is off: removals on=1";
    House& h = *g.house;
    if (name == "removals" && num("open", 0)) h.formation("open");
    if (name == "removals_ask") {
        const std::string who = str("who");
        if (!h.ask(who == "wob" ? kWob : who == "scramble" ? kCat : kWib, str("room"))) {
            const int w = who == "wob" ? kWob : who == "scramble" ? kCat : kWib;
            const std::string name = w == kWob ? "wob" : w == kCat ? "scramble" : "wib";
            std::string rooms;
            for (const Room& r : h.rooms) rooms += " " + r.kind->name;
            const std::string size = std::to_string(h.W) + " x " + std::to_string(h.H);
            if (h.find(str("room")) < 0) return "err no such room in a house of " + size + ". It has:" + rooms + (h.rooms.size() < 8 ? ". A wider desk holds more of them" : "");
            if (h.who[w].room < 0) return "err " + name + " is not in the house: only" + rooms + " fit on a desk of " + size + ". Ask with who= somebody who is, or use a wider desk (docs/wide-desk.md)";
            if (h.who[w].room == h.find(str("room"))) return "err " + name + " is in the " + str("room") + " already";
            return "err a room is in the air: ask when it is down";
        }
    } else if (name == "removals_shape") { if (!h.formation(str("shape"))) return "err shape is dawn work lunch sunset supper night mirror us tall long gap, or open cascade flat close plug unplug on a wide desk, and nothing may be in the air"; }
    else if (name == "removals_keep") return h.state();
    else if (name == "removals_restore") { if (!h.restore(str("text"))) return "err not a house of this size"; }
    else if (name == "removals_pause") { h.pauseLow = num("low", h.pauseLow); h.pauseHigh = std::max(h.pauseLow, num("high", h.pauseHigh)); }
    std::string j = h.json();
    return "{\"on\":true," + j.substr(1);
}

}  // namespace

bool paint(int y, TScreenCell* row, int width) {
    if (!g.house || width != g.W || y < 0 || y >= g.H || g.floor.size() < (size_t) g.W * g.H) return false;
    std::copy_n(g.floor.begin() + (long) y * g.W, width, row);
    return true;
}

}  // namespace removals

WW_DESK_FEATURE(removals) {
    f.commands = {{"removals", "Pass the kitchen (docs/removals.md): a house where every room is a window and rooms are carried to whoever asks. on=1|0, open=1 to start from an empty desk, seed=, at=<seconds since 1970> pace= for tests and films", false},
                  {"removals_state", "Where every room is, who is where, what the camera should look at, and the day's count", false},
                  {"removals_ask", "Have a room brought: room=kitchen who=wib|wob|scramble", true},
                  {"removals_shape", "The whole house into a shape: shape=dawn|work|lunch|sunset|supper|night|mirror|us|tall|long|gap, or the desk's own moves: open|cascade|flat|close|plug|unplug", true},
                  {"removals_keep", "The plan of the house in one line, for removals_restore", false},
                  {"removals_restore", "Put every room where text= says", true},
                  {"removals_pause", "How long they sit still between asks: low= high= seconds", false}};
    f.exec = removals::exec;
    f.tick = removals::tick;
    f.stop = [](TWwdosApp&) { removals::keepIt(); };
    f.menu = {{"Pass the Kitchen", "removals open=1"}};
}
