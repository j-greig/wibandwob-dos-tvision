// What the desk will be, before it is (docs/desk-ahead.md).
//
//   open_ahead [s= x= y= w= h=]           a pane that shows its own patch of the desk as it will be s seconds from now
//   ahead_turn [id=] s=|by=               how far it looks
//   ahead_state                           the panes, the copies that run for them, and what is planned
//   desk_ahead [ms= line= file=]          the whole desk ms from now, as text or cells; line= first runs a command there,
//                                         which is a way to try a command and leave no trace of it
//   desk_ahead ask= [until= ms= every=]    when the answer to a command will be another one, or have a word in it
//   later ms= line=                       runs a command when the desk's clock gets there; later clear=1 forgets them all
//
// The process forks. The copy has every window, sprite, timer and die that the desk has; its clock is stopped and then
// run ahead with the terminal, the sockets and the files taken away from it, so nothing it does is seen, heard or kept.
// It stays ahead by moving on when the desk does. When somebody does something, that copy's future is no longer going to
// happen: it is thrown away and another is made.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TScreen
#define Uses_TKeys
#define Uses_TText
#define Uses_TEvent
#include "desk_clock.h"
#include "art_view.h"

#include "command_params.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_sprites.h"
#include "ega_theme.h"
#include "resident_teach.h"
#include "screen_text.h"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstring>
#include <memory>
#include <set>
#include <sstream>
#include <type_traits>

#include <fcntl.h>
#include <poll.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

using KV = std::map<std::string, std::string>;
using Real = std::chrono::steady_clock;
static_assert(std::is_trivially_copyable<TScreenCell>::value, "a copy hands its screen over as bytes");

const int kMostS = 120, kMostCopies = 4;
// A copy is made of one thread. If another one held a lock at that moment (a terminal in mid-word), the lock is never
// given back in the copy and it stands still for ever. So nobody waits long, and another copy is made.
const int kPatienceMs = 1000;       // and an eighth of the time it was asked to live through
const int kTries = 3;
const int kAgainMs = 200;           // a desk where much is done does not make a new copy for each of it
const int kFreshMs = 10000;         // terminals and other desks go their own way, so a copy is not kept for ever

bool g_copy = false;                // this process is a copy
void answer(TWwdosApp& app);        // in a copy: what it has to say each time it stops
double nowMs() { return std::chrono::duration<double, std::milli>(ww::Clock::now().time_since_epoch()).count(); }
double realMs() { return std::chrono::duration<double, std::milli>(Real::now().time_since_epoch()).count(); }

// ---------------------------------------------------------------- what is planned

struct Plan { double at; std::string line; resident::Who who; };
std::vector<Plan> g_plans;
const size_t kMostPlans = 20000;    // a film plans each move of a mouth
bool g_planned = false;             // the command that runs now was planned: every copy knew of it, so its future still holds

struct Refusal { double at; std::string line, said; };
std::vector<Refusal> g_refused;     // nobody reads the answer to a planned command when it is given, so the last few are kept
const size_t kKept = 8;

void runPlans(TWwdosApp& app) {
    for (size_t i = 0; i < g_plans.size();) {
        if (g_plans[i].at > nowMs() + 1e-3) { ++i; continue; }
        const Plan p = g_plans[i];
        g_plans.erase(g_plans.begin() + (long)i);
        std::string name;
        const KV words = ww::commandWords(p.line, name);
        g_planned = true;
        const std::string said = ww::deskRunAs(app, name, words, p.who);
        g_planned = false;
        if (said.compare(0, 3, "err") == 0 || said.compare(0, 8, "{\"error\"") == 0) {
            if (g_refused.size() == kKept) g_refused.erase(g_refused.begin());
            g_refused.push_back({nowMs(), p.line, said});
        }
        i = 0;                                  // it may have planned more
    }
}

// ---------------------------------------------------------------- a copy of the desk

struct Ask { double ms; };                      // go on by so much, then show
struct Answer { int w, h; };

class Copy {
public:
    Copy(TWwdosApp& app, void (*first)(TWwdosApp&)) : w(TScreen::screenWidth), h(TScreen::screenHeight), at(nowMs()), born(realMs()) {
        bytes = (size_t)w * h * sizeof(TScreenCell);
        void* m = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
        if (m == MAP_FAILED) return;
        cells = (TScreenCell*)m;
        int s[2];
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, s) != 0) return;
        for (int f : s) fcntl(f, F_SETFD, FD_CLOEXEC);
        std::fflush(nullptr);                   // or the copy would hold the same unwritten words
        ww::clockHold(true);
        pid = ::fork();
        ww::clockHold(false);
        if (pid == 0) live(app, s[1], first);
        close(s[1]);
        if (pid < 0) { close(s[0]); pid = 0; return; }
        line = s[0];
        fcntl(line, F_SETFL, O_NONBLOCK);
    }
    ~Copy() {
        end();
        if (cells) munmap(cells, bytes);
    }
    Copy(const Copy&) = delete;
    Copy& operator=(const Copy&) = delete;

    bool good() const { return pid > 0; }
    bool waiting() const { return asked > 0; }
    bool fits() const { return w == TScreen::screenWidth && h == TScreen::screenHeight; }
    double age() const { return realMs() - born; }

    // Have it go on until it is at this moment of the desk's clock.
    void go(double until) {
        if (!good() || waiting()) return;
        const Ask a = {std::max(0.0, until - at)};
        if (shown && a.ms < 1e-3) return;
        at += a.ms;
        patience = kPatienceMs + (int)(a.ms / 8);
        if (write(line, &a, sizeof a) != (ssize_t)sizeof a) { end(); return; }
        asked = realMs();
    }
    // True when a new picture has come. wait: stay until it has.
    bool look(bool wait) {
        if (!waiting()) return false;
        Answer r;
        struct pollfd p = {line, POLLIN, 0};
        int n;
        do n = poll(&p, 1, wait ? patience : 0); while (n < 0 && errno == EINTR);
        if (n == 0 && !wait && realMs() - asked < patience) return false;
        asked = 0;
        if (n <= 0 || read(line, &r, sizeof r) != (ssize_t)sizeof r || r.w != w || r.h != h) { end(); return false; }
        return shown = true;
    }

    const int w, h;
    double at;                      // the moment it shows, on the desk's clock
    TScreenCell* cells = nullptr;
    bool shown = false;

private:
    void end() {
        if (pid > 0) { kill(pid, SIGKILL); int s; while (waitpid(pid, &s, 0) < 0 && errno == EINTR) {} }
        if (line >= 0) close(line);
        pid = 0;
        line = -1;
        asked = 0;
    }

    [[noreturn]] void live(TWwdosApp& app, int mine, void (*first)(TWwdosApp&)) {
        g_copy = true;
        // Every way out is closed: what was open now leads nowhere (reads find nothing yet, writes go nowhere), and
        // nothing can be opened, so no file, program, sound or message comes from a future.
        int nowhere[2];
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, nowhere) != 0) _exit(1);
        const int null = open("/dev/null", O_RDWR);
        for (int f : nowhere) fcntl(f, F_SETFL, O_NONBLOCK);
        const int most = (int)std::min<long>(sysconf(_SC_OPEN_MAX), 4096);
        for (int f = 0; f < most; ++f) {
            if (f == mine || f == nowhere[0] || f == nowhere[1] || f == null || fcntl(f, F_GETFD) < 0) continue;
            dup2(f < 3 ? null : nowhere[0], f);
        }
        const struct rlimit none = {0, 0};
        setrlimit(RLIMIT_CORE, &none);
        setrlimit(RLIMIT_NOFILE, &none);
        for (int s : {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGTERM, SIGHUP, SIGINT, SIGQUIT}) std::signal(s, SIG_DFL);
        ww::clockStop();
        first(app);
        for (Ask a; read(mine, &a, sizeof a) == (ssize_t)sizeof a;) {
            if (a.ms > 0) ww::clockRun(app, a.ms);
            answer(app);
            ww::featuresScreenShow();
            const bool same = fits();
            if (same) std::memcpy((void*)cells, (const void*)TScreen::screenBuffer, bytes);
            ww::featuresScreenLift();
            const Answer r = {same ? w : 0, same ? h : 0};
            if (write(mine, &r, sizeof r) != (ssize_t)sizeof r) break;
        }
        _exit(0);
    }

    pid_t pid = 0;
    int line = -1;
    int patience = kPatienceMs;
    size_t bytes = 0;
    double born, asked = 0;
};

std::map<int, std::unique_ptr<Copy>> g_copies;      // by how many seconds ahead
std::set<int> g_stale;                              // of those: somebody did something since the copy was made
bool g_changed = false;                             // the same, not yet told to each

// ---------------------------------------------------------------- the panes

class TAheadView;
std::vector<TAheadView*> g_panes;

std::string seconds(int s) { return "in " + std::to_string(s) + (s == 1 ? " second" : " seconds"); }

class TAheadView : public TArtView {
public:
    TAheadView(const TRect& r, int s) : TArtView(r, "ahead", 0), ahead(s) { eventMask |= evMouse; g_panes.push_back(this); }
    ~TAheadView() override { g_panes.erase(std::find(g_panes.begin(), g_panes.end(), this)); }
    void turn(int s);

    void draw() override {
        const auto c = g_copies.find(ahead);
        const bool seen = c != g_copies.end() && c->second->shown && c->second->fits();
        const TPoint o = makeGlobal({0, 0});
        std::vector<TScreenCell> row((size_t)std::max(1, (int)size.x));
        TScreenCell none;
        TText::drawStr(TSpan<TScreenCell>(&none, 1), 0, "·", 0, TColorAttr(TColorBIOS(8), TColorBIOS(0)));
        TScreenCell blank = none;
        TText::drawStr(TSpan<TScreenCell>(&blank, 1), 0, " ", 0, TColorAttr(TColorBIOS(7), TColorBIOS(0)));
        for (int y = 0; y < size.y; ++y) {
            for (int x = 0; x < size.x; ++x) {
                const int gx = o.x + x, gy = o.y + y;
                const bool on = seen && gx >= 0 && gy >= 0 && gx < c->second->w && gy < c->second->h;
                row[x] = on ? c->second->cells[(size_t)gy * c->second->w + gx] : none;
                // half of a wide letter at an edge of the pane is no letter
                if (on && ink >= 0) row[x].attribute = TColorAttr(TColorBIOS(ink & 15), TColorBIOS(0));
                if ((x == 0 && row[x].character.isWideCharTrail()) || (x == size.x - 1 && row[x].character.isWide())) { blank.attribute = row[x].attribute; row[x] = blank; }
            }
            writeBuf(0, y, size.x, 1, row.data());
        }
    }
    bool press(const KeyDownEvent& k) override {
        if (k.keyCode == kbLeft || k.keyCode == kbRight) turn(ahead + (k.keyCode == kbLeft ? -1 : 1));
        else if (k.keyCode == kbPgUp || k.keyCode == kbPgDn) turn(ahead + (k.keyCode == kbPgUp ? -10 : 10));
        else return false;
        return true;
    }
    void handleEvent(TEvent& ev) override {
        TArtView::handleEvent(ev);
        if (ev.what != evMouseWheel) return;
        turn(ahead + (ev.mouse.wheel == mwUp || ev.mouse.wheel == mwLeft ? -1 : 1));
        clearEvent(ev);
    }
    std::string describeState() const override { return "this patch of the desk as it will be " + seconds(ahead); }

    int ahead;
    int ink = -1;                   // the future in one colour on black; -1: as it will be
    int hold = 0;                   // ms that one future is shown at least, before another takes its place
};

class TAheadWindow : public TTileWindow, public ww::AnyColour {
public:
    WW_COLOUR_PALETTE_OVERRIDE
    TAheadWindow(const TRect& r, int s) : TWindowInit(&TWindow::initFrame), TTileWindow(r, seconds(s).c_str()) { insert(view = new TAheadView(inside(), s)); }
    void sizeLimits(TPoint& lo, TPoint& hi) override { TWindow::sizeLimits(lo, hi); lo = TPoint{8, 3}; }
    TAheadView* view;
};

void TAheadView::turn(int s) {
    ahead = std::max(1, std::min(kMostS, s));
    if (auto* w = dynamic_cast<TAheadWindow*>(owner)) w->setTitle(seconds(ahead));
    drawView();
}

TAheadWindow* pane(TWindow* w) { return dynamic_cast<TAheadWindow*>(w); }
void hideOne(TView* v, void*) { if (dynamic_cast<TAheadWindow*>(v)) v->hide(); }
void hidePanes(TWwdosApp&) { TProgram::deskTop->forEach(hideOne, nullptr); }     // so a pane sees what is under it

void show(int s) { for (auto* v : g_panes) if (v->ahead == s) v->drawView(); }

// A copy for each distance that a pane looks, and none besides.
void follow(TWwdosApp& app, bool stepped) {
    if (g_copy || (g_panes.empty() && g_copies.empty())) return;
    std::vector<int> want;
    for (auto* v : g_panes) if (std::find(want.begin(), want.end(), v->ahead) == want.end() && (int)want.size() < kMostCopies) want.push_back(v->ahead);
    for (auto i = g_copies.begin(); i != g_copies.end();) i = std::find(want.begin(), want.end(), i->first) == want.end() ? g_copies.erase(i) : std::next(i);
    static std::map<int, std::unique_ptr<Copy>> next;       // on a live desk the old picture stays up until the new one is there
    static std::map<int, double> since;                     // when each distance got the future it shows
    static double last = 0;
    const bool due = stepped || realMs() - last > kAgainMs;
    if (g_changed && due) { g_changed = false; last = realMs(); for (int s : want) g_stale.insert(s); }
    for (int s : want) {
        int hold = 0;
        for (auto* v : g_panes) if (v->ahead == s) hold = std::max(hold, v->hold);
        const bool anew = g_stale.count(s) && (!hold || nowMs() - since[s] >= hold);
        if (anew || !g_copies.count(s)) { g_stale.erase(s); since[s] = nowMs(); }
        auto& c = g_copies[s];
        auto& n = next[s];
        const bool old = c && ((!stepped && c->age() > kFreshMs) || !c->fits() || !c->good());
        if (!c) c.reset(new Copy(app, hidePanes));
        else if (stepped && (anew || old || n)) { n.reset(); c.reset(); c.reset(new Copy(app, hidePanes)); }
        else if (anew || (old && !n && c->age() > kAgainMs)) n.reset(new Copy(app, hidePanes));
        const double until = nowMs() + s * 1000.0;
        if (n) {
            n->go(until);
            if (n->look(false)) { c = std::move(n); show(s); }
            else if (!n->good()) n.reset();
        }
        if (stepped) c->look(true);             // it may still be on its way to an earlier moment
        c->go(until);
        if (c->look(stepped)) show(s);
        for (int i = 1; stepped && !c->good() && i < kTries; ++i) {
            c.reset(new Copy(app, hidePanes));
            c->go(until);
            if (c->look(true)) show(s);
        }
    }
    for (auto i = next.begin(); i != next.end();) i = std::find(want.begin(), want.end(), i->first) == want.end() ? next.erase(i) : std::next(i);
}

// ---------------------------------------------------------------- commands

const char* dress(TAheadView* v, const Params& p) {
    const int ink = p.num("ink", v->ink), hold = p.num("hold", v->hold);
    if (ink < -1 || ink > 15) return "err ink is a colour from 0 to 15, or -1 for the colours it will have";
    if (hold < 0 || hold > 60000) return "err hold goes from 0 to 60000 ms";
    v->ink = ink;
    v->hold = hold;
    return nullptr;
}

const char* spawn(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    const int s = p.num("s", 10);
    if (s < 1 || s > kMostS) return "err s goes from 1 to 120 seconds";
    TRect r;
    if (!p.bounds(r)) { const TPoint d = TProgram::deskTop->size; r = TRect(d.x / 2 - 24, d.y / 2 - 9, d.x / 2 + 24, d.y / 2 + 9); }
    auto* w = new TAheadWindow(r, s);
    if (const char* err = dress(w->view, p)) { TObject::destroy(w); return err; }
    ww::deskInsert(app, w);
    return nullptr;
}

std::string turn(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    TAheadWindow* w = nullptr;
    if (!p.str("id").empty()) w = pane(ww::deskFind(app, p.str("id")));
    else if (!g_panes.empty()) w = pane(static_cast<TWindow*>(g_panes.back()->owner));
    if (!w) return "err no pane that looks ahead";
    const int s = p.num("s", w->view->ahead) + p.num("by", 0);
    if (s < 1 || s > kMostS) return "err s goes from 1 to 120 seconds";
    if (const char* err = dress(w->view, p)) return err;
    w->view->turn(s);
    return "ok";
}

std::string state(TWwdosApp& app) {
    std::ostringstream o;
    const char* comma = "";
    o << "{\"panes\":[";
    for (auto* v : g_panes) { o << comma << "{\"id\":" << json_quote(ww::deskIdOf(app, static_cast<TWindow*>(v->owner))) << ",\"s\":" << v->ahead << "}"; comma = ","; }
    comma = "";
    o << "],\"copies\":[";
    for (auto& c : g_copies) { o << comma << "{\"s\":" << c.first << ",\"ahead_ms\":" << (long)(c.second->at - nowMs() + 0.5) << ",\"shown\":" << (c.second->shown ? "true" : "false") << "}"; comma = ","; }
    comma = "";
    o << "],\"planned\":[";
    for (auto& p : g_plans) { o << comma << "{\"ms\":" << (long)(p.at - nowMs() + 0.5) << ",\"line\":" << json_quote(p.line) << ",\"by\":" << json_quote(p.who.actor) << "}"; comma = ","; }
    comma = "";
    o << "],\"refused\":[";
    for (auto& r : g_refused) { o << comma << "{\"ago_ms\":" << (long)(nowMs() - r.at + 0.5) << ",\"line\":" << json_quote(r.line) << ",\"said\":" << json_quote(r.said) << "}"; comma = ","; }
    o << "]}";
    return o.str();
}

std::string g_try;                      // the line a copy runs before it goes on
resident::Who g_tryAs;
char* g_said = nullptr;                 // what the desk answered there; shared
const size_t kSaid = 4096;

std::string g_ask;                      // the line it runs again each time it stops

void runThere(TWwdosApp& app, const std::string& line) {
    if (line.empty()) return;
    std::string name;
    const KV words = ww::commandWords(line, name);
    std::snprintf(g_said, kSaid, "%s", ww::deskRunAs(app, name, words, g_tryAs).c_str());
}
void tryLine(TWwdosApp& app) { runThere(app, g_try); }
void answer(TWwdosApp& app) { runThere(app, g_ask); }

// When will the answer to ask= be another one, or have until= in it? Looks every so many ms, as far as ms.
std::string whenChanged(TWwdosApp& app, const std::string& until, int ms, int every) {
    for (int i = 0; i < kTries; ++i) {
        Copy copy(app, tryLine);
        const double start = nowMs();
        std::string first;
        for (int at = 0;; at = std::min(ms, at + every)) {
            copy.go(start + at);
            if (!copy.look(true)) break;
            const std::string said = g_said;
            if (at == 0) first = said;
            const bool there = until.empty() ? said != first : said.find(until) != std::string::npos;
            if (there || at == ms) {
                std::ostringstream o;
                o << "{\"ok\":true,\"changes\":" << (there ? "true" : "false") << ",\"ms\":" << at << ",\"now\":" << json_quote(first) << ",\"then\":" << json_quote(said) << "}";
                return o.str();
            }
        }
    }
    return "err the copy did not get there";
}

std::string ahead(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    const int ms = p.num("ms", 1000);
    if (g_copy) return "err this is already a copy of the desk";
    if (ms < 0 || ms > kMostS * 1000) return "err ms goes from 0 to 120000";
    g_try = p.str("line");
    g_ask.clear();
    g_tryAs = resident::currentWho();
    if (!g_said) {
        void* m = mmap(nullptr, kSaid, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
        if (m == MAP_FAILED) return "err no memory for a copy";
        g_said = (char*)m;
    }
    if (p.has("ask")) {
        const int every = p.num("every", 100);
        if (every < 20) return "err every is 20 ms or more";
        g_ask = p.str("ask");
        const std::string said = g_ask.empty() ? "err ask is a command, such as get_state" : whenChanged(app, p.str("until"), p.has("ms") ? ms : 30000, every);
        g_ask.clear();
        return said;
    }
    std::unique_ptr<Copy> made;
    for (int i = 0; i < kTries && !(made && made->shown); ++i) {
        g_said[0] = 0;
        made.reset(new Copy(app, tryLine));
        made->go(nowMs() + ms);
        made->look(true);
    }
    if (!made->shown) return "err the copy did not get there";
    const Copy& c = *made;
    std::ostringstream o;
    o << "{\"ok\":true,\"ms\":" << ms;
    if (!g_try.empty()) o << ",\"said\":" << json_quote(g_said);
    const std::string file = p.str("file");
    if (!file.empty()) {
        // desk_frame reads the screen: lend it the copy's for a moment
        std::vector<TScreenCell> mine(TScreen::screenBuffer, TScreen::screenBuffer + (size_t)c.w * c.h);
        std::memcpy((void*)TScreen::screenBuffer, (const void*)c.cells, mine.size() * sizeof(TScreenCell));
        const std::string said = ww::deskRun(app, "desk_frame", {{"file", file}, {"bare", "1"}});
        std::memcpy((void*)TScreen::screenBuffer, (const void*)mine.data(), mine.size() * sizeof(TScreenCell));
        if (said.compare(0, 3, "err") == 0) return said;
    } else {
        o << ",\"rows\":[";
        for (int y = 0; y < c.h; ++y) {
            std::string s;
            for (int x = 0; x < c.w; ++x) if (!c.cells[(size_t)y * c.w + x].character.isWideCharTrail()) s += ww::cellText(c.cells[(size_t)y * c.w + x]);
            while (!s.empty() && s.back() == ' ') s.pop_back();
            o << (y ? "," : "") << json_quote(s);
        }
        o << "]";
    }
    o << "}";
    return o.str();
}

std::string later(const KV& kv) {
    const Params p(kv);
    if (p.num("clear", 0)) { g_plans.clear(); g_refused.clear(); return "ok"; }
    const std::string line = p.str("line");
    const int ms = p.num("ms", -1);
    if (line.empty()) return "err missing line";
    if (ms < 0 || ms > 86400000) return "err ms goes from 0 to 86400000 (a day)";
    std::string name;
    ww::commandWords(line, name);
    const auto known = resident::allCommandNames();
    if (std::find(known.begin(), known.end(), name) == known.end()) return resident::unknownCommand(name);
    if (g_plans.size() >= kMostPlans) return "err " + std::to_string(kMostPlans) + " things are planned already";
    g_plans.push_back({nowMs() + ms, line, resident::currentWho()});
    return "ok";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    if (name == "open_ahead") { const char* err = spawn(app, kv); return err ? err : "ok"; }
    if (name == "ahead_turn") return turn(app, kv);
    if (name == "ahead_state") return state(app);
    if (name == "desk_ahead") return ahead(app, kv);
    if (name == "later") return later(kv);
    *handled = false;
    return "";
}

void commandRan(const std::string& name, const KV&, const resident::Who&, const std::string&) {
    if (name != "desk_step" && name != "desk_ahead" && !g_planned) g_changed = true;
}

void tick(TWwdosApp& app) {
    runPlans(app);
    if (!ww::clockStepping()) follow(app, false);
}

// A key or a click may change what is to come. A mouse that only passes does not.
void afterEvent(TWwdosApp&, TEvent& e) { if (e.what & (evKeyDown | evMouseDown | evMouseUp | evMouseWheel)) g_changed = true; }

KV keep(TWindow* w) { return pane(w) ? KV{{"s", std::to_string(pane(w)->view->ahead)}, {"ink", std::to_string(pane(w)->view->ink)}, {"hold", std::to_string(pane(w)->view->hold)}} : KV{}; }

}  // namespace

WW_DESK_FEATURE(desk_ahead) {
    f.commands = {
        {"open_ahead", "A pane that shows its own patch of the desk as it will be s= seconds from now (10; 1 to 120), worked out by a copy of the desk that runs ahead: [x= y= w= h=] ink=8 (the future in one colour on black, so it is not taken for now) hold=800 (one future stays at least so many ms before another replaces it)", false},
        {"ahead_turn", "How far a pane looks ahead: id= (the newest) s= or by=, also ink= hold=", false},
        {"ahead_state", "The panes that look ahead, the copies that run for them, the commands planned with later, and the last eight of those that were refused, with the answer", false},
        {"desk_ahead", "The whole desk as it will be ms= (1000) from now, as rows of text, or as cells in file=; line=<any command> runs that on the copy first, so a command can be tried without doing it; ask=<any command> [until=TEXT every=100] says in how many ms its answer will be another one, or have TEXT in it", false},
        {"later", "Run line=<any command> when the desk's clock is ms= further on; clear=1 forgets all that is planned", false},
    };
    f.exec = exec;
    f.tick = tick;
    f.afterEvent = afterEvent;
    f.keep = keep;
    f.start = [](TWwdosApp&) { ww::afterStep = [](TWwdosApp& app) { follow(app, true); }; resident::onCommandRan(commandRan);
                               sprites::covers = [](TWindow* w) { return pane(w) != nullptr; }; };
    f.stop = [](TWwdosApp&) { g_copies.clear(); };
    f.menu = {{"Ten seconds from now", "open_ahead"}};
    f.windowTypes = {{"ahead", spawn, [](TWindow* w) { return pane(w) != nullptr; }, nullptr, 50, 20}};
}
