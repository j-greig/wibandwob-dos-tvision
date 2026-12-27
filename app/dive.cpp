// Breathe in (dive.h, docs/dive.md).
//
// Everything moves in steps of a 25th of a second. Depth is in metres and a row of the desk is half
// of one; the room stays in the middle and the sea goes past it.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TBackground
#define Uses_TWindow
#define Uses_TFrame
#define Uses_TText
#include "desk_clock.h"
#include "dive.h"
#include "art_view.h"
#include "cell_canvas.h"
#include "ega_theme.h"
#include "figlet_utils.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <set>
#include <sstream>

namespace dive {

void (*heard)(const std::string& what) = nullptr;

namespace {

using cells::Canvas;
using cells::glyphs;
using cells::length;
using Clock = ww::Clock;
const double kStep = 1. / 25;
const double kRow = .5;                         // metres in a row of the desk
const double kDeepest = 270;                    // where the enormous one is
const int kPaper = 14;                          // the light in the room

struct Being { std::string says, keep, shown, mouth {"◡"}; };
struct State {
    bool on {false}, self {true}, asleep {true}, inside {false}, breath {false}, ours {false};
    bool big {false};                           // letters of 3 x 5 cells, for a film: one of them speaks at a time
    int light {kPaper};                         // the paper of the room
    int turn {0};                               // who spoke last: 0 Wib, 1 Wob
    double depth {0}, to {0}, rate {8}, speed {0};
    double air {1}, airTo {1};                  // how many roomfuls there are
    double eye {0}, eyeTo {0};
    int beat {0}, saidAt {0}, tens {0};
    double w0 {58}, h0 {26};
    Being wib, wob;
    std::string cat, sea;
    TWindow* room {nullptr};
    std::vector<std::pair<TWindow*, TRect>> others;
    Clock::time_point last;
    double due {0};
} g;

void tell(const std::string& s) { if (heard) heard(s); }

std::vector<std::string> wordsOf(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> out;
    for (std::string w; in >> w;) out.push_back(w);
    return out;
}
std::string bare(const std::string& w) {
    std::string o;
    for (unsigned char c : w) if (c >= 0x80 || std::isalnum(c) || c == '\'') o += (char) std::tolower(c);
    return o;
}

// How much a sentence misses a word: 0 not at all.
double worth(const std::string& w) {
    static const std::set<std::string> air = {"quite", "rather", "very", "really", "just", "ever", "so", "actually", "perhaps", "a", "an", "the", "that", "for", "once", "some", "any", "than", "then", "bit", "also", "well"};
    static const std::set<std::string> glue = {"is", "are", "was", "were", "be", "been", "being", "it", "it's", "its", "to", "of", "in", "on", "at", "by", "as", "and", "or", "but", "if", "this", "there", "there's", "has", "have", "had", "do", "does", "did", "will", "would", "could", "should", "can", "we've", "we're", "you're", "they", "their", "from", "up", "down", "out", "what", "which", "who", "how", "when", "where", "because", "about"};
    static const std::set<std::string> heart = {"you", "we", "us", "our", "not", "no", "yes", "love", "never", "always", "here", "home", "with", "please", "sorry", "help"};
    if (air.count(w)) return 0;
    if (glue.count(w)) return 1;
    if (heart.count(w)) return w == "you" || w == "yes" ? 5 : w == "with" ? 3.5 : 4;
    return 2 + std::min<size_t>(8, w.size()) * .1;
}

std::vector<std::string> wrap(const std::string& s, int columns) {
    std::vector<std::string> rows;
    for (const std::string& w : wordsOf(s)) {
        if (!rows.empty() && length(rows.back()) + 1 + length(w) <= columns) rows.back() += " " + w;
        else rows.push_back(w);
    }
    return rows;
}

// ---------------------------------------------------------------- drawing

// The eye of the enormous one, open from 0 to 1.
void drawEye(Canvas& c, int cx, int cy, double rx, double ry, double open, bool lamp) {
    if (open <= .02) return;
    const char* const spokes[] = {"-", "\\", "|", "/"};
    const double wander = std::sin(g.beat * .017) * 2;
    for (int y = (int) (cy - ry); y <= cy + ry; ++y) for (int x = (int) (cx - rx); x <= cx + rx; ++x) {
        const double u = (x - cx) / rx, v = (y - cy) / ry, lid = open * std::min(.96, std::sqrt(std::max(0., 1 - std::pow(std::fabs(u), 1.7))));
        if (std::fabs(v) > lid) continue;
        const double dx = x - cx - wander, dy = (y - cy) * 2., r = std::sqrt(dx * dx + dy * dy) / (2 * ry);
        const int turn = (int) std::floor(std::atan2(dy, dx) / M_PI * 4 + 8.5) % 4;
        const bool edge = std::fabs(v) > lid - 1.1 / ry;
        if (edge) c.put(x, y, v < 0 ? "▄" : "▀", lamp ? 0 : 8, lamp ? 8 : 0);
        else if (r < .40 + .03 * std::sin(g.beat * .06)) c.put(x, y, " ", 0, 0);
        else if (r < .74) c.put(x, y, art::hash(x / 2 + 91, y) > .25 ? spokes[turn] : "·", r < .56 ? 11 : 15, r < .56 ? 1 : 3);
        else c.put(x, y, art::hash(x, y + 7) > .93 ? "~" : art::hash(x + 5, y) > .97 ? "," : " ", 7, 15);
    }
}

// What there is on the way down: metres, column (from the middle), how fast it goes across, ink, paper, rows.
struct Thing { double m; int x; double drift; int ink, paper; std::vector<const char*> rows; };
const std::vector<Thing>& things() {
    static const std::vector<Thing> all = {
        {6, -31, .5, 0, 11, {" ___/|", "/`o```\\__/|", "\\_`````__`|", "  \\___/  \\|"}},
        {10, 28, -.4, 15, -1, {"  o   o o", "o  o o   o", " o  o  o"}},
        {17, 25, -.8, 14, -1, {"<o)))<   <o)))<", "    <o)))<", " <o)))<    <o)))<", "     <o)))<"}},
        {27, -34, 0, 10, -1, {"  )", " (   )", "  ) (", " (   )", "  ) (", " (   )", "  ) (", " (   )", "  ) (", " (   )", "  ) (", " (   )", "  ) (", " (   )", "  ) ("}},
        {33, 24, .2, 13, 5, {"   ______", " /````````\\", "|``````````|", "\\_/\\_/\\_/\\_/", " | |  | | |", " |  | |  |", "  | |  | |", " |  |   |", "  |  |"}},
        {47, -30, 1.1, 15, 9, {"            __", "    _______/``\\____", "  /``````````````o`\\__", " /`````````````````___>", "<_____````_________/", "      \\``/", "       \\/"}},
        {58, 27, -.3, 12, -1, {"  (\\  /)", "  _\\\\//_", " (_o__o_)", "  //||\\\\"}},
        {71, -29, 0, 7, 0, {"      |", "      |\\", "   |  | \\", "   |\\ |__\\", " __|_\\|______", " \\``o``o``o`/", "  \\________/", "``````````````"}},
        {88, 22, -.9, 11, -1, {"~~~~~~~~~~~~~~~~~~~~\\", "                     \\~~~~~~~~~~~~~~\\", "                                     \\~~~~~~~~~~~~~<:"}},
        {104, -30, .3, 13, -1, {"    .-.", "   (   )", "    `~`", "   ) ( )", "  (  ) (", "   ) (  )"}},
        {124, 24, 0, 10, -1, {"      *", "      |", "  ____|____", " /o    \\  /|", "<  VVVV  < |", " \\_AAAA_/ \\|"}},
        {146, -28, .6, 14, -1, {" .  .  .  .  .  .", "  \\_.__.__.__.__/<"}},
        {168, 26, -.2, 11, -1, {" o . . . . . o", "   o . . . o"}},
        {190, -26, .1, 12, -1, {"   *       *", "      *"}},
        {212, 22, 0, 9, -1, {" .    .", "    ."}},
    };
    return all;
}

struct Look { int ink, paper; const char* mark; };
Look water(double m, int x, int y) {
    const double h = art::hash(x, y), w = art::hash(x + 700, y);
    struct Band { double from; int paper, ink; };
    static const Band bands[] = {{0, 3, 11}, {16, 9, 11}, {62, 1, 9}, {150, 0, 1}, {1e9, 0, 8}};
    int b = 0;
    while (m >= bands[b + 1].from) ++b;
    // the last metres of a band are stippled with the next one
    const double left = bands[b + 1].from - m, wide = b == 0 ? 5 : b == 1 ? 14 : 34;
    if (b < 3 && left < wide && w < 1.2 * (1 - left / wide)) return {bands[b + 1].paper, bands[b].paper, h < .33 ? "░" : h < .7 ? "▒" : "▓"};
    if (b == 3) return h > .985 ? Look{8, 0, "·"} : h > .975 && m < 230 ? Look{1, 0, "'"} : Look{0, 0, " "};
    if (b == 0 && m < 3) return {15, 3, h > .72 ? "~" : " "};
    return {bands[b].ink, bands[b].paper, h > .965 ? "~" : h > .94 ? "-" : h > .932 ? "." : " "};
}

Canvas* g_sea = nullptr;

Canvas* sea(int W, int H) {
    auto* c = new Canvas(W, H, 0);
    const int cx = W / 2, cy = H / 2;
    const auto rowOf = [&](double m) { return cy + (int) std::floor((m - g.depth) / kRow + .5); };
    const int top = rowOf(0), first = (int) std::floor(g.depth / kRow + .5) - cy;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const int world = y + first;                            // the row of the sea, so its marks go past with it
        if (y < top) {
            const double n = art::noise((x + g.beat * .02) * .055 + 40, world * .21);
            c->put(x, y, n > .72 ? "@" : n > .66 ? "o" : n > .61 ? "." : " ", 15, 11);
        } else if (y == top) c->put(x, y, (x + g.beat / 9) % 7 < 3 ? "~" : (x + g.beat / 9) % 7 < 5 ? "-" : "_", 15, 3);
        else { const Look l = water(world * kRow, x + g.beat / 40, world); c->put(x, y, l.mark, l.ink, l.paper); }
    }
    for (const Thing& t : things()) {
        const double go = t.drift * (g.depth - t.m) * .6;
        const int x0 = cx + t.x + (int) std::lround(go) - 6, y0 = rowOf(t.m);
        for (size_t r = 0; r < t.rows.size(); ++r) c->text(x0, y0 + (int) r, t.rows[r], t.ink, t.paper);
    }
    if (!g.inside) drawEye(*c, cx, cy, std::min(W * .47, 60.), H * .36, g.eye, false);

    // The rope, with a knot every ten metres, and the boat it hangs from. At the start that is their roof.
    const int roof = cy - (int) std::lround(g.h0 / 2);
    const int boat = std::min(top, g.depth < 14 ? std::max(roof + 0, top - (int) g.h0) : top);
    for (int y = boat; y < cy; ++y) {
        const int m = (int) std::lround((y + first) * kRow * 2);
        c->put(cx + 9, y, "│", y < top + 30 ? 0 : 7);
        if (m > 0 && m % 20 == 0) c->text(cx + 10, y, "o" + std::to_string(m / 2), g.depth < 60 ? 0 : 15);
    }
    if (boat > -12) {
        const int bx = cx + 2;
        c->text(bx, boat - 5, g.asleep ? "  /ᐠ-ﻌ-ᐟ\\" : "  /ᐠ｡ﻌ｡ᐟ\\", 0);
        c->text(bx - 1, boat - 4, "  (       )", 0);
        c->text(bx - 4, boat - 3, "\\``````````````````/", 0, 12);
        c->text(bx - 3, boat - 2, "\\````````````````/", 0, 12);
        c->text(bx - 2, boat - 1, "\\______________/", 0, 12);
        if (!g.cat.empty()) c->text(bx + 5 - length(g.cat) / 2, boat - 7, " " + g.cat + " ", 15, 0, true);
    }
    if (g.breath) for (int i = 0; i < 90; ++i) {                // it breathes out
        const double age = std::fmod(g.beat * (.35 + .25 * art::hash(i, 3)) + i * 7.7, H + 8);
        const double spread = 3 + age * .5, x = cx + (art::hash(i, 9) - .5) * 2 * std::max(4., W * .34 - spread * .6) + std::sin(g.beat * .08 + i);
        c->put((int) x, H - (int) age, i % 5 == 0 ? "O" : i % 3 == 0 ? "h" : i % 2 ? "o" : "°", i % 4 ? 15 : 11);
    }
    return c;
}

// The enormous one has all the room there is, so its letters stand a long way apart.
void drawBig(Canvas& c, const std::string& s, int y, int ink, int paper) {
    if (s.empty()) return;
    int shown = (g.beat - g.saidAt) / 3;
    std::vector<std::string> rows;
    const int apart = 4;
    for (const std::string& w : wordsOf(s)) {
        if (!rows.empty() && (length(rows.back()) + 1 + length(w)) * apart < c.W - 4) rows.back() += " " + w;
        else rows.push_back(w);
    }
    for (const std::string& r : rows) {
        const int n = length(r), x0 = (c.W - (n - 1) * apart) / 2;
        glyphs(r, [&](int i, const std::string& ch) { if (shown-- > 0 && ch != " ") c.text(x0 + i * apart - 1, y, " " + ch + " ", ink, paper, true); });
        y += 3;
    }
}

const char* const kHead[] = {"╭─╮ ╭─╮", "│◕└─┘◕│", "", "└─────┘"};
std::string headRow(int r, int who) {
    if (r == 2) return "│  " + (who ? g.wob : g.wib).mouth + "  │";
    return r == 1 && (g.beat + who * 60) % 120 < 5 ? "│-└─┘-│" : kHead[r];
}
int skin(int who) { return who ? g.light == 15 ? 14 : 15 : 13; }
const char* const kLegs[] = {"   │   ", "  ╱│╲  ", " ╱ │ ╲ "};
const int kInk[] = {5, 1};

class TRoomView : public TArtView {
public:
    explicit TRoomView(const TRect& r) : TArtView(r, "room", 1000) {}
    void draw() override {
        const int w = size.x, h = size.y;
        if (w <= 0 || h <= 0) return;
        Canvas c(w, h, g.light);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) c.put(x, y, " ", 0, g.light);
        const int cx = w / 2;
        // the part of a room larger than the desk that is on it
        const int wide = std::min(w, (int) TProgram::deskTop->size.x), above = std::max(0, (h - TProgram::deskTop->size.y) / 2);
        std::string shown[2];
        const Being* who[] = {&g.wib, &g.wob};
        if (g.big && !g.inside) speakBig(c, shown);
        else if (h >= 10 && w >= 19) {                  // room to stand up
            const int ground = std::min(h - 1, h / 2 + (h > 40 ? 11 : 10));
            for (int y = ground + 1; y < h; ++y) for (int x = 0; x < w; ++x) c.put(x, y, (x + y * 3) % 11 ? " " : "`", 0, 6);
            for (int x = 0; x < w; ++x) c.put(x, ground, "_", 0);
            if (g.inside) { const double tall = std::min(13., (ground - 5 - above) / 2.); drawEye(c, cx, ground - 4 - (int) tall, std::min(wide * .47, 37.), tall, g.eye, true); }
            if (w >= 50 && h >= 20) {
                c.text(cx + 19, ground - 5, " _______", 0); c.text(cx + 19, ground - 4, "|_______|", 0, 12); c.text(cx + 19, ground - 3, " |     |", 0);
                c.text(cx + 19, ground - 2, " |     |", 0); c.text(cx + 19, ground - 1, " |     |", 0); c.text(cx + 20, ground - 6, " (_)>", 0);
                c.text(cx - 27, ground - 8, "|----|", 6);
                for (int y = 0; y < std::min(ground - 15, 3); ++y) c.put(cx + 1, y, "|", 0);
                if (h < 40) { c.text(cx - 2, 3, " /```\\", 0, 12); c.text(cx - 2, 4, "/_____\\", 0, 12); c.text(cx - 26, 3, ".-----.", 0, 11); c.text(cx - 26, 4, "|`~`~`|", 0, 11); c.text(cx - 26, 5, "|~`~`~|", 0, 11); c.text(cx - 26, 6, "'-----'", 0, 11); }
                for (int y = ground - 7; y <= ground; ++y) c.text(cx - 27, y, y % 2 ? "|----|" : "|    |", 6);
            }
            const int far = w >= 40 ? 9 : w >= 27 ? 6 : 5;
            const int head = ground - 6;
            for (int i : {0, 1}) {
                const int x = cx + (i ? far : -far) - (i ? 3 : 3) + (w % 2 && i ? 1 : 0);
                for (int r = 0; r < 4; ++r) c.text(x, head + r, headRow(r, i), 0, skin(i), true);
                for (int r = 0; r < 3; ++r) c.text(x, head + 4 + r, kLegs[r], 0);
            }
            speak(c, head, w >= 40 ? 34 : w - 2, shown);
        } else if (h >= 6 && w >= 16) {                 // room to sit
            const int head = h - 4;
            for (int i : {0, 1}) for (int r = 0; r < 4; ++r) c.text(i ? cx + 1 : cx - 7, head + r, headRow(r, i), 0, skin(i), true);
            speak(c, head, w - 1, shown);
        } else {                                        // room for a face and a word
            const char* const face[] = {"༼◕‿◕‿⚆༽", "༼⚆‿◕‿◕༽"};
            const int each = std::max(1, h / 2);
            for (int i : {0, 1}) {
                const int y = i * each + (h - each * 2) / 2;
                c.text(0, y, face[i], 0, skin(i), true);
                const auto rows = fit(who[i]->says, w - 8, each, who[i]->keep);
                for (size_t r = 0; r < rows.size(); ++r) { c.text(8, y + (int) r, rows[r], kInk[i]); shown[i] += (r ? " " : "") + rows[r]; }
            }
        }
        if (g.inside) drawBig(c, g.sea, std::max(1, above), 0, 11);
        if (g.inside && w > 60) {
            const int y = std::min(h - 1, h / 2 + (h > 40 ? 11 : 10)) + 5;
            c.text(cx + 20, y - 1, g.asleep ? " /ᐠ-ﻌ-ᐟ\\ " : " /ᐠ｡ﻌ｡ᐟ\\ ", 15, 0, true);
            c.text(cx + 20, y, "(       )", 15, 0, true);
            if (!g.cat.empty()) c.text(std::min(cx + 24 - length(g.cat) / 2, cx + wide / 2 - length(g.cat) - 3), y - 3, " " + g.cat + " ", 15, 0, true);
        }
        for (int i : {0, 1}) notice(i ? g.wob : g.wib, i ? "wob" : "wib", shown[i]);
        for (int y = 0; y < h; ++y) writeBuf(0, y, w, 1, &c.cells[(size_t) y * w]);
    }
    std::string describeState() const override {
        std::ostringstream o;
        o << "a room of air " << (int) g.depth << " metres down, " << size.x << " by " << size.y;
        return o.str();
    }
    bool describeText(std::vector<std::string>& out) const override {
        if (!g.wib.shown.empty()) out.push_back("wib: " + g.wib.shown);
        if (!g.wob.shown.empty()) out.push_back("wob: " + g.wob.shown);
        return true;
    }

private:
    // Large letters need the room, so they stand only where it is high, and where it is lowest there is one head and one word.
    static void speakBig(Canvas& c, std::string* shown) {
        const int w = c.W, h = c.H, cx = w / 2, i = g.turn;
        const bool stands = h >= 22, alone = h < 8 || w < 15;
        const int head = stands ? h - 8 : alone ? (h - 4) / 2 : h - 4, left = alone ? 8 : 0;
        const int lines = alone ? (h >= 5 ? 1 : 0) : (head + 1) / 5;          // the lowest row of a line is for the tails of g, p and y
        if (stands) for (int x = 0; x < w; ++x) { c.put(x, h - 2, "_", 0); c.put(x, h - 1, " ", 0, 6); }
        const Being& b = i ? g.wob : g.wib;
        const auto rows = fit(b.says, (w - left) / 3, lines, b.keep);
        int y = alone ? (h - 5) / 2 : std::max(0, (head + 1 - 5 * (int) rows.size()) / 2);
        for (const auto& line : rows) {
            const int x = left + (w - left - 3 * length(line)) / 2;
            for (const auto& cells : figlet::renderLines(line, "letters")) c.text(x, y++, cells, kInk[i]);
            shown[i] += (shown[i].empty() ? "" : " ") + line;
        }
        for (int k : {0, 1}) {
            if (alone && k != i) continue;
            const int far = w >= 40 ? 9 : w >= 27 ? 6 : 4, x = alone ? 0 : cx + (k ? far : -far) - 3;
            for (int r = 0; r < 4; ++r) c.text(x, head + r, headRow(r, k), 0, skin(k), true);
            if (stands) for (int r = 0; r < 3; ++r) c.text(x, head + 4 + r, kLegs[r], 0);
        }
    }
    // Both of them above their heads: Wib to the left and higher, Wob to the right.
    static void speak(Canvas& c, int head, int columns, std::string* shown) {
        const Being* who[] = {&g.wib, &g.wob};
        const bool both = !g.wib.says.empty() && !g.wob.says.empty();
        const int space = std::min(head - (both && head > 5 ? 1 : 0), 10), each = both ? space / 2 : space;
        std::vector<std::string> rows[2];
        for (int i : {0, 1}) rows[i] = fit(who[i]->says, columns, both && i == 0 ? std::max(1, space - each) : each, who[i]->keep);
        const int gap = both && head > 5 && (int) (rows[0].size() + rows[1].size()) < head ? 1 : 0;
        int y = head - (int) (rows[0].size() + rows[1].size()) - gap - (head > 8 ? 1 : 0);
        const int lean = c.W >= 40 ? 3 : 0;
        for (int i : {0, 1}) {
            int wide = 0;
            for (const auto& r : rows[i]) wide = std::max(wide, length(r));
            const int x = i ? c.W / 2 + std::min((c.W - 1) / 2, columns / 2) + lean - wide : c.W / 2 - std::min(c.W / 2, columns / 2) - lean;
            for (const auto& r : rows[i]) { c.text(x, y++, r, kInk[i], g.light, true); shown[i] += (shown[i].empty() ? "" : " ") + r; }
            if (i == 0) y += gap;
        }
    }
    static void notice(Being& b, const char* name, const std::string& now) {
        if (now == b.shown) return;
        const auto was = wordsOf(b.shown), is = wordsOf(now);
        const auto all = wordsOf(b.says);
        if (!was.empty() && !is.empty() && std::find(all.begin(), all.end(), was[0]) != all.end()) {
            for (const auto& w : was) if (std::find(is.begin(), is.end(), w) == is.end()) tell(std::string("lose ") + name + " " + w);
            for (const auto& w : is) if (std::find(was.begin(), was.end(), w) == was.end()) tell(std::string("find ") + name + " " + w);
        }
        b.shown = now;
    }
};

// A window that can be as small as two faces and larger than the desk.
class TRoomWindow : public TWindow {
public:
    explicit TRoomWindow(const TRect& r) : TWindowInit(&TRoomWindow::initFrame), TWindow(r, "air", wnNoNumber), view(nullptr) {
        TRect in = getExtent();
        in.grow(-1, -1);
        insert(view = new TRoomView(in));
        setState(sfShadow, False);
        growMode = 0;
    }
    ~TRoomWindow() override { if (g.room == this) g.room = nullptr; }
    void sizeLimits(TPoint& min, TPoint& max) override { min.x = 16; min.y = 4; max.x = max.y = 400; }
    void depth() {
        std::ostringstream o;
        if (g.depth > .5) o << (int) std::lround(g.depth) << " m"; else o << "air";
        delete[] title;
        title = newStr(o.str().c_str());
        if (frame) frame->drawView();
    }
    TRoomView* view;
};

// ---------------------------------------------------------------- the law

double squeeze() { return g.air / (1 + g.depth / 10); }                    // how many roomfuls it looks like from outside

TRect shape() {
    TDeskTop* desk = TProgram::deskTop;
    const double area = g.w0 * g.h0 * squeeze();
    const double deep = std::min(1., g.depth / kDeepest), broad = g.w0 / g.h0 + (3.5 - g.w0 / g.h0) * deep;
    const int w = std::max(16, (int) std::lround(std::sqrt(area * broad))), h = std::max(4, (int) std::lround(std::sqrt(area / broad)));
    const int x = (int) std::floor((desk->size.x - w) / 2.), y = (int) std::floor((desk->size.y - h) / 2.);
    return TRect(x, y, x + w, y + h);
}

std::vector<TWindow*> windows() {
    std::vector<TWindow*> out;
    TView* first = TProgram::deskTop->first();
    for (TView* v = first; v; v = v->next == first ? nullptr : v->next)
        if (auto* w = dynamic_cast<TWindow*>(v)) if (w->state & sfVisible) out.push_back(w);
    return out;
}

void show() {
    TDeskTop* desk = TProgram::deskTop;
    delete g_sea;
    g_sea = sea(desk->size.x, desk->size.y);
    if (!g.inside) drawBig(*g_sea, g.sea, 2, 15, 0);
    if (g.room) {
        TRect r = shape();
        static_cast<TRoomWindow*>(g.room)->depth();
        if (r != g.room->getBounds()) g.room->locate(r);
    }
    // Any other window on the desk is full of air too, and shrinks where it stands.
    const std::vector<TWindow*> open = windows();
    g.others.erase(std::remove_if(g.others.begin(), g.others.end(), [&](const std::pair<TWindow*, TRect>& o) { return std::find(open.begin(), open.end(), o.first) == open.end(); }), g.others.end());
    for (auto& o : g.others) {
        const double s = std::sqrt(std::min(1., squeeze()));
        const TRect& r = o.second;
        const int w = std::max(16, (int) std::lround((r.b.x - r.a.x) * s)), h = std::max(6, (int) std::lround((r.b.y - r.a.y) * s));
        const int x = (r.a.x + r.b.x - w) / 2, y = (r.a.y + r.b.y - h) / 2;
        TRect n(x, y, x + w, y + h);
        if (n != o.first->getBounds()) o.first->locate(n);
    }
    if (desk->background) desk->background->drawView();
    if (g.room) static_cast<TRoomWindow*>(g.room)->view->drawView();
}

void advance() {
    ++g.beat;
    const double left = g.to - g.depth, want = std::max(-g.rate, std::min(g.rate, left * 1.2));
    g.speed += (want - g.speed) * .06;
    g.depth = std::max(0., g.depth + g.speed * kStep);
    if (std::fabs(left) < .05 && std::fabs(g.speed) < .1) { if (g.speed != 0) tell("there " + std::to_string((int) std::lround(g.to))); g.depth = g.to; g.speed = 0; }
    g.air += (g.airTo - g.air) * .02;
    g.eye += std::max(-.03, std::min(.03, g.eyeTo - g.eye));
    const int tens = (int) (g.depth / 10);
    if (tens != g.tens) { g.tens = tens; tell("metres " + std::to_string(tens * 10)); }
}

void turn(bool to) {
    if (to == g.on || !TProgram::deskTop) return;
    g.on = to;
    TDeskTop* desk = TProgram::deskTop;
    if (to) {
        g.others.clear();
        for (TWindow* w : windows()) if (w != g.room) g.others.push_back({w, w->getBounds()});
        g.w0 = std::min(58, desk->size.x - 2);
        g.h0 = std::min<double>(26, desk->size.y * .6);
        g.speed = 0;
        if (!g.room) { g.ours = true; desk->insert(createRoom(shape())); }
        g.last = Clock::now();
        show();
        return;
    }
    const auto now = windows();
    for (auto& o : g.others) if (std::find(now.begin(), now.end(), o.first) != now.end()) o.first->locate(o.second);
    g.others.clear();
    if (g.room && g.ours) g.room->close();
    g.ours = false;
    delete g_sea;
    g_sea = nullptr;
    if (desk->background) desk->background->drawView();
}

std::string quoted(const std::string& s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if ((unsigned char) c >= 32) o += c; } return o + '"'; }

std::string stateJson() {
    std::ostringstream o;
    const TRect r = g.room ? g.room->getBounds() : TRect(0, 0, 0, 0);
    o << "{\"on\":" << (g.on ? "true" : "false") << ",\"depth\":" << g.depth << ",\"to\":" << g.to << ",\"air\":" << g.air << ",\"eye\":" << g.eye
      << ",\"room\":[" << r.a.x << "," << r.a.y << "," << r.b.x - r.a.x << "," << r.b.y - r.a.y << "],\"wib\":" << quoted(g.wib.shown) << ",\"wob\":" << quoted(g.wob.shown) << "}";
    return o.str();
}

}  // namespace

std::string fewer(const std::string& sentence, size_t n, const std::string& keep) {
    const auto words = wordsOf(sentence);
    if (words.size() <= n) return sentence;
    const auto last = wordsOf(keep);
    std::vector<std::pair<double, size_t>> order;
    std::set<std::string> used;                 // a word kept once is not kept twice
    for (size_t i = 0; i < words.size(); ++i) {
        const std::string b = bare(words[i]);
        double v = worth(b) + (double) i / words.size() * .3;
        for (size_t k = 0; k < last.size(); ++k) if (bare(last[k]) == b && !used.count(b)) { v = 100. - k; used.insert(b); break; }
        order.push_back({-v, i});
    }
    std::sort(order.begin(), order.end());
    order.resize(std::max<size_t>(1, n));
    std::set<size_t> in;
    for (const auto& o : order) in.insert(o.second);
    std::string out;
    for (size_t i : in) out += (out.empty() ? "" : " ") + words[i];
    if (!out.empty() && out.back() == ',') out.pop_back();
    return out;
}

std::vector<std::string> fit(const std::string& sentence, int columns, int rows, const std::string& keep) {
    if (rows < 1 || columns < 1) return {};
    for (size_t n = wordsOf(sentence).size(); n > 0; --n) {
        const auto out = wrap(fewer(sentence, n, keep), columns);
        bool narrow = true;
        for (const auto& r : out) narrow = narrow && length(r) <= columns;
        if (narrow && (int) out.size() <= rows) return out;
    }
    return {};
}

TWindow* createRoom(const TRect& bounds) {
    auto* w = new TRoomWindow(bounds);
    if (!g.room) g.room = w;
    return w;
}
bool isRoom(TWindow* w) { return dynamic_cast<TRoomWindow*>(w) != nullptr; }

bool on() { return g.on; }

void toggle() {
    if (!g.on) {
        g.depth = 0; g.to = kDeepest; g.rate = 5; g.self = true; g.air = g.airTo = 1; g.eye = 0; g.eyeTo = 0; g.inside = g.breath = false; g.big = false; g.light = kPaper; g.wib.mouth = g.wob.mouth = "◡"; g.asleep = true; g.sea.clear(); g.cat.clear();
        g.wib = {"it's ever so nice to be going somewhere with you for once", "you with nice", ""};
        g.wob = {"yes, although strictly speaking it is mostly our elbow you are with", "yes mostly elbow", ""};
    }
    turn(!g.on);
}

void tick() {
    if (!g.on || !TProgram::deskTop) return;
    const auto now = Clock::now();
    g.due += std::min(.25, std::chrono::duration<double>(now - g.last).count());
    g.last = now;
    if (!g.self) { g.due = 0; return; }
    if (g.due < kStep) return;
    for (; g.due >= kStep; g.due -= kStep) advance();
    show();
}

bool paint(int y, TScreenCell* row, int width) {
    if (!g.on || !g_sea || g_sea->W != width || y >= g_sea->H) return false;
    std::copy_n(&g_sea->cells[(size_t) y * width], width, row);
    return true;
}


std::string command(const std::string& name, const std::map<std::string, std::string>& kv) {
    auto has = [&](const char* k) { auto i = kv.find(k); return i != kv.end() && !i->second.empty(); };
    auto num = [&](const char* k, double d) { return has(k) ? std::atof(kv.at(k).c_str()) : d; };
    auto str = [&](const char* k) { auto i = kv.find(k); return i == kv.end() ? std::string() : i->second; };
    if (name == "dive") {
        if (!TProgram::deskTop) return "err no desktop";
        const bool to = num("on", 1) != 0;
        if (to && !g.on) { g.depth = g.to = 0; g.air = g.airTo = 1; g.eye = g.eyeTo = 0; g.inside = g.breath = false; g.big = false; g.light = kPaper; g.wib.mouth = g.wob.mouth = "◡"; }
        if (has("at")) { g.depth = g.to = std::max(0., std::min(400., num("at", 0))); g.speed = 0; }
        g.to = std::max(0., std::min(400., num("to", g.to)));
        if (num("stay", 0)) g.to = std::max(0., g.depth + g.speed * .8);
        g.rate = std::max(.1, num("rate", g.rate));
        g.airTo = std::max(.1, std::min(20., num("air", g.airTo)));
        g.eyeTo = std::max(0., std::min(1., num("eye", g.eyeTo)));
        g.inside = num("inside", g.inside) != 0;
        g.breath = num("breath", g.breath) != 0;
        g.big = num("big", g.big) != 0;
        if (num("light", g.light) < 0 || num("light", g.light) > 15) return "err light is a colour from 0 to 15";
        g.light = (int) num("light", g.light);
        g.asleep = num("asleep", g.asleep) != 0;
        g.self = num("auto", g.self) != 0;
        turn(to);
        if (to) show();
    } else if (name == "dive_step") {
        if (!g.on) return "err nobody is in the sea";
        for (int n = std::max(1, std::min(5000, (int) num("n", 1))); n--;) advance();
        show();
    } else if (name == "dive_say") {
        const std::string who = str("who"), what = str("says");
        if (who == "wib" || who == "wob") {
            Being& b = who == "wib" ? g.wib : g.wob;
            if (has("mouth")) { if (strwidth(kv.at("mouth").c_str()) != 1) return "err mouth is one character"; b.mouth = kv.at("mouth"); }
            if (kv.count("says") || !has("mouth")) {
                if (b.says != what) b.shown.clear();
                b.says = what;
                b.keep = str("keep");
                g.turn = who == "wob";
            }
        }
        else if (who == "cat") g.cat = what;
        else if (who == "sea") { g.sea = what; g.saidAt = g.beat; }
        else return "err who is wib, wob, cat or sea";
        if (g.on) show();
    }
    return stateJson();
}

}  // namespace dive
