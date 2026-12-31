// Dream: a colour mode in which colour has come loose from the windows (docs/dream.md).
//
// After screens dreamt by our small net (docs/dream-desk). In those every letter and line stays where a desk would have
// it, and the colour does not: it lies in a few large flat pieces with stepped edges that begin and end where no window
// does, a line goes on across them and changes ink as it goes, and dots run over two of them at once.
//
// So each window gets a few pieces of colour that belong to it and move with it, laid a little away from where it is.
// The text, the frames and the mouse are not touched: a layer over the finished screen (DeskFeature::screenShow), so
// residents, the socket and screen readers go on reading the desk as it is. Only the standard sixteen colours.
#define Uses_TDeskTop
#define Uses_TProgram
#define Uses_TScreen
#define Uses_TWindow
#define Uses_TDialog
#define Uses_THardwareInfo
#define Uses_TText
#include <tvision/tv.h>

#include "command_params.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "dream.h"
#include "ega_theme.h"
#include "readable.h"
#include "resident_life.h"
#include "screen_text.h"
#include "wibwob_background.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

extern std::string api_set_theme_variant(TWwdosApp& app, const std::string& variant);

namespace {

using KV = std::map<std::string, std::string>;

// The colours of twenty dreams, and one of your own. ground: the bare desk, the first the most; pieces: what lies on it and on the windows;
// bars: thin and bright, beside a frame. Counted from the net's own screens.
// Then four sober ones: greys, black, blue and brown as on any desk of 1987, then one slab and one small patch in a
// colour nobody would have put there. In those `bars` is the bright colours and `loud` how many pieces in a hundred get one.
// `marks`: what the bare desk is covered with from edge to edge, a mark and its ink for a paper; without any it has a few dotted parts.
struct Mark { int paper, ink; std::string text; };
struct Night { std::string name; std::vector<int> ground, pieces, bars; int loud = 0; std::vector<Mark> marks = {}; };
std::vector<Night> kNights = {
    {"pamp",   {8, 0, 15, 8},  {13, 8, 0, 15, 3, 7, 4, 13, 5},   {12, 10, 11, 14, 2, 1}},
    {"gake",   {12, 0, 6},     {0, 6, 15, 12, 7, 9, 0, 6},       {14, 10, 3, 4, 9}},
    {"tripod", {0, 1, 8},      {7, 6, 8, 1, 0, 13, 7},           {12, 3, 13, 14}},
    {"ribs",   {1, 0, 1},      {0, 7, 1, 8, 0, 9},               {11, 12, 9, 3}},
    {"pudding",{3, 6, 3},      {13, 6, 15, 14, 13, 5, 7},        {2, 0, 5, 11}},
    {"wobble", {4, 0, 4, 12},  {0, 5, 7, 11, 15, 12, 3},         {13, 14, 9, 11}},
    {"kettle", {0, 8, 1, 4},   {8, 1, 15, 11, 4, 7, 8},          {12, 10, 13, 9}},
    {"orchard",{0, 2, 0, 4},   {7, 2, 14, 4, 12, 0, 7},          {13, 9, 5, 10}},
    {"clerk",  {0, 8, 1},     {7, 8, 1, 0, 6},                 {13, 14, 12}, 10},
    {"lagoon", {1, 0, 1},     {0, 7, 1, 0, 8},                 {12, 11}, 8},
    {"ledger", {8, 6, 0},     {0, 7, 6, 8, 1},                 {13, 9, 3}, 15},
    {"office", {8, 0, 7},     {0, 15, 7, 8, 0},                {13, 10, 12}, 20},
    // Eight loud ones, after single dreams of 80 x 50: one bright ground under one mark, which changes its ink with the paper.
    {"asleep", {14, 14, 14, 0},  {11, 9, 7, 11, 9, 7, 0, 13, 10},   {10, 4, 0, 1}, 0, {{14, 5, "■"}, {0, 8, "■"}, {11, 4, "■"}, {7, 1, "■"}, {9, 8, "■"}, {13, 10, "■"}}},
    {"limes",  {10, 10, 10, 1},  {14, 14, 14, 9, 0, 1, 0, 7},       {12, 0, 5, 15}, 0, {{10, 14, ":"}, {1, 10, "■"}, {14, 1, ":"}, {0, 8, "■"}, {7, 1, "~"}}},
    {"shelves",{11, 11, 5, 14},  {5, 3, 7, 0, 3, 5, 1, 13, 14},     {4, 10, 9, 2}, 0, {{11, 12, "○"}, {5, 10, "○"}, {14, 8, "○"}, {7, 1, "○"}, {3, 13, "○"}, {0, 8, "○"}, {1, 7, "○"}}},
    {"upside", {13, 13, 10},     {14, 14, 9, 9, 7, 10, 0, 1},       {15, 5, 11}, 0, {{13, 6, "○"}, {10, 8, "○"}, {14, 13, "○"}, {7, 1, "○"}, {0, 8, "○"}}},
    {"cards",  {13, 13, 13, 0},  {14, 14, 14, 7, 7, 13, 0},         {15, 0}, 0, {{13, 8, "~"}, {0, 8, "~"}, {14, 15, "~"}, {7, 0, "~"}}},
    {"alert",  {0, 0, 4, 8},     {4, 4, 12, 12, 0, 0, 7, 15},       {5, 9, 14, 10}, 0, {{0, 3, "~"}, {4, 5, "■"}, {8, 9, "."}, {7, 0, "■"}, {9, 8, "■"}}},
    {"shift",  {9, 9, 9, 0},     {14, 14, 14, 14, 7, 4, 7},         {10, 2, 0}, 0, {{9, 8, "▒"}, {0, 8, "░"}}},
    {"kiosk",  {11, 11, 11, 0},  {4, 4, 14, 1, 2, 15, 14, 5, 5},    {9, 6, 13, 10}, 0, {{11, 8, "▒"}, {0, 8, "░"}}},
    {"mine",   {0, 8, 1},     {7, 8, 1, 0, 6},                 {13, 14, 12}, 10},        // the last: whatever ground=, pieces=, bars= and marks= say
};

// Inks on each paper, the first the usual one. Words take the first three, which can all be read; lines and dots the rest.
const int kInk[16][3]  = {{7, 10, 13}, {7, 13, 11}, {0, 15, 0}, {0, 15, 0}, {15, 13, 14}, {15, 14, 11}, {0, 15, 14}, {0, 1, 4},
                          {10, 15, 11}, {15, 0, 14}, {0, 1, 4}, {0, 1, 4}, {0, 15, 1}, {0, 1, 4}, {0, 1, 4}, {0, 4, 1}};
const int kLine[16] = {7, 7, 15, 15, 13, 13, 0, 0, 10, 15, 0, 0, 0, 0, 0, 0};
const int kDots[16] = {8, 7, 0, 7, 13, 13, 14, 1, 10, 15, 0, 8, 13, 0, 12, 0};

// Colours that belong to a drawing or a selection change places, one for one, so nothing in a picture runs together.
const int kSwap[16] = {0, 5, 4, 8, 3, 2, 1, 13, 6, 12, 11, 14, 9, 10, 15, 7};

struct State {
    bool on = false;
    int night = 0, loose = 70;      // loose: 0 keeps every colour inside its window, 100 lets it go furthest
    unsigned seed = 1;
    bool drift = true;
    ww::Clock::time_point since;
} g;

unsigned hash(unsigned a, unsigned b, unsigned c = 0) {
    unsigned h = a * 374761393u + b * 668265263u + c * 2246822519u + g.seed * 3266489917u;
    h ^= h >> 13; h *= 1274126177u;
    return h ^ (h >> 16);
}
// Chances for one thing on the desk: the same thing gets the same ones each time it is drawn.
struct Chance {
    unsigned who, n = 0;
    unsigned next() { return hash(who, ++n, 77); }
    int in(int low, int high) { return high <= low ? low : low + (int)(next() % (unsigned)(high - low + 1)); }
    bool one(int of) { return next() % (unsigned)of == 0; }
};

const uint8_t kNone = 255, kMarked = 6;

struct Field {
    int w, h;
    std::vector<uint8_t> c;
    Field(int w, int h, uint8_t v) : w(w), h(h), c((size_t)w * h, v) {}
    uint8_t& at(int x, int y) { return c[(size_t)y * w + x]; }
    void piece(TRect r, uint8_t v) {
        for (int y = std::max(0, r.a.y); y < std::min(h, r.b.y); ++y)
            for (int x = std::max(0, r.a.x); x < std::min(w, r.b.x); ++x) at(x, y) = v;
    }
    // A piece with stairs bitten out of one or two of its corners.
    void stepped(TRect r, uint8_t v, Chance& by) {
        const int W = r.b.x - r.a.x, H = r.b.y - r.a.y;
        if (W < 10 || H < 5) { piece(r, v); return; }
        const int corner = by.in(0, 3), second = by.one(3) ? (corner + 2) % 4 : -1;
        const int bite = by.in(H / 4, H * 2 / 3), deep = by.in(W / 8, W / 2);
        std::vector<int> cut((size_t)H, 0);
        for (int y = bite, x = 0; y > 0;) {            // from the end of the bite to the corner, a stair at a time
            const int tall = by.in(1, 3), wide = by.in(2, std::max(2, deep * 2 / std::max(1, bite)) + 2);
            x = std::min(deep, x + wide);
            for (int k = 0; k < tall && y > 0; ++k) cut[(size_t)--y] = x;
        }
        for (int y = 0; y < H; ++y) {
            int left = 0, right = 0;
            for (int c : {corner, second}) if (c >= 0) {
                const int d = cut[(size_t)(c < 2 ? y : H - 1 - y)];
                (c == 0 || c == 3 ? left : right) = std::max(c == 0 || c == 3 ? left : right, d);
            }
            piece(TRect(r.a.x + left, r.a.y + y, r.b.x - right, r.a.y + y + 1), v);
        }
    }
};

uint8_t other(const std::vector<int>& from, Chance& by, std::initializer_list<int> notThese) {
    const size_t at = by.next();
    for (size_t k = 0; k < from.size(); ++k) {
        const int c = from[(at + k) % from.size()];
        if (std::find(notThese.begin(), notThese.end(), c) == notThese.end()) return (uint8_t)c;
    }
    return (uint8_t)from[at % from.size()];
}

uint8_t shade(const Night& night, Chance& by, std::initializer_list<int> notThese) {
    return other(night.loud && by.in(1, 100) <= night.loud ? night.bars : night.pieces, by, notThese);
}

struct Win { TWindow* w; TRect r; unsigned who; bool dialog; };

TWwdosApp* g_app = nullptr;
bool g_slept = false;                    // there has been a dream already
std::string g_before = "monochrome";     // the colours to go back to

// Back to front, in screen cells.
std::vector<Win> windows(TDeskTop* desk) {
    std::vector<Win> out;
    if (TView* first = desk->first()) {
        TView* v = first;
        do {
            auto* w = dynamic_cast<TWindow*>(v);
            if (w && (w->state & sfVisible)) {
                TRect r = w->getBounds();
                r.move(desk->origin.x, desk->origin.y);
                const std::string id = g_app ? ww::deskIdOf(*g_app, w) : "";
                unsigned who = 5381;
                for (char c : id) who = who * 33 + (unsigned char)c;
                out.push_back({w, r, who, dynamic_cast<TDialog*>(w) != nullptr});
            }
            v = v->next;
        } while (v != first);
    }
    std::reverse(out.begin(), out.end());
    return out;
}

// One cell to and fro, each piece at a time of its own.
int sway(unsigned who, int beat) {
    if (!g.drift) return 0;
    const int at = (int)((unsigned)(beat + (int)(who % 11u)) % 11u);
    return at < 3 ? 1 : at < 6 ? 0 : at < 8 ? -1 : 0;
}

void groundPieces(Field& paper, Field& dots, const Night& night, int beat) {
    const int W = paper.w, H = paper.h, base = night.ground[0];
    Chance by{hash(1, 1)};
    const int count = 3 + W * H / 2600;
    for (int i = 0; i < count; ++i) {
        const int w = by.in(W / 7, W / 2), h = by.in(H / 6, H * 2 / 3);
        const int x = by.in(-w / 3, W - w * 2 / 3) + sway(by.who + (unsigned)i, beat), y = by.in(-h / 3, H - h * 2 / 3);
        const uint8_t c = night.loud && i == 1 ? other(night.bars, by, {base}) : i % 3 == 2 ? shade(night, by, {base}) : other(night.ground, by, {i ? -1 : base});
        paper.stepped(TRect(x, y, x + w, y + h), c, by);
    }
    if (!night.marks.empty()) {              // covered from edge to edge, but for a bare part or two
        dots.piece(TRect(0, 0, W, H), kMarked);
        for (int i = 0; i < 2; ++i) {
            const int w = by.in(W / 8, W / 3), h = by.in(H / 8, H / 3), x = by.in(-w / 3, W - w / 2), y = by.in(-h / 3, H - h / 2);
            dots.stepped(TRect(x, y, x + w, y + h), 0, by);
        }
        return;
    }
    // Where there are dots has nothing to do with where the colours are.
    for (int i = 0; i < count + 2; ++i) {
        const int w = by.in(W / 6, W / 2), h = by.in(H / 6, H / 2), x = by.in(-w / 3, W - w / 2), y = by.in(-h / 3, H - h / 2);
        dots.stepped(TRect(x, y, x + w, y + h), (uint8_t)by.in(1, 5), by);
    }
}

void windowPieces(Field& paper, Field& dots, const Win& win, const Night& night, int beat) {
    const TRect r = win.r;
    const int W = r.b.x - r.a.x, H = r.b.y - r.a.y;
    if (W < 1 || H < 1) return;
    Chance by{hash(win.who, 2)};
    const int far = win.dialog ? 0 : g.loose;
    auto slip = [&](int most) { const int m = (most * far + 50) / 100; return by.in(-m, m); };
    const int under = night.ground[0];       // not what is under it now, or a window would change colour as it is dragged
    const uint8_t main = win.dialog ? 7 : shade(night, by, {under});
    if (!far) {
        paper.piece(r, main);
    } else {
        const int dx = slip(std::max(3, W / 5)) + sway(win.who, beat), dy = slip(std::max(1, H / 6));
        TRect m(r.a.x + dx, r.a.y + dy, r.b.x + dx + slip(W / 6), r.b.y + dy + slip(H / 6));
        paper.stepped(m, main, by);
    }
    if (win.dialog) return;
    if (!night.marks.empty() && Chance{hash(win.who, 5)}.in(0, 2)) dots.piece(r, 0);       // two windows of three keep the marks out
    // Rooms inside: a slab along one side, a block somewhere, each its own colour, one of them leaning out.
    const int rooms = W * H < 200 ? 1 : W * H < 900 ? 2 : 3;
    uint8_t last = main;
    for (int i = 0; i < rooms; ++i) {
        const uint8_t c = shade(night, by, {main, last, under});
        const int lean = slip(std::max(4, W / 6)), up = slip(std::max(1, H / 7)), move = far ? sway(win.who + 3u * (unsigned)i + 5u, beat) : 0;
        TRect q;
        if (i == 0) {
            const int side = by.in(0, 3), wide = by.in(W / 5, W / 2), tall = by.in(H / 5, H / 2);
            q = side == 0 ? TRect(r.a.x, r.a.y, r.a.x + wide, r.b.y) : side == 1 ? TRect(r.b.x - wide, r.a.y, r.b.x, r.b.y)
              : side == 2 ? TRect(r.a.x, r.a.y, r.b.x, r.a.y + tall) : TRect(r.a.x, r.b.y - tall, r.b.x, r.b.y);
        } else {
            const int w = by.in(W / 6, W / 2), h = by.in(H / 6, H / 2), x = r.a.x + by.in(0, W - w), y = r.a.y + by.in(0, H - h);
            q = TRect(x, y, x + w, y + h);
        }
        q.move(lean + move, up);
        if (!far) q.intersect(r);
        far ? paper.stepped(q, c, by) : paper.piece(q, c);
        last = c;
    }
    // Thin bright bars that keep to a stretch of the frame.
    for (int i = 0, n = night.loud ? by.one(2) : W * H < 300 ? 1 : 2; i < n; ++i) {
        const uint8_t c = other(night.bars, by, {main, last});
        const int side = by.in(0, 3), from = by.in(0, 40), to = by.in(60, far ? 110 : 100);
        if (side < 2) paper.piece(TRect(side ? r.b.x - 1 : r.a.x, r.a.y + H * from / 100, side ? r.b.x : r.a.x + 1, r.a.y + H * to / 100), c);
        else paper.piece(TRect(r.a.x + W * from / 100, side == 2 ? r.a.y : r.b.y - 1, r.a.x + W * to / 100, side == 2 ? r.a.y + 1 : r.b.y), c);
    }
}

// In a sober dream one small bright patch lies over everything and belongs to nothing.
void patch(Field& paper, const Night& night, int beat) {
    if (!night.loud || g.loose < 40 || paper.w < 40 || paper.h < 16) return;
    Chance by{hash(3, 9)};
    const int w = by.in(7, 14), h = by.in(3, 5), x = by.in(4, paper.w - w - 4) + sway(by.who, beat), y = by.in(3, paper.h - h - 3);
    paper.piece(TRect(x, y, x + w, y + h), other(night.bars, by, {paper.at(x + w / 2, y + h / 2)}));
}

// What a letter is, for its ink.
enum Kind { Blank, Word, Line, Shade };
Kind kindOf(const std::string& s) {
    if (s == " ") return Blank;
    if (s.size() == 3 && (unsigned char)s[0] == 0xE2) {
        const int code = (((unsigned char)s[1] & 63) << 6 | ((unsigned char)s[2] & 63)) + 0x2000;
        if (code >= 0x2500 && code < 0x2580) return Line;
        if (code >= 0x2580 && code < 0x25A0) return Shade;
    }
    return Word;
}

const char* const kTexture[6] = {" ", ":", ".", "░", "·", "▪"};

std::vector<TScreenCell> g_truth, g_drawn;
TScreenCell* g_buffer = nullptr;
double g_us = 0;

void lift() {
    if (g_truth.empty()) return;
    if (TScreen::screenBuffer == g_buffer && (size_t)TScreen::screenWidth * TScreen::screenHeight == g_truth.size())
        for (size_t i = 0; i < g_truth.size(); ++i) if (g_buffer[i] == g_drawn[i]) g_buffer[i] = g_truth[i];
    g_truth.clear();
}

void send() {
    for (int y = 0, W = TScreen::screenWidth; y < TScreen::screenHeight; ++y)
        THardwareInfo::screenWrite(0, (ushort)y, TScreen::screenBuffer + (size_t)y * W, W);
}

void show() {
    lift();
    TDeskTop* desk = TProgram::deskTop;
    if (!g.on || !desk || !TScreen::screenBuffer) return;
    const auto t0 = std::chrono::steady_clock::now();
    const int W = TScreen::screenWidth, H = TScreen::screenHeight;
    const size_t n = (size_t)W * H;
    g_buffer = TScreen::screenBuffer;
    g_truth.assign(g_buffer, g_buffer + n);
    g_drawn = g_truth;
    const Night& night = kNights[(size_t)g.night];
    const int beat = (int)(std::chrono::duration<double>(ww::Clock::now() - g.since).count() / 2.4);

    // Whose cell it is: 0 the bare desk, 1 and up a window, 255 a menu or a bar, which keep their own colours.
    Field owner(W, H, kNone), paper(W, H, (uint8_t)night.ground[0]), dots(W, H, 0);
    TRect d = desk->getBounds();
    owner.piece(d, 0);
    auto wins = windows(desk);
    if (wins.size() > 250) wins.erase(wins.begin(), wins.end() - 250);
    groundPieces(paper, dots, night, beat);
    bool patched = false;
    for (size_t i = 0; i < wins.size(); ++i) {
        TRect r = wins[i].r;
        r.intersect(d);
        owner.piece(r, (uint8_t)(i + 1));
        if (wins[i].dialog && !patched) { patch(paper, night, beat); patched = true; }     // a dialog lies on top of it
        windowPieces(paper, dots, wins[i], night, beat);
    }
    if (!patched) patch(paper, night, beat);
    if (TProgram::application)
        if (TView* first = TProgram::application->first()) {
            TView* v = first;
            do { if (v != desk && (v->state & sfVisible)) owner.piece(v->getBounds(), kNone); v = v->next; } while (v != first);
        }

    // The paper and the ink each window has most of are its own; the rest belong to what it shows.
    std::vector<std::array<int, 32>> count(wins.size() + 1);
    for (auto& c : count) c.fill(0);
    std::vector<uint8_t> inks(n), papers(n);
    for (size_t i = 0; i < n; ++i) {
        if (owner.c[i] == kNone) continue;
        inks[i] = ww::ega(g_truth[i].attribute.getForeground(), true);
        papers[i] = ww::ega(g_truth[i].attribute.getBackground(), false);
        ++count[owner.c[i]][papers[i]];
        if (!g_truth[i].character.isWideCharTrail() && kindOf(ww::cellText(g_truth[i])) == Word) ++count[owner.c[i]][16u + inks[i]];
    }
    std::vector<std::pair<int, int>> usual;
    for (auto& c : count) usual.push_back({(int)(std::max_element(c.begin(), c.begin() + 16) - c.begin()), (int)(std::max_element(c.begin() + 16, c.end()) - c.begin() - 16)});

    std::string bare = " ";
    if (desk->background) { TScreenCell c{}; auto* b = dynamic_cast<TWibWobBackground*>(desk->background); c.character.initWithChar(b ? b->getPattern() : desk->background->pattern); bare = ww::cellText(c); }

    // Dots run on into a window where it is empty: nothing to read within three cells on the row, or one above and below.
    std::vector<bool> empty(n);
    for (size_t i = 0; i < n; ++i) empty[i] = ww::cellText(g_truth[i]) == " " && papers[i] == usual[owner.c[i] == kNone ? 0 : owner.c[i]].first;
    auto open = [&](int x, int y) {
        if (g.loose < 40) return false;
        for (int dy = -1; dy <= 1; ++dy) for (int dx = -3; dx <= 3; ++dx) {
            const int u = x + dx, v = y + dy;
            if (u < 0 || v < 0 || u >= W || v >= H || !empty[(size_t)v * W + u] || owner.at(u, v) != owner.at(x, y)) return false;
        }
        return true;
    };

    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const size_t i = (size_t)y * W + x;
        const int who = owner.c[i];
        if (who == kNone) continue;
        TScreenCell& cell = g_drawn[i];
        const std::string text = ww::cellText(cell);
        const Kind kind = kindOf(text);
        int back = paper.c[i], ink;
        const bool shadow = cell.attribute.getStyle() & slWindowShadow;
        if (shadow) back = 0;
        if (!shadow && ((who == 0 && text == bare) || (who && !wins[(size_t)who - 1].dialog && open(x, y)))) {
            const int t = dots.c[i];
            const bool here = t == 0 ? false : t == 3 || (x & 1) == 0 || t == 5;
            const Mark* mark = nullptr;
            if (t == kMarked) for (auto& m : night.marks) if (m.paper == back) { mark = &m; break; }
            cell.character.initWithMultiByteChar(TStringView(mark ? mark->text.c_str() : here && t != kMarked ? kTexture[t] : " "));
            ink = mark ? mark->ink : kDots[back];
        } else if (!shadow && papers[i] != usual[(size_t)who].first && kind != Line) {   // a selection, a button, a picture
            back = kSwap[papers[i]];
            if (back == paper.c[i]) back = kLine[back];
            ink = kSwap[inks[i]];
            if (kind == Word && ww::contrast(ink, back) < 3.5) ink = ww::plainInk(back);
            if (kind == Shade && ink == back && inks[i] != papers[i]) ink = kLine[back];
        } else if (kind == Line) {
            ink = kLine[back];
        } else {
            const int mine = usual[(size_t)who].second;
            ink = inks[i] == mine ? kInk[back][0] : kInk[back][1 + (inks[i] & 1)];
            if (kind == Shade) ink = inks[i] == papers[i] ? back : kSwap[inks[i]] == back ? kLine[back] : kSwap[inks[i]];
        }
        cell.attribute.setForeground(ww::egaRGB(ink));
        cell.attribute.setBackground(ww::egaRGB(back));
        cell.attribute.setStyle(0);
    }
    std::copy(g_drawn.begin(), g_drawn.end(), g_buffer);
    send();
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
    g_us = g_us == 0 ? us : g_us * .98 + us * .02;
}

// A desk somebody starts for themselves starts in a dream, a different one each time, until they turn it off; the file
// DREAM in the desk's own folder remembers. A desk with a folder given to it (tests, films, a tool's desk) starts as it
// always did unless that file says on, and WWDOS_THEME decides over both.
bool g_ready = false;
std::string noted() { return life::home() + "/DREAM"; }
bool startsDreaming() {
    if (std::getenv("WWDOS_THEME")) return false;
#ifdef __EMSCRIPTEN__
    return false;
#else
    std::string word;
    if (std::ifstream(noted()) >> word) return word == "on";
    const char* given = std::getenv("WWDOS_HOME");
    return !given || !*given;
#endif
}

// A list of colours by number or name, `14,9,hot pink`. False when one is not a colour.
bool colours(const std::string& said, std::vector<int>& out) {
    std::vector<int> got;
    std::stringstream in(said);
    for (std::string one; std::getline(in, one, ',');) {
        if ((got.empty() || got.back() >= 0) && !one.empty()) got.push_back(ww::colourOf(one));
    }
    if (got.empty() || std::find(got.begin(), got.end(), -1) != got.end()) return false;
    out = got;
    return true;
}

// `14:5:■,7:1:○`: on yellow purple squares, on grey blue rings. One mark a cell wide each.
bool marksOf(const std::string& said, std::vector<Mark>& out) {
    std::vector<Mark> got;
    std::stringstream in(said);
    for (std::string one; std::getline(in, one, ',');) {
        const size_t a = one.find(':'), b = a == std::string::npos ? a : one.find(':', a + 1);
        if (b == std::string::npos) return false;
        Mark m{ww::colourOf(one.substr(0, a)), ww::colourOf(one.substr(a + 1, b - a - 1)), one.substr(b + 1)};
        const TStringView text(m.text);
        if (m.paper < 0 || m.ink < 0 || m.text.empty() || (unsigned char)m.text[0] < 32 || TText::width(text) != 1 || TText::next(text) != m.text.size()) return false;
        got.push_back(m);
    }
    out = got;
    return true;
}

std::string state() {
    return std::string("{\"on\":") + (g.on ? "true" : "false") + ",\"night\":\"" + kNights[(size_t)g.night].name + "\",\"loose\":" + std::to_string(g.loose) +
           ",\"seed\":" + std::to_string(g.seed) + ",\"drift\":" + (g.drift ? "true" : "false") + ",\"show_us\":" + std::to_string((int)g_us) + "}";
}

std::string exec(TWwdosApp& app, const std::string&, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    std::string action = p.str("action", p.has("night") || p.has("loose") || p.has("seed") || p.has("drift") || p.has("ground") || p.has("pieces") || p.has("bars") || p.has("marks") || p.has("loud") ? "on" : "state");
    if (action == "state") return state();
    if (action == "toggle") action = g.on ? "off" : g_slept ? "another" : "on";      // a different dream each time
    if (action != "on" && action != "off" && action != "another") return "err action is on, off, toggle, another or state";
    int night = g.night;
    const int mine = (int)kNights.size() - 1;
    if (p.has("ground") || p.has("pieces") || p.has("bars") || p.has("marks") || p.has("loud")) {
        if (action == "off") return "err ground=, pieces=, bars=, marks= and loud= make a dream; leave out action=off";
        Night made = kNights[(size_t)mine];
        if (!p.has("night") && g.night != mine) made.marks.clear(), made.loud = 0;
        if (p.has("ground") && !colours(p.str("ground"), made.ground)) return "err ground is colours, the first the most: ground=14,0 or ground=yellow,black";
        if (p.has("pieces") && !colours(p.str("pieces"), made.pieces)) return "err pieces is colours, one named twice comes up twice as often: pieces=9,9,11,7";
        if (p.has("bars") && !colours(p.str("bars"), made.bars)) return "err bars is colours: bars=4,10";
        if (p.has("marks") && !marksOf(p.str("marks"), made.marks)) return "err marks is paper:ink:mark, a mark one cell wide: marks=14:5:■,7:1:○";
        made.loud = std::min(100, std::max(0, p.num("loud", made.loud)));
        kNights[(size_t)mine] = made;
        night = mine;
    } else if (p.has("night")) {
        const std::string name = p.str("night");
        night = -1;
        for (size_t i = 0; i < kNights.size(); ++i) if (name == kNights[i].name || name == std::to_string(i + 1)) night = (int)i;
        if (night < 0) {
            std::string all;
            for (auto& k : kNights) all += (all.empty() ? "" : ", ") + std::string(k.name);
            return "err night is one of " + all;
        }
    }
    const int loose = p.num("loose", g.loose);
    if (loose < 0 || loose > 100) return "err loose goes from 0 to 100";
    if (action == "off") { if (g.on) api_set_theme_variant(app, g_before); return state(); }
    if (action == "another") {
        g.seed = ww::dice() % 100000u + 1;
        night = (g.night + 1 + (int)(g.seed % (unsigned)(mine - 1))) % mine;       // `mine` only when it is asked for
    }
    if (p.has("seed")) g.seed = (unsigned)p.num("seed", 1);
    g_slept = true;
    g.night = night;
    g.loose = loose;
    g.drift = p.on("drift", g.drift);
    if (!g.on) { g_before = ww::themeName(ww::theme()); api_set_theme_variant(app, "dream"); }
    return state();
}

}  // namespace

namespace dream {

bool on() { return g.on; }
void turn(bool wanted) {
    if (wanted == g.on) return;
    lift();
    g.on = wanted;
    g.since = ww::Clock::now();
    if (!wanted && TScreen::screenBuffer) send();
    if (g_ready) std::ofstream(noted()) << (wanted ? "on" : "off") << "\n";
}

}  // namespace dream

WW_DESK_FEATURE(dream) {
    f.commands = {
        {"dream", "The dream colours (docs/dream.md), where colour comes loose from the windows and the words stay put: action=on|off|toggle|another|state (toggle brings a different dream each time); night=pamp|gake|tripod|ribs|pudding|wobble|kettle|orchard which colours, sober ones clerk|lagoon|ledger|office, loud ones asleep|limes|shelves|upside|cards|alert|shift|kiosk, or your own: ground= pieces= bars= colours by number or name with commas, marks=14:5:■,7:1:○ paper:ink:mark for the bare desk, loud= how many pieces in a hundred are a bar's colour, loose=0..100 how far they leave their windows, seed=, drift=0 holds them still. set_theme_variant variant=dream turns it on too", false},
    };
    f.exec = exec;
    f.start = [](TWwdosApp& app) {
        g_app = &app;
        const char* asked = std::getenv("WWDOS_THEME");
        if (asked && std::string(asked) == "dream") api_set_theme_variant(app, "dream");
        else if (startsDreaming()) {
            g_slept = true;
            g.night = (int)(ww::dice() % (kNights.size() - 1));
            g.seed = ww::dice() % 100000u + 1;
            api_set_theme_variant(app, "dream");
        }
        g_ready = true;
    };
    f.menu = {{"Dream colo~u~rs on/off", "dream action=toggle"}};     // this fills the last of the features' forty places
    f.screenShow = show;
    f.screenLift = lift;
}
