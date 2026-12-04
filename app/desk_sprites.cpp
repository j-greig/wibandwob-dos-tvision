// Desk sprites (desk_sprites.h, docs/desk-sprites.md).
//
// A sprite is rows of text at a position: either window cells (win= set: 0,0 is the top-left cell inside
// that window's frame, and the sprite follows the window) or world cells (the pan world). Every visible
// cell of every sprite is decided on its own:
//   - the frontmost window under the cell is found;
//   - a window: the cell shows if it lies inside the frame and the sprite is unbound or bound to it;
//   - no window (bare desk): the cell shows only for air>=1;
//   - an unbound sprite with air>=1 shows over everything, window frames included (a jump);
//   - air=2 shows the cell whatever is under it, for a bound sprite too.
// The cells that show are drawn by one-row views in the application group, in front of the desk.
// A cell takes the background colour of what is under it unless bg= is given.
#define Uses_TApplication
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TWindow
#define Uses_TDrawBuffer
#define Uses_TScreen
#define Uses_TEvent
#define Uses_TView
#define Uses_TGroup
#include <tvision/tv.h>

#include "desk_sprites.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <vector>

extern int api_pan_x();
extern int api_pan_y();

namespace sprites {

std::function<TWindow*(const std::string&)> findWindow;

namespace {

using Clock = std::chrono::steady_clock;
using Frame = std::vector<std::vector<std::string>>;   // rows of cells, one UTF-8 character each

class TRun : public TView {
public:
    std::vector<std::string> cells;
    std::vector<TColorAttr> attrs;
    explicit TRun(const TRect& r) : TView(r) {
        options = 0;
        eventMask = evMouseDown | evMouseUp;   // never the wheel: see resident_overlay.h
        growMode = 0;
    }
    void draw() override {
        TDrawBuffer b;
        for (size_t i = 0; i < cells.size() && (int)i < size.x; ++i) b.moveStr((ushort)i, cells[i].c_str(), attrs[i]);
        writeLine(0, 0, size.x, 1, b);
    }
    void handleEvent(TEvent& e) override {
        // A click on a sprite goes to the view underneath.
        static bool passing = false;
        if ((e.what & (evMouseDown | evMouseUp)) && !passing && (state & sfVisible)) {
            state &= ~sfVisible;
            passing = true;
            if (owner) owner->handleEvent(e);
            passing = false;
            state |= sfVisible;
            return;
        }
        TView::handleEvent(e);
    }
};

struct Sprite {
    std::string name, winId;
    TWindow* win = nullptr;
    double x = 0, y = 0;                 // resting position
    double fx = 0, fy = 0, tx = 0, ty = 0, arc = 0;
    bool moving = false;
    int ms = 0;
    Clock::time_point t0{}, born = Clock::now();
    std::vector<Frame> frames;
    int fps = 0;
    bool loop = false;                   // cycle frames when still too
    int fg = 7, bg = -1, air = 0;
    bool shown = true;
};

std::vector<Sprite> g_sprites;           // draw order: later sprites are in front
std::vector<TRun*> g_pool;
std::string g_sig;
long g_layouts = 0, g_ticks = 0;

std::vector<std::string> splitCells(const std::string& s) {
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        out.push_back(s.substr(i, n));
        i += n;
    }
    return out;
}

// Text in the primer-file form: optional first line FPS=n, frames separated by a line ----.
void parseText(Sprite& s, const std::string& text) {
    s.frames.clear();
    Frame cur;
    std::istringstream in(text);
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first && line.rfind("FPS=", 0) == 0) { s.fps = std::atoi(line.c_str() + 4); first = false; continue; }
        first = false;
        if (line == "----") { s.frames.push_back(cur); cur.clear(); continue; }
        cur.push_back(splitCells(line));
    }
    if (!cur.empty() || s.frames.empty()) s.frames.push_back(cur);
}

void position(const Sprite& s, Clock::time_point now, double& px, double& py, bool& done) {
    done = false;
    if (!s.moving) { px = s.x; py = s.y; return; }
    double u = s.ms > 0 ? std::chrono::duration<double, std::milli>(now - s.t0).count() / s.ms : 1.0;
    if (u >= 1.0) { u = 1.0; done = true; }
    px = s.fx + (s.tx - s.fx) * u;
    py = s.fy + (s.ty - s.fy) * u - s.arc * 4.0 * u * (1.0 - u);
}

const Frame& frameOf(const Sprite& s, Clock::time_point now) {
    if (s.frames.size() < 2 || s.fps <= 0 || !(s.moving || s.loop)) return s.frames[0];
    double secs = std::chrono::duration<double>(now - s.born).count();
    return s.frames[(size_t)(secs * s.fps) % s.frames.size()];
}

struct Cell { int x, y; const std::string* ch; int fg, bg; };

std::vector<TWindow*> windowsFrontToBack() {
    std::vector<TWindow*> wins;
    TDeskTop* desk = TProgram::deskTop;
    if (!desk || !desk->first()) return wins;
    TView* v = desk->first();
    do {
        if (auto* w = dynamic_cast<TWindow*>(v)) if (w->state & sfVisible) wins.push_back(w);
        v = v->next;
    } while (v != desk->first());
    return wins;
}

// The cells to show, in desk coordinates.
std::vector<Cell> wanted(Clock::time_point now) {
    std::vector<Cell> out;
    TDeskTop* desk = TProgram::deskTop;
    if (!desk) return out;
    auto wins = windowsFrontToBack();
    for (auto& s : g_sprites) {
        if (!s.shown || s.frames.empty()) continue;
        if (s.win && std::find(wins.begin(), wins.end(), s.win) == wins.end()) continue;   // closed or hidden
        double px, py; bool done;
        position(s, now, px, py, done);
        int bx = (int)std::lround(px), by = (int)std::lround(py);
        if (s.win) { bx += s.win->origin.x + 1; by += s.win->origin.y + 1; }
        else { bx -= api_pan_x(); by -= api_pan_y(); }
        const Frame& f = frameOf(s, now);
        for (size_t r = 0; r < f.size(); ++r)
            for (size_t c = 0; c < f[r].size(); ++c) {
                if (f[r][c] == " ") continue;
                TPoint p; p.x = bx + (int)c; p.y = by + (int)r;
                if (p.x < 0 || p.y < 0 || p.x >= desk->size.x || p.y >= desk->size.y) continue;
                bool show = s.air >= 2 || (!s.win && s.air >= 1);
                if (!show) {
                    TWindow* top = nullptr;
                    for (auto* w : wins) if (w->getBounds().contains(p)) { top = w; break; }
                    if (!top) show = s.air >= 1;
                    else {
                        TRect in = top->getBounds(); in.grow(-1, -1);
                        show = in.contains(p) && (!s.win || s.win == top);
                    }
                }
                if (show) out.push_back({p.x, p.y, &f[r][c], s.fg, s.bg});
            }
    }
    // A later sprite covers an earlier one on the same cell.
    std::stable_sort(out.begin(), out.end(), [](const Cell& a, const Cell& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    std::vector<Cell> uniq;
    for (auto& c : out) {
        if (!uniq.empty() && uniq.back().x == c.x && uniq.back().y == c.y) uniq.back() = c;
        else uniq.push_back(c);
    }
    return uniq;
}

void place(bool force) {
    TProgram* app = TProgram::application;
    TDeskTop* desk = TProgram::deskTop;
    if (!app || !desk) return;
    auto now = Clock::now();
    for (auto& s : g_sprites) {
        double px, py; bool done;
        position(s, now, px, py, done);
        if (done) { s.moving = false; s.x = s.tx; s.y = s.ty; }
    }
    auto cells = wanted(now);
    std::string sig;
    for (auto& c : cells) { sig += std::to_string(c.x) + "," + std::to_string(c.y) + "," + *c.ch + "," + std::to_string(c.fg) + "," + std::to_string(c.bg) + ";"; }
    if (!force && sig == g_sig) return;
    g_sig = sig;
    ++g_layouts;

    // Take every run down (hide redraws what was under it): the screen buffer then holds the cells
    // underneath, which give each sprite cell its background colour.
    for (auto* v : g_pool) if (v->state & sfVisible) v->hide();

    int ox = desk->origin.x, oy = desk->origin.y;
    size_t used = 0;
    for (size_t i = 0; i < cells.size();) {
        size_t j = i + 1;
        while (j < cells.size() && cells[j].y == cells[i].y && cells[j].x == cells[j - 1].x + 1) ++j;
        if (used == g_pool.size()) {
            auto* v = new TRun(TRect(0, 0, 1, 1));
            v->hide();
            app->insert(v);
            g_pool.push_back(v);
        }
        TRun* v = g_pool[used++];
        v->cells.clear(); v->attrs.clear();
        for (size_t k = i; k < j; ++k) {
            const Cell& c = cells[k];
            int sx = c.x + ox, sy = c.y + oy;
            TColorAttr a;
            if (c.bg >= 0) a = TColorAttr(TColorBIOS(c.fg & 15), TColorBIOS(c.bg & 15));
            else {
                a = TScreen::screenBuffer[sy * TScreen::screenWidth + sx].attribute;
                a.setForeground(TColorBIOS(c.fg & 15));
            }
            v->cells.push_back(*c.ch);
            v->attrs.push_back(a);
        }
        TRect r(cells[i].x + ox, cells[i].y + oy, cells[i].x + ox + (int)(j - i), cells[i].y + oy + 1);
        v->setBounds(r);
        i = j;
    }
    for (size_t k = 0; k < used; ++k) {
        TRun* v = g_pool[k];
        if (app->first() != v) v->makeFirst();
        v->show();
    }
}

Sprite* find(const std::string& name) {
    for (auto& s : g_sprites) if (s.name == name) return &s;
    return nullptr;
}

std::string stateJson() {
    auto now = Clock::now();
    std::ostringstream o;
    o << "{\"layouts\":" << g_layouts << ",\"ticks\":" << g_ticks << ",\"runs\":" << g_pool.size() << ",\"sprites\":[";
    bool first = true;
    for (auto& s : g_sprites) {
        double px, py; bool done;
        position(s, now, px, py, done);
        int w = 0, h = 0;
        if (!s.frames.empty()) { h = (int)s.frames[0].size(); for (auto& r : s.frames[0]) w = std::max(w, (int)r.size()); }
        o << (first ? "" : ",") << "{\"name\":\"" << s.name << "\",\"win\":\"" << s.winId << "\",\"x\":" << std::lround(px)
          << ",\"y\":" << std::lround(py) << ",\"w\":" << w << ",\"h\":" << h << ",\"frames\":" << s.frames.size()
          << ",\"moving\":" << ((s.moving && !done) ? "true" : "false") << ",\"air\":" << s.air << "}";
        first = false;
    }
    o << "]}";
    return o.str();
}

}  // namespace

void layout() { if (!g_sprites.empty() || !g_sig.empty()) place(false); }

void tick() { ++g_ticks; layout(); }

std::string command(const std::string& name, const std::map<std::string, std::string>& kv) {
    auto has = [&](const char* k) { return kv.find(k) != kv.end(); };
    auto str = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    auto num = [&](const char* k, double def) { auto it = kv.find(k); return it == kv.end() ? def : std::atof(it->second.c_str()); };
    if (name == "sprite_state") return stateJson();
    if (name == "sprite_clear") {
        if (has("name")) {
            std::string n = str("name");
            g_sprites.erase(std::remove_if(g_sprites.begin(), g_sprites.end(), [&](const Sprite& s) { return s.name == n; }), g_sprites.end());
        } else g_sprites.clear();
        place(true);
        return stateJson();
    }
    if (name != "sprite") return "err unknown sprite command";
    if (!has("name")) return "err missing name";
    Sprite* s = find(str("name"));
    if (!s) {
        if (!has("text")) return "err a new sprite needs text";
        g_sprites.emplace_back();
        s = &g_sprites.back();
        s->name = str("name");
    }
    auto now = Clock::now();
    // Where it is now is where a new move starts from.
    double px, py; bool done;
    position(*s, now, px, py, done);
    if (has("text")) parseText(*s, str("text"));
    if (has("fps")) s->fps = (int)num("fps", 0);
    if (has("loop")) s->loop = num("loop", 0) != 0;
    if (has("fg")) s->fg = (int)num("fg", 7);
    if (has("bg")) s->bg = (int)num("bg", -1);
    if (has("air")) s->air = (int)num("air", 0);
    if (has("show")) s->shown = num("show", 1) != 0;
    bool rebound = false;
    if (has("win")) {
        std::string id = str("win");
        TWindow* w = (id.empty() || !findWindow) ? nullptr : findWindow(id);
        if (!id.empty() && !w) return "err no window " + id;
        rebound = w != s->win;
        s->win = w; s->winId = id;
    }
    if (has("x") || has("y") || rebound) {
        s->moving = false;
        s->x = num("x", rebound ? 0 : px);
        s->y = num("y", rebound ? 0 : py);
        px = s->x; py = s->y;
    }
    if (has("to_x") || has("to_y")) {
        s->fx = px; s->fy = py;
        s->tx = num("to_x", px); s->ty = num("to_y", py);
        s->ms = (int)num("ms", 0); s->arc = num("arc", 0);
        s->t0 = now; s->moving = true;
    }
    if (has("front")) {   // front=1: draw over the other sprites
        Sprite copy = *s;
        std::string n = s->name;
        g_sprites.erase(std::remove_if(g_sprites.begin(), g_sprites.end(), [&](const Sprite& q) { return q.name == n; }), g_sprites.end());
        g_sprites.push_back(copy);
    }
    place(true);
    return stateJson();
}

}  // namespace sprites
