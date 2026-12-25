// A sketch: drawn houses as windows, and the wall between two of them opens while they touch.
//
// open_window type=house path=STEM reads STEM-cat.txt, STEM-warm.txt and STEM-cold.txt: the rows of the
// drawing, then as many rows of colour letters. The house called "sea" holds water. While another house
// touches it, the water finds one level in both, and the cat goes through once there is less of it.
// When they part the wall closes, and each keeps the water it has.
#include "art_view.h"
#include "art_windows.h"
#include "cell_canvas.h"

#include <cstring>
#include <fstream>

namespace {

struct Drawing { std::vector<std::vector<std::string>> glyph; std::vector<std::string> ink; };

class THouseView;
std::vector<THouseView*> houses;

class THouseView : public TArtView {
public:
    explicit THouseView(const TRect& r) : TArtView(r, "house", 80) { houses.push_back(this); }
    ~THouseView() override { houses.erase(std::find(houses.begin(), houses.end(), this)); }

    bool load(const std::string& stem) {
        name = stem.substr(stem.rfind('/') + 1);
        for (const char* s : {"cat", "warm", "cold"}) {
            std::ifstream in(stem + "-" + s + ".txt");
            std::vector<std::string> rows;
            for (std::string line; std::getline(in, line);) rows.push_back(line);
            if (rows.empty() || rows.size() % 2) return false;
            Drawing d;
            for (size_t i = 0; i < rows.size() / 2; ++i) {
                std::vector<std::string> row;
                cells::glyphs(rows[i], [&](int, const std::string& ch) { row.push_back(ch); });
                d.glyph.push_back(row);
                d.ink.push_back(rows[rows.size() / 2 + i]);
            }
            drawings.push_back(d);
        }
        cat = name == "sea";
        level = cat ? kFull : kDry;
        return true;
    }

    void draw() override;
    std::string describeState() const override {
        return "the " + name + " house, " + (cat ? "the cat is in" : "the cat is out") + (open ? ", the wall is open" : "") + running();
    }

protected:
    void step() override {
        ++frame;
        THouseView* next = neighbour();
        const int side = next ? (next->owner->origin.x > owner->origin.x ? 1 : -1) : 0;
        if (side != open) {
            open = side;
            TRect r = owner->getExtent();       // over the frame on the open side
            r.grow(-1, -1);
            if (side > 0) ++r.b.x;
            if (side < 0) --r.a.x;
            locate(r);
            owner->redraw();
        }
        if (!next || name != "sea") return;     // the sea's house moves the water for both
        const float meet = (kFull + kDry) / 2.f;
        if (level < meet) { level += .09f; next->level -= .09f; }
        if (cat && level > meet - 5) { cat = false; next->cat = true; }
    }

private:
    static constexpr int kFull = 13, kDry = 38, kFloor = 38;

    THouseView* neighbour() const {
        const TRect a = owner->getBounds();
        for (THouseView* h : houses) {
            const TRect b = h->owner->getBounds();
            const bool level = std::abs(a.a.y - b.a.y) < 3;
            if (h != this && h->owner->owner == owner->owner && level && (std::abs(a.b.x - b.a.x) <= 1 || std::abs(b.b.x - a.a.x) <= 1)) return h;
        }
        return nullptr;
    }

    std::vector<Drawing> drawings;
    std::string name;
    float level {kDry};         // the row the water comes up to
    bool cat {false};
    int open {0};               // the side the wall is open on
};

void THouseView::draw() {
    const int W = size.x, H = size.y;
    if (W <= 0 || H <= 0) return;
    cells::Canvas c(W, H, 0);
    c.text(0, 0, "", 7);
    for (int y = 0; y < H; ++y) c.text(0, y, std::string(W, ' '), 7, 0, true);
    if (drawings.empty()) return;
    const bool sea = name == "sea";
    const Drawing& d = drawings[cat ? 0 : 1];
    const int wide = (int)d.ink[0].size(), left = (W - (open ? 1 : 0) - wide) / 2 + (open < 0 ? 1 : 0), top = (int)std::lround(level);
    auto wave = [&](int x, int y) {
        if (y == top) return std::sin(x * .5f + frame * .12f) > -.4f ? std::string("~") : std::string("^");
        const float v = std::sin(x * .35f + y * 1.9f + frame * .05f) + std::sin(x * .13f - y);
        return v > (y - top < 4 ? .2f : .75f) ? std::string("~") : std::string(" ");
    };
    auto blue = [&](int y) { return y == top ? 15 : y - top < 6 ? 11 : 3; };
    for (int y = 0; y < std::min(H, (int)d.glyph.size()); ++y)
        for (int x = 0; x < wide; ++x) {
            const std::string& ch = d.glyph[y][x];
            const bool wet = sea && y > 8 && y < kFloor && (ch == "~" || ch == "^" || ch == "-") && std::strchr("CcBbW", d.ink[y][x]);
            if (wet && y < top) continue;
            if (ch != " ") c.put(left + x, y, ch, (int)(std::strchr("kbgcrmnwKBGCRMYW", d.ink[y][x]) - "kbgcrmnwKBGCRMYW"), 0);
            else if (!sea && top < kDry && y >= top && y < kFloor + 3) { const std::string w = wave(x, y); if (w != " ") c.put(left + x, y, w, blue(y), 0); }
        }
    if (open) {                                 // the wall, with the hole in it
        const int wall = open > 0 ? W - 1 : 0, in = open > 0 ? -1 : 1;
        for (int y = 0; y < H; ++y) {
            const bool hole = y >= 9 && y < kFloor;
            if (!hole) c.put(wall, y, "│", 7, 0);
            for (int i = 0; hole && i < 9; ++i) if (top < kDry && y >= top) c.put(wall + in * i, y, wave(wall + in * i + frame / 2, y), blue(y), 0);
        }
        c.put(wall, 8, open > 0 ? "┘" : "└", 14, 0);
        c.put(wall, kFloor, open > 0 ? "┐" : "┌", 14, 0);
    }
    for (int y = 0; y < H; ++y) writeBuf(0, y, W, 1, &c.cells[(size_t)y * W]);
}

}  // namespace

TWindow* createHouseWindow(const TRect& bounds) { return artWindow<THouseView>(bounds, "a house"); }

const char* setHouse(TWindow* w, const std::string& stem) {
    return houses.back()->owner == w && houses.back()->load(stem) ? nullptr : "err cannot read the house";
}
