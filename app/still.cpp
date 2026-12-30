// Stand still very fast (still.h, docs/still.md).
//
// Every cell of the floor keeps the number of the picture it shows. When a window comes over a cell it
// takes the number everybody is on the way to, and shows it when it is uncovered. When nine tenths of what can
// be seen is one picture, they are there, and the next picture is the one on the way.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TBackground
#define Uses_TWindow
#define Uses_TFrame
#include "desk_clock.h"
#include "still.h"
#include "glass.h"
#include "art_view.h"
#include "cell_canvas.h"

#include <chrono>
#include <cstdlib>
#include <memory>
#include <sstream>

namespace still {

void (*heard)(const std::string& what) = nullptr;

namespace {

using cells::Canvas;
using cells::length;
using Clock = ww::Clock;
const double kStep = 1. / 25;
const int kShut = 5, kHeld = 9, kOpen = 16;     // a blink, in steps: shut by, held until, open by
const double kWait = 9;                         // seconds with nothing going past before the bus comes

struct Cover { TWindow* w; TRect r; };
struct State {
    bool on {false}, self {true};
    bool folk = true, words = true;                 // whether the two and the cat are in the pictures, and what they say
    int W {0}, H {0}, next {1}, blink {-1};
    std::vector<int> cell;                      // the picture each cell shows
    std::vector<unsigned char> hid, was;        // covered now, and at the last look
    std::vector<Cover> covers;
    std::vector<std::unique_ptr<Canvas>> pictures;
    int changed {0}, changedAt {0};
    double idle {0}, due {0}, busAt {0}, busRate {30};
    int busWay {1};
    TWindow* bus {nullptr};
    Clock::time_point last;
    bool dirty {false};
} g;

void tell(const std::string& s) { if (heard) heard(s); }

// ---------------------------------------------------------------- the pictures

enum Place { kField, kDusk, kTown, kBeach, kSea, kSnow, kDesert, kKitchen, kMoon };
struct Land { const char* name; int sky, ground, skyInk, groundInk; const char* above; const char* below; };
const Land kLands[] = {
    {"field", 11, 2, 15, 10, "", "\"',"},   {"dusk", 9, 2, 15, 10, ".", "\"',"},   {"town", 7, 8, 15, 7, "", "_"},
    {"beach", 11, 14, 15, 6, "", ".,"},     {"sea", 3, 1, 11, 9, "o", "~"},        {"snow", 7, 15, 15, 7, "*", "*"},
    {"desert", 14, 12, 6, 14, "", "."},     {"kitchen", 12, 14, 14, 6, "", ""},    {"moon", 0, 7, 15, 8, ".*", "o."},
};

// Columns are counted from the middle of the desk.
struct Picture { Place at; int wib, wob; const char* wibSays; const char* wobSays; int cat; const char* catSays; int tree; char wear; };
const Picture kPictures[] = {
    {kField, -9, 5, "are we going anywhere?", "not while anybody's looking.", 20, "", 1, 0},
    {kDusk, -9, 5, "it's got late.", "it did that behind the window.", 20, "", 1, 0},
    {kTown, -13, 1, "i didn't see us arrive.", "nobody did.", -24, "", 0, 0},
    {kBeach, -5, 9, "our feet are wet.", "they were dry a minute ago.", -22, "", 0, 0},
    {kSea, -12, 8, "should we have brought a boat?", "we should have brought a bus.", 23, "", 0, 0},
    {kSnow, -6, 6, "you've got a hat on.", "so have you.", -22, "", 0, 'h'},
    {kDesert, -10, 4, "that was quick.", "we've stood here for nine days.", 21, "", 0, 'h'},
    {kKitchen, -16, -4, "that's our tea.", "it's still hot.", 23, "", 0, 0},
    {kMoon, -4, 10, "how did we get up here?", "we stood very still.", -22, "", 0, 0},
    {kField, -9, 5, "oh. we're back.", "the tree isn't.", 20, "i saw all of it.", 3, 'b'},
};
const int kCount = sizeof kPictures / sizeof *kPictures;

void lines(Canvas& c, int x, int y, std::initializer_list<const char*> rows, int ink, int paper = -1) {
    for (const char* r : rows) c.text(x, y++, r, ink, paper);
}

void hill(Canvas& c, int x, int base, int tall, int wide, int paper, int ink) {
    for (int q = -wide; q <= wide; ++q) {
        const int t = (int) std::lround(tall * std::pow(std::cos(q / (double) wide * M_PI / 2), .8));
        for (int y = base - t; y < base; ++y) c.put(x + q, y, y == base - t ? "'" : " ", ink, paper);
    }
}

void tree(Canvas& c, int x, int base, int size) {
    if (size == 1) { lines(c, x - 3, base - 5, {"  ,;,", " ;'`';", "';,';,'"}, 0, 10); lines(c, x, base - 2, {"|", "|"}, 0); }
    if (size == 3) {
        lines(c, x - 11, base - 21, {"       ,.,.,.,", "    ,\"'`;`'`;`'\",", "  ,\"`;`,`'`;`,`;\",", " ,'`;``,`'`;``,`'`',", "(`'`;`,``;``'`;`,`'`)", "(`;`,`'`;``,`;`'`;`,)", " ',`'`;`'`,`;``'`;,'", "  '.,`;`'`;`,`'`;`,'", "    '-.,;.-.,;.-'"}, 0, 10);
        for (int y = base - 12; y < base; ++y) c.text(x - 3, y, y % 3 ? "|::`||" : "|:`:||", 14, 6);
        c.text(x - 4, base - 1, "/:`:|`\\", 14, 6);
    }
}

void scenery(Canvas& c, Place at, int horizon, int feet) {
    const int W = c.W, H = c.H, cx = W / 2;
    const Land& l = kLands[at];
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const bool up = y < horizon;
        const char* marks = up ? l.above : l.below;
        const double h = art::hash(x + at * 131, y);
        const size_t n = std::string(marks).size();
        c.put(x, y, n && h < (up ? .03 : .11) ? std::string(1, marks[(int) (h * 9973) % n]) : " ", up ? l.skyInk : l.groundInk, up ? l.sky : l.ground);
    }
    switch (at) {
        case kField: case kDusk:
            hill(c, cx + 17, horizon, 9, 24, 2, 10);
            if (at == kField) lines(c, cx - 27, 3, {"  .---.", " /`````\\", "(```````)", " \\`````/", "  '---'"}, 12, 14);
            else lines(c, cx - 26, 4, {" _.-", "(``", "(``", " '-._"}, 14);
            lines(c, cx - 28, feet - 13, {" _____ ", "|``9``|", "|_____|"}, 15, 4);
            for (int y = feet - 10; y < feet; ++y) c.put(cx - 25, y, "|", 0);
            break;
        case kTown:
            for (int i = 0, x = cx - 44; x < W; ++i, x += 12) {
                static const int walls[] = {4, 6, 1, 5, 4, 6, 1, 3};
                const int top = horizon - 9 - (i * 7) % 12;
                for (int y = top; y < horizon; ++y) for (int q = 0; q < 10; ++q) c.put(x + q, y, " ", 0, walls[i % 8]);
                for (int y = top + 2; y < horizon - 2; y += 3) for (int q = 2; q < 8; q += 4) c.text(x + q, y, "##", art::hash(x + q, y) > .3 ? 14 : 0);
            }
            break;
        case kBeach:
            for (int y = horizon - 8; y < horizon; ++y) for (int x = 0; x < W; ++x) c.put(x, y, art::hash(x / 2, y) > .9 ? "~" : " ", 15, 3);
            lines(c, cx + 12, horizon - 14, {"     |\\", "     |`\\", "     |``\\", "     |___\\", "     |"}, 0, 15);
            lines(c, cx + 9, horizon - 9, {"\\____________/", " \\__o__o__o_/"}, 15, 4);
            break;
        case kSea:
            lines(c, cx - 26, 5, {"><((((o>"}, 14); lines(c, cx + 15, 8, {"<o))))><"}, 15); lines(c, cx + 4, 3, {"<o))))><"}, 13); lines(c, cx - 14, 11, {"><((((o>"}, 10);
            for (int x : {cx - 28, cx + 27}) for (int y = horizon - 9; y < feet - 2; ++y) c.text(x, y, y % 2 ? " )" : "( ", 10);
            break;
        case kSnow:
            for (int y = 0; y < 13; ++y) { const int half = y + 1; c.text(cx + 15 - half, horizon - 13 + y, "/" + std::string(half * 2 - 2, '`') + "\\", 0, 15); }
            break;
        case kDesert:
            lines(c, cx - 25, 3, {"  .--.", " (````)", "(``````)", " (````)", "  '--'"}, 15, 12);
            lines(c, cx + 16, horizon - 8, {" |`|", " |`|`|`|", " |_|`|`|", "   |```|", "   |`|-'", "   |`|", "   |`|", "   |`|", "   |`|", "   |`|"}, 0, 10);
            break;
        case kKitchen:
            for (int x = cx % 8; x < W; x += 8) for (int y = 0; y < horizon; ++y) c.put(x, y, "|", 14);
            for (int y = 0; y < 21; ++y) c.text(cx + 6, feet - 22 + y, y == 0 ? "  _________________" : y == 1 ? " /`````````````````\\__" : y < 9 ? "|```````````````````|`|" : y == 9 ? "|```````````````````|_|" : "|```````````````````|", 0, 15);
            c.text(cx + 6, feet - 1, " \\_________________/", 0, 15);
            c.text(cx + 13, feet - 13, "T E A", 4);
            lines(c, cx + 10, feet - 28, {"  )    (", " (      )", "  )    (", " (      )", "  )    ("}, 15);
            break;
        case kMoon:
            lines(c, cx + 8, 4, {"   .-~~~~-.", " .'```,,```'.", "/``,,,,``,```\\", "|```,,``,,,``|", "\\``````,,,```/", " '.```,````.'", "   '-....-'"}, 10, 1);
            for (int i : {0, 1, 2}) c.text(cx - 28 + i * 21, horizon + 2 + i % 2, "(______)", 8);
            break;
    }
}

void being(Canvas& c, int x, int feet, int ink, char wear) {
    static const char* const head[] = {"╭─╮ ╭─╮", "│◕└─┘◕│", "│     │", "└─────┘"};
    static const char* const legs[] = {"   │   ", "  ╱│╲  ", " ╱ │ ╲ "};
    for (int r = 0; r < 4; ++r) c.text(x, feet - 6 + r, head[r], ink, 0, true);
    c.text(x + 3, feet - 4, "◡", ink);
    for (int r = 0; r < 3; ++r) c.text(x, feet - 2 + r, legs[r], 0);
    if (wear == 'h') { c.text(x + 1, feet - 8, " (@) ", 15, 4); c.text(x, feet - 7, "/=====\\", 15, 4); }
    if (wear == 'b') { c.text(x + 1, feet - 3, "%%%%%", 0, 15); c.text(x + 2, feet - 2, "%%%", 0, 15); }
}

void say(Canvas& c, int middle, int y, const std::string& what, int ink) {
    if (what.empty()) return;
    const int wide = length(what) + 4, x = std::max(0, std::min(c.W - wide, middle - wide / 2));
    for (int r = 0; r < 3; ++r) c.text(x, y + r, std::string(wide, ' '), ink, 0, true);
    c.text(x + 2, y + 1, what, ink);
}

const Canvas& picture(int n) {
    n %= kCount;
    auto& p = g.pictures[n];
    if (!p) {
        p = std::make_unique<Canvas>(g.W, g.H, 0);
        const Picture& s = kPictures[n];
        const int feet = g.H - std::max(3, g.H / 9), horizon = std::max(12, feet - 13), cx = g.W / 2;
        scenery(*p, s.at, horizon, feet);
        tree(*p, cx + (s.tree == 3 ? 17 : 22), feet - 2, s.tree);
        if (g.folk) being(*p, cx + s.wib, feet, 13, s.wear);
        if (g.folk) being(*p, cx + s.wob, feet, 14, s.wear);
        if (g.folk) lines(*p, cx + s.cat - 4, feet + 1, {" /ᐠ｡ﻌ｡ᐟ\\", "(```````)"}, 15, 0);
        if (!g.words) return *p;
        const int up = s.wear == 'h' ? 2 : 0;
        say(*p, cx + s.wib + 1, feet - 15 - up, s.wibSays, 13);
        say(*p, cx + s.wob + 6, feet - 11 - up, s.wobSays, 14);
        say(*p, cx + s.cat + 6, feet - 2, s.catSays, 15);
    }
    return *p;
}

// ---------------------------------------------------------------- what covers what

std::vector<Cover> covering() {
    std::vector<Cover> out;
    TView* first = TProgram::deskTop->first();
    for (TView* v = first; v; v = v->next == first ? nullptr : v->next)
        if (auto* w = dynamic_cast<TWindow*>(v)) if (w->state & sfVisible) out.push_back({w, w->getBounds()});
    return out;
}

void begin() {
    TDeskTop* desk = TProgram::deskTop;
    g.W = desk->size.x; g.H = desk->size.y;
    g.cell.assign((size_t) g.W * g.H, (g.next + kCount - 1) % kCount);
    g.hid.assign(g.cell.size(), 0);
    g.was = g.hid;
    g.pictures.clear();
    g.pictures.resize(kCount);
    g.covers.clear();
    g.dirty = true;
}

void hide(const TRect& r) {
    for (int y = std::max(0, r.a.y); y < std::min(g.H, r.b.y); ++y) for (int x = std::max(0, r.a.x); x < std::min(g.W, r.b.x); ++x) {
        const size_t i = (size_t) y * g.W + x;
        g.hid[i] = 1;
        if (!g.was[i] && g.cell[i] != g.next % kCount) { g.cell[i] = g.next % kCount; ++g.changed; g.changedAt += x; }
    }
}

// Where every window is now. One that has jumped since the last look passed over everything between.
// The floor asks too, so a cell is never drawn as it was before the window went over it.
void look() {
    if (glass::looking()) return;               // windows are put aside for a moment, not moved
    TDeskTop* desk = TProgram::deskTop;
    if (g.W != desk->size.x || g.H != desk->size.y) begin();
    const auto now = covering();
    bool same = now.size() == g.covers.size();
    for (size_t i = 0; same && i < now.size(); ++i) same = now[i].w == g.covers[i].w && now[i].r == g.covers[i].r;
    if (same) return;
    g.was = g.hid;
    std::fill(g.hid.begin(), g.hid.end(), 0);
    for (const Cover& n : now) for (const Cover& o : g.covers) if (o.w == n.w && o.r != n.r) {
        const int steps = std::max(std::abs(n.r.a.x - o.r.a.x), std::abs(n.r.a.y - o.r.a.y));
        const TPoint size = {n.r.b.x - n.r.a.x, n.r.b.y - n.r.a.y};
        for (int k = 1; k < steps; ++k) {
            const int x = o.r.a.x + (n.r.a.x - o.r.a.x) * k / steps, y = o.r.a.y + (n.r.a.y - o.r.a.y) * k / steps;
            hide(TRect(x, y, x + size.x, y + size.y));
        }
    }
    std::fill(g.hid.begin(), g.hid.end(), 0);
    for (const Cover& n : now) hide(n.r);
    g.covers = now;
    g.dirty = true;
    g.idle = 0;
}

// How much of what can be seen is the picture they are on the way to.
double there() {
    int seen = 0, is = 0;
    for (size_t i = 0; i < g.cell.size(); ++i) if (!g.hid[i]) { ++seen; is += g.cell[i] == g.next % kCount; }
    return seen * 5 < (int) g.cell.size() ? 0 : is / (double) seen;
}

int lid() {                                     // how many rows of the desk each eyelid covers
    if (g.blink < 0) return 0;
    const double k = g.blink < kShut ? g.blink / (double) kShut : g.blink < kHeld ? 1 : std::max(0., 1 - (g.blink - kHeld) / (double) (kOpen - kHeld));
    return (int) std::ceil(k * (g.H + 1) / 2);
}

// ---------------------------------------------------------------- the bus

class TBusView : public TArtView {
public:
    explicit TBusView(const TRect& r) : TArtView(r, "bus", 1000) {}
    void draw() override {
        if (size.x <= 0 || size.y <= 0) return;
        Canvas c(size.x, size.y, 4);
        for (int y = 0; y < size.y; ++y) for (int x = 0; x < size.x; ++x) c.put(x, y, " ", 15, 4);
        for (int row = 0, y = 2; y + 5 < size.y; ++row, y += 7) for (int i = 0, x = 2; x + 9 < size.x; ++i, x += 11) {
            for (int r = 0; r < 4; ++r) c.text(x, y + r, "         ", 0, 14, true);
            if (row == 1 && i == 1) c.text(x + 1, y + 2, "/ᐠ｡ﻌ｡ᐟ\\", 0);
            else c.text(x + 1, y + 3, "_/`````", 6);
        }
        for (int y = 0; y < size.y; ++y) writeBuf(0, y, size.x, 1, &c.cells[(size_t) y * size.x]);
    }
    std::string describeState() const override { return "the number 9 bus, with nobody on it but the cat"; }
};

class TBusWindow : public TWindow {
public:
    explicit TBusWindow(const TRect& r) : TWindowInit(&TBusWindow::initFrame), TWindow(r, "the 9", wnNoNumber) {
        TRect in = getExtent();
        in.grow(-1, -1);
        insert(new TBusView(in));
        setState(sfShadow, False);
    }
    ~TBusWindow() override { if (g.bus == this) g.bus = nullptr; }
    void sizeLimits(TPoint& min, TPoint& max) override { min.x = 16; min.y = 6; max.x = max.y = 400; }
};

void sendBus(int wide, int way, double rate) {
    TDeskTop* desk = TProgram::deskTop;
    if (g.bus) return;
    wide = std::max(16, wide ? wide : std::min(56, (int) (desk->size.x * .6)));
    g.busWay = way < 0 ? -1 : 1;
    g.busRate = std::max(4., rate);
    g.busAt = way < 0 ? desk->size.x : -wide;
    const int x = (int) g.busAt;
    g.bus = createBus(TRect(x, 0, x + wide, desk->size.y));
    g.bus->options &= ~ofSelectable;            // it goes past without taking the keys from anybody
    desk->insert(g.bus);
    tell("bus");
}

void drive() {
    if (!g.bus) return;
    g.busAt += g.busWay * g.busRate * kStep;
    const int x = (int) std::lround(g.busAt), wide = g.bus->size.x;
    if (g.busWay > 0 ? x >= g.W : x + wide <= 0) { TWindow* gone = g.bus; g.bus = nullptr; gone->close(); }
    else if (x != g.bus->origin.x) g.bus->moveTo(x, 0);
}

void advance() {
    drive();
    if (g.blink >= 0) {
        if (++g.blink == kShut) {
            for (int& c : g.cell) c = g.next % kCount;
            tell("shut");
        }
        if (g.blink == kHeld) tell("open");
        if (g.blink >= kOpen) g.blink = -1;
        g.dirty = true;
    }
    g.idle += kStep;
    if (g.self && !g.bus && g.blink < 0 && g.idle > kWait) { sendBus(0, g.next % 2 ? 1 : -1, 34); g.idle = 0; }
}

void show() {
    look();
    if (g.changed) {
        std::ostringstream o;
        o << "change " << g.changed << " " << g.changedAt / g.changed;
        tell(o.str());
        g.changed = g.changedAt = 0;
    }
    if (g.blink < 0 && !g.bus && there() >= .9) {
        const int n = g.next % kCount;
        tell("there " + std::to_string(n) + " " + kLands[kPictures[n].at].name);
        for (size_t i = 0; i < g.cell.size(); ++i) if (g.hid[i]) g.cell[i] = n;
        g.next = (n + 1) % kCount;
    }
    if (g.dirty && TProgram::deskTop->background) TProgram::deskTop->background->drawView();
    g.dirty = false;
}

void turn(bool to) {
    if (to == g.on || !TProgram::deskTop) return;
    g.on = to;
    if (to) { g.next = 1; g.blink = -1; g.idle = 0; g.last = Clock::now(); begin(); look(); g.changed = g.changedAt = 0; show(); return; }
    if (g.bus) { TWindow* gone = g.bus; g.bus = nullptr; gone->close(); }
    g.pictures.clear();
    g.folk = g.words = true;
    if (TProgram::deskTop->background) TProgram::deskTop->background->drawView();
}

std::string stateJson() {
    std::ostringstream o;
    const int n = (g.next + kCount - 1) % kCount;
    o << "{\"on\":" << (g.on ? "true" : "false") << ",\"picture\":" << n << ",\"name\":\"" << kLands[kPictures[n].at].name << "\",\"of\":" << kCount
      << ",\"changed\":" << (g.on ? there() : 0) << ",\"hidden\":" << (g.hid.empty() || !g.on ? 0 : std::count(g.hid.begin(), g.hid.end(), 1) / (double) g.hid.size()) << ",\"bus\":" << (g.bus ? "true" : "false") << ",\"blinking\":" << (g.blink >= 0 ? "true" : "false") << ",\"folk\":" << (g.folk ? "true" : "false") << ",\"words\":" << (g.words ? "true" : "false")
      << ",\"wib\":\"" << kPictures[n].wibSays << "\",\"wob\":\"" << kPictures[n].wobSays << "\"}";
    return o.str();
}

}  // namespace

TWindow* createBus(const TRect& bounds) { return new TBusWindow(bounds); }
bool isBus(TWindow* w) { return dynamic_cast<TBusWindow*>(w) != nullptr; }

bool on() { return g.on; }
void toggle() { g.self = true; turn(!g.on); }

void tick() {
    if (!g.on || !TProgram::deskTop) return;
    const auto now = Clock::now();
    g.due += std::min(.25, std::chrono::duration<double>(now - g.last).count());
    g.last = now;
    for (; g.due >= kStep; g.due -= kStep) advance();
    show();
}

bool paint(int y, TScreenCell* row, int width) {
    if (!g.on) return false;
    look();
    if (width != g.W || y < 0 || y >= g.H) return false;
    const int shut = lid();
    if (y < shut || y >= g.H - shut) {
        Canvas c(width, 1, 0);
        const bool lash = g.blink != kHeld && (y == shut - 1 || y == g.H - shut);
        for (int x = 0; x < width; ++x) c.put(x, 0, !lash || x % 4 != 1 ? " " : x < width * 2 / 5 ? (y < g.H / 2 ? "/" : "\\") : x > width * 3 / 5 ? (y < g.H / 2 ? "\\" : "/") : "|", 14, 6);
        std::copy_n(c.cells.begin(), width, row);
        return true;
    }
    for (int x = 0; x < width; ++x) row[x] = picture(g.cell[(size_t) y * width + x]).cells[(size_t) y * width + x];
    return true;
}


std::string command(const std::string& name, const std::map<std::string, std::string>& kv) {
    auto num = [&](const char* k, double d) { auto i = kv.find(k); return i == kv.end() || i->second.empty() ? d : std::atof(i->second.c_str()); };
    if (!TProgram::deskTop) return "err no desktop";
    if (name == "still") {
        g.self = num("auto", g.self) != 0;
        turn(num("on", 1) != 0);
        const bool folk = num("folk", g.folk) != 0, words = num("words", g.words) != 0;
        if (g.on && (folk != g.folk || words != g.words)) {
            g.folk = folk;
            g.words = words;
            for (auto& p : g.pictures) p.reset();
            g.dirty = true;
            show();
        }
        if (g.on && kv.count("picture")) { g.next = ((int) num("picture", 0) % kCount + kCount + 1) % kCount; begin(); look(); g.changed = g.changedAt = 0; show(); }
    } else if (name != "still_state") {
        if (!g.on) return "err still is off";
        if (name == "still_pass") sendBus((int) num("w", 0), (int) num("way", 1), num("rate", 34));
        else if (g.blink < 0) g.blink = 0;
    }
    return stateJson();
}

}  // namespace still
