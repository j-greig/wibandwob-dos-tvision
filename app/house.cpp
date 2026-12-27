// The house of twelve rooms in windows (docs/house.md): `house_room` is one of them, `house` is all twelve. What happens is worked out
// in house_life.cpp from what the source "house" told this desk; here it is drawn, and nothing here changes it.
#define Uses_TKeys
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TText
#include "desk_clock.h"
#include "house.h"

#include <chrono>
#include <cmath>
#include <cstdlib>

#include "art_view.h"
#include "cell_canvas.h"
#include "command_params.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_windows.h"
#include "ega_theme.h"
#include "sound/soft.h"
#include "sound/sound_host.h"

namespace house {
namespace {
using KV = std::map<std::string, std::string>;
using cells::Canvas;

const double kBehind = 45;      // the house is shown this long ago, so that what a chain has to say is there in time

struct { double from = 0, since = 0, pace = 1; bool set = false, sound = false; } g_clock;
double wall() { return ww::wallSeconds(); }
double time() { return g_clock.set ? g_clock.from + (wall() - g_clock.since) * g_clock.pace : wall() - kBehind; }

const House& now(double t) {
    static Life life;
    return life.at(outside::heard("house"), outside::revision(), t);
}

// ---------------------------------------------------------------- what is in a room

const char* const kCat = "/ᐠ｡ﻌ｡ᐟ\\";
const char* const kCatAsleep = "/ᐠ-ﻌ-ᐟ\\";
const char* const kLook[] = {"   ", " u ", "[=]", " o ", "\\_/", "o-m", " @ ", " ! ", " A ", " . ", " 6 ", "[_]", " C ", " c ", "|H|", "(~)"};   // the things of house.json, small
const int kPaperInk[16] = {8, 9, 10, 11, 12, 13, 14, 7, 7, 15, 15, 15, 15, 15, 0, 8};     // what shows up on each colour of wall

struct Frame { Canvas& c; int x, y, w, h; };

void line(const Frame& f, int x, int y, const std::string& s, int fg, int bg = -1, bool solid = false) {
    cells::glyphs(s, [&](int i, const std::string& ch) {
        if (x + i < 0 || x + i >= f.w || y < 0 || y >= f.h || (ch == " " && !solid)) return;
        f.c.put(f.x + x + i, f.y + y, ch, fg, bg);
    });
}

// The weather is one strip that goes past the whole house from the left; each window shows its piece.
void outsideWindow(const Frame& f, const House& h, int r, double t, int x, int y, int w, int height) {
    const bool dark = night(h, t), drawn = h.rooms[r].has(kDrawn);
    const bool rain = art::hash((int)std::floor(t / 5400), 7) > 0.55f;
    for (int j = 0; j < height; ++j) for (int i = 0; i < w; ++i) {
        const int sx = (r - 1) * 12 + i - (int)std::floor(std::fmod(t * 0.6, 100000));
        std::string g = " ";
        int fg = 15, bg = dark ? 0 : rain ? 8 : 9;
        if (drawn) { g = i % 2 ? "│" : " "; fg = 4; bg = 12; }
        else {
            const bool cloud = art::noise(sx * 0.13f, j * 0.6f + 3) > (rain ? 0.48f : 0.62f);
            if (cloud) { g = "▒"; fg = dark ? 8 : rain ? 7 : 15; }
            else if (rain && ((i * 3 + j * 5 + (long long)std::floor(t * 6)) % 5 == 0)) { g = "/"; fg = dark ? 9 : 11; }
            else if (dark && !rain && art::hash((r - 1) * 12 + i, j) > 0.86f) g = ".";
        }
        line(f, x + i, y + j, g, fg, bg, true);
    }
}

void drawRoom(const Frame& f, const House& h, int r, double t) {
    const int W = f.w, H = f.h;
    const Room& room = h.rooms[r];
    const bool lit = r <= h.lit, dark = lit && room.has(kDark);
    const int floor = H - 3;                     // the row she walks on
    const double phase = t - h.moved;
    const bool cat = catIn(h, t) == r;

    // Where she is on the floor: through the side she left by, and in by the side she comes from.
    const int cw = cells::length(kCat), spot = std::min(W - cw - 4, W * 2 / 5);
    int cx = spot;
    if (cat && h.from != h.cat && phase < kWalk) {
        const int way = h.cat > h.from ? 1 : -1;
        const double k = std::min(1.0, std::fmod(phase, kWalk / 2) / (kWalk / 2));
        const int out = way > 0 ? W : -cw, in = way > 0 ? -cw : W;
        cx = phase < kWalk / 2 ? (int)std::lround(spot + (out - spot) * k) : (int)std::lround(in + (spot - in) * k);
    }

    if (!lit) return;                            // nobody has lit it: a dark window among the others, and nothing to read there
    if (dark) {
        if (cat) line(f, cx + 2, floor, std::fmod(t, 5) < 0.3 ? "- -" : "｡ ｡", 14);
        return;
    }

    const bool sleepy = night(h, t);
    const int paper = room.is[kPaper] ? room.is[kPaper] : 7, ink = kPaperInk[paper & 15];
    const int walls = sleepy && paper >= 8 ? paper - 8 : paper;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const bool ground = y >= floor;
        f.c.put(f.x + x, f.y + y, ground && y == floor + 1 && (x + y) % 7 == 0 ? "─" : !ground && (x % 4 == 1) && (y % 3 == 1) ? "·" : " ",
                ground ? 0 : ink == walls ? 8 : ink, ground ? 6 : walls);
    }

    // The plant from the stairs: along every ceiling, a leaf at a time.
    if (h.gives(kStairs)) {
        const double grown = (t - h.rooms[kStairs].woke) / 150;
        for (int x = 0; x < W; ++x) {
            const int far = std::abs((r - kStairs) * W + x - W / 2);
            if (far > grown) continue;
            line(f, x, 0, far % 3 == 0 ? "♣" : "~", far % 3 == 0 ? 10 : 2);
            if (far % 11 == 5 && far + 12 < grown) { line(f, x, 1, "♣", 2); if (far % 22 == 5 && far + 40 < grown) line(f, x, 2, "'", 13); }
        }
    }

    // The lamp.
    const int lx = W / 2;
    line(f, lx, 0, "│", 0);
    line(f, lx - 1, 1, "▟█▙", sleepy ? 6 : 14);

    const int wx = 2, wy = 1, ww = std::min(8, W / 4), wh = std::max(2, std::min(4, (H - 6)));
    if (h.gives(kWindow)) outsideWindow(f, h, r, t, wx, wy, ww, wh);
    if (h.gives(kClock)) {
        char s[8]; const long long m = (long long)std::floor(t / 60) % 1440;
        std::snprintf(s, sizeof s, "%02d%c%02d", (int)(m / 60), std::fmod(t, 2) < 1 ? ':' : ' ', (int)(m % 60));
        line(f, lx + 3, 1, s, 10, 0, true);
    }

    // The mirror: the room at the other end of the house, and her in it if that is where she is.
    if (h.gives(kMirror)) {
        const int o = h.lit + 1 - r, mx = W - 8, there = catIn(h, t);
        const Room& other = h.rooms[o];
        const int glass = other.has(kDark) ? 0 : other.is[kPaper] ? other.is[kPaper] : 7;
        line(f, mx - 1, 2, "(", 14); line(f, mx + 5, 2, ")", 14);
        line(f, mx - 1, 3, "(", 14); line(f, mx + 5, 3, ")", 14);
        line(f, mx, 2, "     ", 15, glass, true);
        line(f, mx, 3, "     ", 15, glass, true);
        if (!other.has(kDark)) line(f, mx + 1, 2, kLook[other.is[kTable]], glass >= 7 && glass != 8 ? 0 : 15, glass);
        if (there == o) line(f, mx + 1, 3, "｡ﻌ｡", glass >= 7 && glass != 8 ? 0 : 15, glass);
    }

    // The tap, and the drop that goes on in the next room.
    if (h.gives(kTap)) {
        const double d = drips(h, t);
        const int tx = W - 4;
        if ((int)d == r) { const int y = (int)((d - r) * (floor + 1)); line(f, tx, y, y >= floor ? "~" : "'", 11); }
    }

    // The table, and what stands on it, the telephone and the radio.
    const int tx = W * 3 / 5, ty = floor - 1;
    const int wood = walls == 4 ? 0 : 4;
    line(f, tx, ty, "▀▀▀▀▀▀▀▀", wood);
    line(f, tx + 1, floor, "│", wood); line(f, tx + 6, floor, "│", wood);
    line(f, tx + 1, ty - 1, kLook[room.is[kTable]], ink == walls ? 0 : ink);
    if (h.gives(kRadio)) {
        line(f, tx + 5, ty - 1, "[≡]", room.has(kSilent) ? 8 : 0);
        if (sings(h, t) == r) line(f, tx + 6, ty - 2, "♪", ink);
    }
    if (h.gives(kTelephone)) {
        const int px = W / 4;
        const bool ring = rings(h, t) == r, up = answers(h, t) == r;
        line(f, px, ty, up ? "_n_" : "▄n▄", ring && std::fmod(t, 0.6) < 0.3 ? 15 : 0);
        if (ring && std::fmod(t, 3) < 2) line(f, px - 1, ty - 1, "((:))", ink);
        if (up) line(f, px + 2, ty - 1, "c", ink);
    }

    // The door to the next room, and what has been brought in by it.
    if (h.gives(kDoor)) {
        const bool shut = room.has(kShut);
        const auto door = [&](int x) { for (int y = std::max(1, floor - 3); y <= floor; ++y) line(f, x, y, shut ? "▌" : " ", shut ? 12 : 4, shut ? 4 : 0, true); };
        if (r > 1) door(0);
        if (r < h.lit || h.gives(kFrontDoor)) door(W - 1);
    }
    if (h.gives(kLetterbox) && room.brought) line(f, 2, floor + 1, kLook[room.brought], 15);

    if (cat) line(f, cx, floor, sleepy && h.from == h.cat ? kCatAsleep : kCat, 15);
    double across = 0.5;
    if (marbleIn(h, t, &across) == r) line(f, 1 + (int)(across * (W - 3)), floor + 1, "●", 11);
}

// ---------------------------------------------------------------- the tune: twelve parts, one to a room

void tune(double t) {
    static sound::SoftVoice voice;
    static long long last = -1;
    if (!g_clock.sound) { voice.stop(); last = -1; return; }
    voice.tick(sound::clockMs());
    const long long beat = (long long)std::floor(t / 0.75);
    if (beat == last) return;
    last = beat;
    static const int part[] = {60, 67, 64, 72, 69, 67, 62, 65, 69, 74, 71, 72};   // with a room missing there is a hole where its note goes
    if (const int r = sings(now(t), t)) {
        sound::Note n;
        sound::softPatch("hum", n.patch);
        n.midi = part[r - 1]; n.vel = 34; n.durMs = 640;
        voice.at(sound::clockMs(), n, "room-" + std::to_string(r), "radio");
    }
}

// ---------------------------------------------------------------- windows

std::string who(const House& h, double t) {
    const int c = catIn(h, t);
    return !h.lit ? "nobody has lit a room" : c == kOut ? "Scramble is out" : "Scramble is in room " + std::to_string(c);
}

class THouseView : public TArtView {
public:
    THouseView(const TRect& r, int one, int across) : TArtView(r, one ? "house_room" : "house", 100), one(one), across(across) { eventMask |= evMouseDown; }
    void draw() override {
        const double t = time();
        const House& h = now(t);
        Canvas c(size.x, size.y, 0);
        for (auto& cell : c.cells) { TText::drawStr(TSpan<TScreenCell>(&cell, 1), 0, " ", 0, TColorAttr(TColorRGB(0), TColorRGB(0))); }
        if (one) drawRoom({c, 0, 0, size.x, size.y}, h, one, t);
        else for (int r = 1; r <= kRooms; ++r) { const TRect b = place(r); drawRoom({c, b.a.x, b.a.y, b.b.x - b.a.x, b.b.y - b.a.y}, h, r, t); }
        for (int y = 0; y < size.y; ++y) writeBuf(0, y, size.x, 1, &c.cells[(size_t)y * size.x]);
    }
    void handleEvent(TEvent& ev) override {
        TArtView::handleEvent(ev);
        if (ev.what != evMouseDown || one || !(ev.mouse.eventFlags & meDoubleClick)) return;
        const TPoint p = makeLocal(ev.mouse.where);
        for (int r = 1; r <= kRooms; ++r) if (place(r).contains(p)) { asked = r; break; }
        clearEvent(ev);
    }
    std::string describeState() const override {
        const double t = time();
        const House& h = now(t);
        std::string s = one ? "room " + std::to_string(one) + (one > h.lit ? ", dark" : h.rooms[one].has(kDark) ? ", with the lamp out" : ", lit") : "the house, " + std::to_string(h.lit) + " rooms lit";
        return s + "; " + who(h, t);
    }
    int columns() const {
        if (across) return across;
        // The grid whose rooms come nearest to the shape a room is drawn for, 26 by 11.
        int best = 1; double off = 1e9;
        for (int n : {1, 2, 3, 4, 6, 12}) { const double k = std::fabs(std::log((double)size.x / n / std::max(1.0, (double)size.y / (kRooms / n)) / 2.4)); if (k < off) { off = k; best = n; } }
        return best;
    }
    TRect place(int r) const {
        const int n = columns(), rows = (kRooms + n - 1) / n, i = (r - 1) % n, j = (r - 1) / n;
        return TRect(i * (size.x + 1) / n, j * (size.y + 1) / rows, (i + 1) * (size.x + 1) / n - 1, (j + 1) * (size.y + 1) / rows - 1);
    }
    const int one, across;
    int asked = 0;                               // a room that was double clicked
};

struct THouseWindow : TTileWindow {
    THouseWindow(const TRect& r, const char* title, int one, int across) : TWindowInit(&TWindow::initFrame), TTileWindow(r, title) { insert(view = new THouseView(inside(), one, across)); }
    void sizeLimits(TPoint& min, TPoint& max) override { TWindow::sizeLimits(min, max); min = view && !view->one ? TPoint{44, 20} : TPoint{22, 11}; }
    THouseView* view = nullptr;
};

std::string open(TWwdosApp& app, const KV& kv, bool whole) {
    const Params p(kv);
    const int n = whole ? 0 : p.num("n", 1), across = p.num("across");
    if (n < 0 || n > kRooms || (!whole && !n)) return "err n is a room from 1 to 12";
    if (across && kRooms % across) return "err across is how many rooms stand side by side: 1, 2, 3, 4, 6 or 12";
    TRect box;
    const TRect desk = TProgram::deskTop->getExtent();
    const TRect* given = p.bounds(box);
    const TRect r = given ? *given : whole ? ww::centred(desk, desk.b.x, desk.b.y) : ww::centred(desk, 34, 13);
    ww::deskInsert(app, new THouseWindow(r, whole ? "The house" : ("Room " + std::to_string(n)).c_str(), n, across));
    return "ok";
}

template <bool whole> const char* spawn(TWwdosApp& app, const KV& kv) {
    static std::string err;
    err = open(app, kv, whole);
    return err.rfind("err", 0) == 0 ? err.c_str() : nullptr;
}
template <bool whole> bool matches(TWindow* w) { auto* h = dynamic_cast<THouseWindow*>(w); return h && (h->view->one == 0) == whole; }

std::string state() {
    const double t = time();
    const House& h = now(t);
    double over = 0;
    std::string out = "{\"time\":" + std::to_string((long long)t) + ",\"lit\":" + std::to_string(h.lit) + ",\"cat\":" + (h.lit ? catIn(h, t) == kOut ? "\"out\"" : std::to_string(catIn(h, t)) : "0")
        + ",\"night\":" + (night(h, t) ? "true" : "false") + ",\"marble\":" + std::to_string(marbleIn(h, t, &over)) + ",\"rings\":" + std::to_string(rings(h, t)) + ",\"answers\":" + std::to_string(answers(h, t))
        + ",\"rooms\":[";
    for (int r = 1; r <= h.lit; ++r) {
        const Room& m = h.rooms[r];
        out += std::string(r > 1 ? "," : "") + "{\"n\":" + std::to_string(r) + ",\"lamp\":" + (m.has(kDark) ? "false" : "true") + ",\"door\":\"" + (m.has(kShut) ? "shut" : "open") + "\",\"radio\":" + (m.has(kSilent) ? "false" : "true")
            + ",\"curtain\":\"" + (m.has(kDrawn) ? "drawn" : "open") + "\",\"paper\":" + std::to_string(m.is[kPaper]) + ",\"table\":\"" + json_escape(kThings[m.is[kTable]]) + "\",\"brought\":\"" + json_escape(kThings[m.brought]) + "\"}";
    }
    return out + "]}";
}

std::string clock(const Params& p) {
    for (const char* k : {"at", "pace"}) {
        const std::string v = p.str(k);
        if (v.find_first_not_of("0123456789.") != std::string::npos) return std::string("err ") + k + " is a number: at=<seconds since 1970> pace=<times as fast>";
    }
    if (p.on("now")) { g_clock.set = false; g_clock.pace = 1; return "ok"; }
    const double t = time(), pace = p.has("pace") ? std::atof(p.str("pace").c_str()) : g_clock.pace;
    if (!(pace >= 0 && pace <= 3600)) return "err pace is 0 to 3600";
    g_clock.from = p.has("at") ? std::atof(p.str("at").c_str()) : t;
    g_clock.since = wall();
    g_clock.pace = pace;
    g_clock.set = true;
    return "ok";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    if (name == "open_house") return open(app, kv, true);
    if (name == "open_house_room") return open(app, kv, false);
    if (name == "house_state") return state();
    if (name == "house_clock") return clock(p);
    if (name == "house_radio") { g_clock.sound = p.on("on", true); return "ok"; }
    *handled = false;
    return "";
}

void tick(TWwdosApp& app) {
    tune(time());
    for (TWindow* w : ww::deskWindows())
        if (auto* h = dynamic_cast<THouseWindow*>(w)) if (const int r = h->view->asked) { h->view->asked = 0; open(app, {{"n", std::to_string(r)}}, false); }
}

KV keep(TWindow* w) {
    auto* h = dynamic_cast<THouseWindow*>(w);
    if (!h) return {};
    if (h->view->one) return {{"n", std::to_string(h->view->one)}};
    return {{"across", std::to_string(h->view->across)}};
}
}  // namespace
}  // namespace house

WW_DESK_FEATURE(house) {
    f.commands = {{"open_house", "The house of twelve rooms (optional across=1|2|3|4|6|12 rooms side by side, x, y, w, h). It is dark until somebody outside lights a room; an invented one: node tools/gap/source.mjs --house invented --once SOCKET", false},
                  {"open_house_room", "One room of the house: n=1..12 (optional x, y, w, h)", false},
                  {"house_state", "Which rooms are lit and how each is, where Scramble is, the marble, the telephone", false},
                  {"house_clock", "For tests and films: at=<seconds since 1970> pace=<how many times as fast>, or now=1 for the real time", false},
                  {"house_radio", "The tune the lit rooms play together, aloud: on=1|0. Off until somebody asks", false}};
    f.exec = house::exec;
    f.tick = house::tick;
    f.keep = house::keep;
    f.windowTypes = {{"house", house::spawn<true>, house::matches<true>, nullptr, 78, 46}, {"house_room", house::spawn<false>, house::matches<false>, nullptr, 34, 13}};
}
