// The hill: a hill made of one long sentence, climbed by taking words out of it.
//
// The text marks what it can do without: [brackets], nested. Each step takes one group out, the
// deepest first and the ones nearest the plain words last, so what is left is still a sentence.
// The words taken out land in the sea. Lines that start with @ are spoken: "@12 wib text" is said
// after twelve groups have gone. open_hill path=FILE climbs any text.
#define Uses_TText
#include "art_view.h"
#include "art_windows.h"
#include "ega_theme.h"
#include "screen_text.h"

#include <fstream>
#include <sstream>

namespace {

const char* const kHill =
#include "hills/sea.inc"
;

const int kTop = 30, kSlopeRows = 22;      // the summit's width, and the rows it takes to reach the full width
const int kLift = 7, kFlight = 13;         // ticks a group is lit before it goes, and in the air

struct Word {
    std::string text;
    std::vector<int> groups;               // outermost first
    int width {0};
    bool tight {false};                    // punctuation: no space before it
    int x {0}, y {0};                      // on the hill, or where it left the hill from
    int goneAt {-1};                       // the tick it left
    int seaRow {-1}, seaX {0};
};
struct Line { int at; char who; std::string text; };

int cells(const std::string& s) { return strwidth(s.c_str()); }

std::vector<TScreenCell> cellsOf(const char* s) {
    std::vector<TScreenCell> out(strwidth(s));
    if (!out.empty()) TText::drawStr(TSpan<TScreenCell>(out.data(), out.size()), 0, s, 0, TColorAttr(0));
    return out;
}

class THillView : public TArtView {
public:
    explicit THillView(const TRect& r) : TArtView(r, "hill", 80) { load(kHill); }
    void load(const std::string& text);
    void draw() override;
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override { out.push_back(sentence()); return true; }

private:
    void step() override;
    void restart() override;
    bool key(char c) override { if (c != 'r' && c != 'R') return false; restart(); return true; }

    std::string sentence() const;
    bool inGroup(const Word& w, int g) const { return std::find(w.groups.begin(), w.groups.end(), g) != w.groups.end(); }
    int rowWidth(int row) const { return kTop + (std::max(kTop, size.x - 4) - kTop) * std::min(row, kSlopeRows) / kSlopeRows; }
    int wait() const;
    void settle(bool now);
    void put(int x, int y, const std::string& s, int fg, int bg = -1);
    void picture(int x, int y, const char* const* rows, int n, int split, int fgLeft, int fgRight, int solidRows, int solidCols = 99);
    void climbers(int y);

    std::vector<Word> words;
    std::vector<Line> lines;
    std::vector<int> order;                // groups, first to go first
    size_t cut {0};                        // how many have gone
    int next {0};                          // the tick the next one goes
    int rows {0};                          // of the hill
    int seaRows {2}, seaX {1};
    float sea {2}, feetX {0}, feetY {0};
    int said {-1}, saidAt {0};
    std::vector<std::vector<TScreenCell>> grid;
};

void THillView::load(const std::string& source) {
    words.clear(); lines.clear(); order.clear();
    std::istringstream in(source);
    std::string row, body;
    while (std::getline(in, row)) {
        if (row.empty() || row[0] != '@') { body += row + ' '; continue; }
        std::istringstream l(row.substr(1));
        Line line {0, ' ', ""};
        std::string who;
        l >> line.at >> who >> std::ws;
        std::getline(l, line.text);
        line.who = who == "scramble" ? 's' : who == "wob" ? 'o' : 'i';
        lines.push_back(line);
    }
    std::vector<int> open, depth;
    std::string word;
    auto flush = [&] {
        if (word.empty()) return;
        Word w;
        w.text = word;
        w.groups = open;
        w.width = cells(word);
        w.tight = word[0] == ',' || word[0] == '.' || word[0] == ':';
        words.push_back(w);
        word.clear();
    };
    for (char c : body) {
        if (c == '[') { flush(); open.push_back((int)depth.size()); depth.push_back((int)open.size()); }
        else if (c == ']') { flush(); if (!open.empty()) open.pop_back(); }
        else if (c == ' ' || c == '\t' || c == '\r') flush();
        else word += c;
    }
    flush();
    // The plain words, and how far each group is from them.
    float middle = 0; int plain = 0;
    for (size_t i = 0; i < words.size(); ++i) if (words[i].groups.empty()) { middle += i; ++plain; }
    if (plain) middle /= plain;
    std::vector<float> rank(depth.size(), 0.f);
    for (size_t g = 0; g < depth.size(); ++g) {
        float far = 0;
        for (size_t i = 0; i < words.size(); ++i) if (inGroup(words[i], (int)g)) far = std::max(far, std::fabs(i - middle));
        rank[g] = depth[g] * 1000.f + (depth[g] == 1 ? far : art::hash((int)g, 7) * 500.f);
        order.push_back((int)g);
    }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return rank[a] > rank[b]; });
    restart();
}

void THillView::restart() {
    frame = 0; cut = 0; next = 40; seaRows = 2; seaX = 1; sea = 2; said = -1;
    for (auto& w : words) { w.goneAt = -1; w.seaRow = -1; }
    settle(true);
}

// Ticks between one group and the next: slow to begin, quick in the middle, slow at the top.
int THillView::wait() const {
    int left = (int)order.size() - (int)cut;
    if (cut < 5) return 14;
    return left <= 3 ? 24 : left <= 14 ? 15 : 5;
}

// Where each word belongs now: rows filled from the summit down, each a little wider.
void THillView::settle(bool now) {
    std::vector<std::vector<Word*>> laid(1);
    int used = 0;
    for (auto& w : words) {
        if (w.goneAt >= 0) continue;
        int need = w.width + (used && !w.tight ? 1 : 0);
        if (used + need > rowWidth((int)laid.size() - 1) - 4 && used) { laid.emplace_back(); used = 0; need = w.width; }
        laid.back().push_back(&w);
        used += need;
    }
    rows = (int)laid.size();
    int base = size.y - (int)std::lround(sea);
    for (int r = 0; r < rows; ++r) {
        int total = 0;
        for (size_t i = 0; i < laid[r].size(); ++i) total += laid[r][i]->width + (i && !laid[r][i]->tight);
        int x = (size.x - total) / 2;
        for (size_t i = 0; i < laid[r].size(); ++i) {
            Word& w = *laid[r][i];
            x += i && !w.tight;
            w.x = x;
            w.y = base - rows + r;
            x += w.width;
        }
    }
    // The climbers' feet: a row of the hill that is as far up as the climb is done.
    float done = order.empty() ? 1.f : (float)cut / order.size();
    int up = (int)std::lround(done * rows);
    int row = std::max(0, rows - up);
    float fy = (float)(base - up), fx = (size.x - rowWidth(row)) / 2.f + (up == rows ? 1 : 0);
    feetY = now ? fy : feetY + (fy - feetY) * 0.35f;
    feetX = now ? fx : feetX + (fx - feetX) * 0.35f;
}

void THillView::step() {
    ++frame;
    if (cut < order.size() && frame >= next) {
        int n = 0;
        for (auto& w : words) {
            if (w.goneAt >= 0 || !inGroup(w, order[cut])) continue;
            w.goneAt = frame + n;
            if (seaX + w.width > size.x - 2) { ++seaRows; seaX = 1 + seaRows % 3; }
            w.seaRow = seaRows - 2;
            w.seaX = seaX;
            seaX += w.width + 1;
            ++n;
        }
        ++cut;
        next = frame + wait();
        ww::deskRecordMark("cut " + std::to_string(n) + " height " + std::to_string((int)std::lround(size.y - sea - feetY)) +
                           " left " + std::to_string(order.size() - cut));
    }
    for (int i = said + 1; i < (int)lines.size(); ++i)
        if (lines[i].at <= (int)cut && frame > 12 && (said < 0 || frame - saidAt > 28)) {
            said = i; saidAt = frame;
            ww::deskRecordMark(std::string("say ") + lines[i].who);
            break;
        }
    sea += (seaRows - sea) * 0.12f;
    settle(false);
    if (cut == order.size() && frame > next + 170) restart();
}

void THillView::put(int x, int y, const std::string& s, int fg, int bg) {
    if (y < 0 || y >= size.y) return;
    auto b = cellsOf(s.c_str());
    int w = (int)b.size();
    for (int i = 0; i < w; ++i) {
        if (x + i < 0 || x + i >= size.x) continue;
        TScreenCell c = b[i];
        TColor back = bg >= 0 ? TColor(ww::egaRGB(bg)) : grid[y][x + i].attribute.getBackground();
        c.attribute = TColorAttr(TColor(ww::egaRGB(fg)), back);
        grid[y][x + i] = c;
    }
}

// A drawing whose spaces show what is behind, except inside its first solidRows, which are black.
void THillView::picture(int x, int y, const char* const* drawing, int n, int split, int left, int right, int solidRows, int solidCols) {
    for (int r = 0; r < n; ++r) {
        auto b = cellsOf(drawing[r]);
        int w = (int)b.size();
        int first = -1, last = -1;
        for (int i = 0; i < w; ++i) if (b[i].character.getText() != TStringView(" ")) { if (first < 0) first = i; last = i; }
        for (int i = std::max(0, first); i <= last; ++i) {
            bool solid = r < solidRows && i < solidCols, blank = b[i].character.getText() == TStringView(" ");
            if (blank && !solid) continue;
            int cx = x + i, cy = y + r;
            if (cx < 0 || cx >= size.x || cy < 0 || cy >= size.y) continue;
            TScreenCell c = b[i];
            int fg = i < split ? left : right;
            TColor back = solid ? TColor(ww::egaRGB(0)) : grid[cy][cx].attribute.getBackground();
            c.attribute = TColorAttr(TColor(ww::egaRGB(solid ? fg : 0)), back);
            grid[cy][cx] = c;
        }
    }
}

void THillView::climbers(int y) {
    static const char* const stride[2][9] = {
        {"╭─╮ ╭─╮╭─╮ ╭─╮", "│◕└─┘◕││◕└─┘◕│", "│  ◡  ││  ◡  │", "└─────┘└─────┘",
         "   │      │", "   │      │", "  ╱│╲    ╱│╲", " ╱ │ ╲  ╱ │ ╲", "╱  │  ╲╱  │  ╲"},
        {"╭─╮ ╭─╮╭─╮ ╭─╮", "│◕└─┘◕││◕└─┘◕│", "│  ◡  ││  ◡  │", "└─────┘└─────┘",
         "   │      │", "   │      │", "   │╲     │╲", "  ╱│ ╲   ╱│ ╲", " ╱ │  ╲ ╱ │  ╲"}};
    bool walking = cut > 0 && cut < order.size();
    picture((int)std::lround(feetX), y - 9, stride[walking ? (frame / 3) % 2 : 0], 9, 7, 13, 14, 4);
}

void THillView::draw() {
    const int W = size.x, H = size.y;
    if (W <= 0 || H <= 0) return;
    TScreenCell sky(' ', TColorAttr(TColor(ww::egaRGB(0)), TColor(ww::egaRGB(11))));
    grid.assign(H, std::vector<TScreenCell>(W, sky));
    static const char* const clouds[3][3] = {{"   .-~~-.", " .(      )-.", "(___________)"},
                                             {"    _.~._", " .-(     )_", "(__________)"}, {"  .--.", ".(    )-.", ""}};
    for (int i = 0; i < 5; ++i) {
        int x = (int)(i * 31 + frame / (9 + i * 2)) % (W + 26) - 14, y = 1 + (i * 7) % std::max(1, H / 3);
        for (int r = 0; r < 3; ++r) put(x, y + r, clouds[i % 3][r], 15);
    }
    const int base = H - (int)std::lround(sea), summit = base - rows;
    // the ground, with grass along its edges
    for (int r = 0; r < rows; ++r) {
        int w = rowWidth(r), x = (W - w) / 2;
        put(x, summit + r, std::string(w, ' '), 15, 2);
        put(x, summit + r, r % 2 ? "\"'" : "'\"", 10);
        put(x + w - 2, summit + r, r % 2 ? "'\"" : "\"'", 10);
    }
    int lit = cut < order.size() && next - frame <= kLift ? order[cut] : -1;
    for (const auto& w : words) {
        if (w.goneAt >= 0) continue;
        bool on = lit >= 0 && inGroup(w, lit);
        put(w.x, w.y, w.text, on ? 0 : 15, on ? 14 : -1);
    }
    // the sea, with what was put down
    for (int y = base; y < H; ++y) {
        put(0, y, std::string(W, ' '), 9, 1);
        if (y == base) for (int x = 0; x < W; ++x) if (std::sin(x * 0.55f + frame * 0.11f) > -0.2f) put(x, y, "~", (x * 7 + frame / 5) % 5 ? 11 : 15);
    }
    for (const auto& w : words) {
        if (w.goneAt < 0 || frame - w.goneAt < kFlight) continue;
        int y = H - 1 - w.seaRow, sway = (int)std::lround(std::sin(frame * 0.06f + y * 0.7f) * 1.4f);
        put(w.seaX + sway, y, w.text, y - base < 3 ? 15 : (w.seaRow % 2 ? 11 : 3), 1);
    }
    static const char* const cat[] = {" /ᐠ｡ﻌ｡ᐟ\\", "(       )───", "  \\_____/"};
    const int catX = (W + kTop) / 2 - 13;
    picture(catX, summit - 3, cat, 3, 0, 15, 15, 3, 9);
    climbers((int)std::lround(feetY));
    for (const auto& w : words) {
        int t = frame - w.goneAt;
        if (w.goneAt < 0 || t >= kFlight) continue;
        float k = std::max(0.f, (float)t / kFlight), toY = (float)(H - 1 - w.seaRow);
        float x = art::mixf((float)w.x, (float)w.seaX, k), y = art::mixf((float)w.y, toY, k * k) - 9.f * std::sin(k * 3.14159f);
        put((int)std::lround(x), (int)std::lround(y), w.text, 0, 14);
    }
    if (said >= 0 && frame - saidAt < 40) {
        const Line& l = lines[said];
        std::string s = " " + l.text + " ";
        int w = cells(s), x = l.who == 's' ? catX + 6 - w / 2 : (int)std::lround(feetX) + (l.who == 'o' ? 10 : 3) - w / 2;
        int y = l.who == 's' ? summit - 5 : (int)std::lround(feetY) - 11;
        x = std::max(1, std::min(W - w - 1, x));
        put(x, std::max(0, y), s, l.who == 's' ? 15 : 0, l.who == 's' ? 0 : l.who == 'o' ? 14 : 13);
    }
    for (int y = 0; y < H; ++y) writeBuf(0, y, W, 1, grid[y].data());
}

std::string THillView::sentence() const {
    std::string s;
    for (const auto& w : words) if (w.goneAt < 0) s += (s.empty() || w.tight ? "" : " ") + w.text;
    return s;
}

std::string THillView::describeState() const {
    size_t left = 0;
    for (const auto& w : words) left += w.goneAt < 0;
    return "a hill of " + std::to_string(left) + " words, " + std::to_string(words.size() - left) + " put down in the sea; Wib&Wob " +
           (cut == order.size() ? "are at the top" : "are climbing") + running();
}

}  // namespace

TWindow* createHillWindow(const TRect& bounds) { return artWindow<THillView>(bounds, "the hill"); }

const char* setHillText(TWindow* window, const std::string& path) {
    std::ifstream in(path);
    if (!in) return "err cannot read path";
    std::ostringstream text;
    text << in.rdbuf();
    TView* v = window->first();
    for (TView* p = v; p; p = p->next == v ? nullptr : p->next)
        if (auto* hill = dynamic_cast<THillView*>(p)) hill->load(text.str());
    return nullptr;
}
