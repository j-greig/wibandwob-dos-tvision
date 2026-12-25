// A film of text in colour, in a window. The file is a text film (frames parted by lines of ----, an optional first line
// FPS=n) whose lines may carry colours as SGR codes: 30-37, 90-97, 40-47, 100-107, 38;2;r;g;b, 48;2;r;g;b, and 0 for none.
//
//   open_colour_film path= [title= x= y= w= h= first= last= loop=0|1]
//   film_play id= [first= last= loop=0|1 fps=]     another part of the same film, from its first frame
//
// A picture wider than the window is cut on both sides alike; a taller one loses its foot.
#define Uses_TDrawBuffer
#define Uses_TWindow
#define Uses_TProgram
#define Uses_TDeskTop
#include "art_view.h"

#include "command_params.h"
#include "desk_feature.h"
#include "row_view.h"

#include <fstream>
#include <memory>
#include <sstream>

namespace {

using KV = std::map<std::string, std::string>;
struct Cell { std::string glyph; TColorAttr colour; };
using Picture = std::vector<std::vector<Cell>>;
struct Film { std::vector<Picture> frames; int fps = 12, wide = 0; };

const size_t kMostBytes = 16u << 20, kMostFrames = 4000;
const uint32_t kInk = 0xaaaaaa, kPaper = 0x000000;
const uint32_t kColours[16] = {0x000000, 0xaa0000, 0x00aa00, 0xaa5500, 0x0000aa, 0xaa00aa, 0x00aaaa, 0xaaaaaa,
                               0x555555, 0xff5555, 0x55ff55, 0xffff55, 0x5555ff, 0xff55ff, 0x55ffff, 0xffffff};

// The numbers of one SGR code, applied to the two colours.
void dye(const std::string& code, uint32_t& fg, uint32_t& bg) {
    std::vector<int> n;
    std::istringstream in(code);
    for (std::string part; std::getline(in, part, ';');) n.push_back(std::atoi(part.c_str()));
    if (n.empty()) n.push_back(0);
    for (size_t i = 0; i < n.size(); ++i) {
        const int v = n[i];
        if (v == 0) { fg = kInk; bg = kPaper; }
        else if (v >= 30 && v <= 37) fg = kColours[v - 30];
        else if (v >= 90 && v <= 97) fg = kColours[v - 90 + 8];
        else if (v >= 40 && v <= 47) bg = kColours[v - 40];
        else if (v >= 100 && v <= 107) bg = kColours[v - 100 + 8];
        else if (v == 39) fg = kInk;
        else if (v == 49) bg = kPaper;
        else if ((v == 38 || v == 48) && i + 4 < n.size() && n[i + 1] == 2) {
            (v == 38 ? fg : bg) = (uint32_t)(n[i + 2] & 255) << 16 | (uint32_t)(n[i + 3] & 255) << 8 | (uint32_t)(n[i + 4] & 255);
            i += 4;
        }
    }
}

std::shared_ptr<const Film> read(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return nullptr;
    auto film = std::make_shared<Film>();
    Picture picture;
    std::string line;
    size_t bytes = 0;
    uint32_t fg = kInk, bg = kPaper;
    bool first = true;
    auto cut = [&] {
        if (!picture.empty() && film->frames.size() < kMostFrames) film->frames.push_back(std::move(picture));
        picture.clear();
        fg = kInk; bg = kPaper;
    };
    while (std::getline(in, line) && (bytes += line.size() + 1) <= kMostBytes) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first && line.rfind("FPS=", 0) == 0) { film->fps = std::max(1, std::min(60, std::atoi(line.c_str() + 4))); first = false; continue; }
        first = false;
        if (line == "----") { cut(); continue; }
        std::vector<Cell> row;
        for (size_t p = 0; p < line.size();) {
            const size_t esc = line.find('\x1b', p), end = esc == std::string::npos ? line.size() : esc;
            for (auto& c : ww::cellsOf(line.substr(p, end - p)))
                if ((unsigned char)c[0] >= 0x20) row.push_back({strwidth(c.c_str()) == 1 && c != "\xc2\xa0" ? c : " ", art::ink(fg, bg)});
            if (esc == std::string::npos) break;
            p = esc + 1;                                       // only colours are read; any other escape is dropped with its numbers
            if (p < line.size() && line[p] == '[') {
                const size_t from = ++p;
                while (p < line.size() && !std::isalpha((unsigned char)line[p])) ++p;
                if (p < line.size() && line[p] == 'm') dye(line.substr(from, p - from), fg, bg);
                ++p;
            }
        }
        film->wide = std::max(film->wide, (int)row.size());
        picture.push_back(std::move(row));
    }
    cut();
    return film->frames.empty() ? nullptr : film;
}

class TColourFilmView : public TArtView {
public:
    TColourFilmView(const TRect& r, std::shared_ptr<const Film> f) : TArtView(r, "colour_film", 1000 / f->fps), film(std::move(f)) { play(0, -1, true, 0); }
    void play(int a, int b, bool again, int fps) {
        const int most = (int)film->frames.size() - 1;
        from = std::max(0, std::min(most, a));
        to = b < 0 ? most : std::max(from, std::min(most, b));
        loop = again;
        frame = 0;
        if (fps > 0) setPeriod(1000 / std::min(60, fps));
    }
    int at() const { return from + (loop ? frame % (to - from + 1) : std::min(frame, to - from)); }
    std::string describeState() const override {
        return "film in colour, frame " + std::to_string(at() + 1) + " of " + std::to_string(film->frames.size()) + (loop ? "" : at() == to ? ", at rest" : ", playing once") + running();
    }
    void draw() override {
        const Picture& p = film->frames[at()];
        const int cut = (film->wide - size.x) / 2;             // negative: a margin
        for (int y = 0; y < size.y; ++y) {
            TDrawBuffer b;
            b.moveChar(0, ' ', art::ink(kInk, kPaper), size.x);
            if (y < (int)p.size())
                for (int x = 0; x < size.x; ++x) {
                    const int c = x + cut;
                    if (c >= 0 && c < (int)p[y].size()) b.moveStr(x, p[y][c].glyph, p[y][c].colour);
                }
            writeLine(0, y, size.x, 1, b);
        }
    }
protected:
    void step() override { if (loop || at() < to) ++frame; }
    void restart() override {}                                 // coming back into view does not begin it again
private:
    std::shared_ptr<const Film> film;
    int from = 0, to = 0;
    bool loop = true;
};

class TColourFilmWindow : public TTileWindow {
public:
    TColourFilmWindow(const TRect& r, const char* title, std::shared_ptr<const Film> f) : TWindowInit(&TWindow::initFrame), TTileWindow(r, title) {
        insert(view = new TColourFilmView(inside(), std::move(f)));
    }
    TColourFilmView* view;
};

bool matches(TWindow* w) { return dynamic_cast<TColourFilmWindow*>(w) != nullptr; }

const char* spawn(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    const std::string path = p.str("path");
    auto film = path.empty() ? nullptr : read(path);
    if (!film) return "err path is a text film that can be read";
    const TPoint desk = TProgram::deskTop->size;
    TRect r;
    if (!p.bounds(r)) {
        const int w = std::min(desk.x, film->wide + 2), h = std::min(desk.y, (int)film->frames[0].size() + 2);
        r = TRect((desk.x - w) / 2, (desk.y - h) / 2, (desk.x + w) / 2, (desk.y + h) / 2);
    }
    const std::string name = path.substr(path.find_last_of('/') + 1);
    auto* w = new TColourFilmWindow(r, p.str("title", name.c_str()).c_str(), film);
    w->view->play(p.num("first"), p.num("last", -1), p.on("loop", true), 0);
    ww::deskInsert(app, w);
    return nullptr;
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    if (name != "open_colour_film" && name != "film_play") return "";
    *handled = true;
    if (name == "open_colour_film") { const char* err = spawn(app, kv); return err ? err : "ok"; }
    const Params p(kv);
    auto* w = dynamic_cast<TColourFilmWindow*>(ww::deskFind(app, p.str("id")));
    if (!w) return "err no film in colour with the id " + p.str("id");
    w->view->play(p.num("first"), p.num("last", -1), p.on("loop", true), p.num("fps"));
    w->view->drawView();
    return "ok";
}

}  // namespace

WW_DESK_FEATURE(colour_film) {
    f.commands = {
        {"open_colour_film", "Open a text film in colour: path= [title= x= y= w= h= first= last= loop=0|1]. Frames are parted by lines of ----, colours are SGR codes", false},
        {"film_play", "Play a part of a film in colour: id= [first= last= loop=0|1 fps=]; loop=0 rests on the last frame", false},
    };
    f.exec = exec;
    f.windowTypes = {{"colour_film", spawn, matches, nullptr, 82, 27}};
}
