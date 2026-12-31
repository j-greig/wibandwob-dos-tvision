// The layout check: what a careful eye would say about the desk, as findings a model can act on.
// Commands layout_check and look_layout. docs/came-back-undo-layout.md.
//
// Every number comes from the windows' own rectangles, models and pictures. The moves it suggests are
// planned together on a copy of the desk, so making all of them does not cause a new overlap.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TWindow
#define Uses_TView
#define Uses_TFrame
#define Uses_TScroller
#define Uses_TScrollBar
#include "app_api.h"
#include "core/json_utils.h"
#include "desk_arrange.h"

#include "describe.h"
#include "desk_feature.h"
#include "desk_mosh.h"
#include "desk_sprites.h"
#include "desk_undo.h"
#include "frame_file_player_view.h"
#include "notitle_frame.h"
#include "windows/frame_animation_window.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

extern int api_pan_x();
extern int api_pan_y();
extern TView *TheTopView;

namespace {

using arrange::named;
using KV = std::map<std::string, std::string>;

const int kMinW = 16, kMinH = 6;   // Turbo Vision's smallest window

struct Win {
    TWindow* w;
    std::string id, title, type;
    TRect r;          // desk cells
    TRect plan;       // where the suggestions so far put it
    bool zoomed, focused, moved = false;
    std::string fix;  // the command that moves it there
};

struct Finding {
    std::string kind;
    std::vector<std::string> windows;
    std::string numbers;   // ,"cells":12
    std::string text, fix;
};

int area(TRect r) { return r.isEmpty() ? 0 : (r.b.x - r.a.x) * (r.b.y - r.a.y); }
TRect meet(TRect a, const TRect& b) { a.intersect(b); return a.isEmpty() ? TRect(0, 0, 0, 0) : a; }
std::string num(const char* k, long v) { return std::string(",\"") + k + "\":" + std::to_string(v); }
std::string count(long n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }

std::string cellText(const TScreenCell& c) {
    if (c.character.isWideCharTrail()) return "";
    TStringView t = c.character.getText();
    return t.size() == 0 || t[0] == '\0' ? " " : std::string(t.data(), t.size());
}

// The window's own picture holds covered cells too; r is in the window's cells.
std::vector<std::string> rowsOf(TWindow* w, TRect r) {
    std::vector<std::string> rows;
    if (!w->buffer) return rows;
    r = meet(r, w->getExtent());
    for (int y = r.a.y; y < r.b.y; ++y) {
        std::string l;
        for (int x = r.a.x; x < r.b.x; ++x) l += cellText(w->buffer[y * w->size.x + x]);
        rows.push_back(l);
    }
    return rows;
}

TRect inside(TWindow* w) {
    TRect r = w->getExtent();
    if (hasVisibleFrame(w)) r.grow(-1, -1);
    return r;
}

int marks(TWindow* w, const TRect& r) {
    int n = 0;
    for (auto& l : rowsOf(w, r)) for (char c : l) if (c != ' ' && (c & 0xC0) != 0x80) ++n;
    return n;
}

// Characters in r of the window's inside, its scroll bars left out.
int ink(TWindow* w, const TRect& r) {
    struct Sum { TWindow* w; TRect r; int n; } sum{w, meet(r, inside(w)), 0};
    sum.n = marks(w, sum.r);
    w->forEach([](TView* b, void* p) {
        auto& s = *static_cast<Sum*>(p);
        if (dynamic_cast<TScrollBar*>(b)) s.n -= marks(s.w, meet(b->getBounds(), s.r));
    }, &sum);
    return sum.n;
}

// The words that r covers in the window, whole, though only a letter of one may be under it.
std::vector<std::string> wordsUnder(TWindow* w, const TRect& r) {
    std::vector<std::string> out;
    const TRect in = inside(w), hid = meet(r, in);
    if (!w->buffer) return out;
    for (int y = hid.a.y; y < hid.b.y; ++y) {
        std::string word;
        bool letters = false, under = false;
        for (int x = in.a.x; x <= in.b.x; ++x) {
            const std::string c = x < in.b.x ? cellText(w->buffer[y * w->size.x + x]) : " ";
            if (x < in.b.x && c.empty()) continue;             // the right half of a wide one
            const unsigned char k = (unsigned char)c[0];
            // Letters of any script, not frames, blocks or drawings: those start at U+2000.
            const bool in_word = std::isalnum(k) || c == "'" || c == "-" || (k >= 0xC3 && k < 0xE2) || k == 0xE3 || (k >= 0xE4 && k < 0xEE);
            if (in_word) { word += c; letters = letters || std::isalpha(k) || k >= 0xC3; under = under || (x >= hid.a.x && x < hid.b.x); continue; }
            if (letters && under) out.push_back(word);
            word.clear();
            letters = under = false;
        }
    }
    return out;
}
std::string wordsJson(const std::vector<std::string>& words) {
    std::string s = ",\"hidden_words\":[";
    for (size_t i = 0; i < words.size() && i < 12; ++i) s += (i ? "," : "") + json_quote(words[i]);
    return s + "]";
}

std::string rtrim(std::string s) { while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
std::string ltrim(const std::string& s) { size_t p = s.find_first_not_of(' '); return p == std::string::npos ? "" : s.substr(p); }
bool startsWith(const std::string& s, const std::string& p) { return s.size() >= p.size() && s.compare(0, p.size(), p) == 0; }

// ---------------------------------------------------------------- free space on the planned desk

struct Desk {
    int w, h;
    std::vector<int> sum;   // cells taken above and to the left, (w+1) x (h+1)
    Desk(const std::vector<Win>& wins, const Win* except, const std::vector<TRect>& also = {}) {
        TPoint s = TProgram::deskTop->size;
        w = s.x; h = s.y;
        std::vector<char> taken(w * h, 0);
        auto fill = [&](const TRect& rr) {
            TRect r = meet(rr, TRect(0, 0, w, h));
            for (int y = r.a.y; y < r.b.y; ++y) for (int x = r.a.x; x < r.b.x; ++x) taken[y * w + x] = 1;
        };
        for (auto& v : wins) if (&v != except && !v.zoomed) fill(v.plan);
        for (auto& r : also) fill(r);
        sum.assign((w + 1) * (h + 1), 0);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                sum[(y + 1) * (w + 1) + x + 1] = taken[y * w + x] + sum[y * (w + 1) + x + 1] + sum[(y + 1) * (w + 1) + x] - sum[y * (w + 1) + x];
    }
    bool free(int x, int y, int cw, int ch) const {
        int s = w + 1;
        return x >= 0 && y >= 0 && x + cw <= w && y + ch <= h &&
               sum[(y + ch) * s + x + cw] - sum[y * s + x + cw] - sum[(y + ch) * s + x] + sum[y * s + x] == 0;
    }
    // The free place of that size nearest to where the thing stands (a row counts double: cells are tall).
    bool nearest(int cw, int ch, TPoint from, TPoint& at) const {
        long best = -1;
        for (int y = 0; y + ch <= h; ++y)
            for (int x = 0; x + cw <= w; ++x) {
                long d = std::abs(x - from.x) + 2L * std::abs(y - from.y);
                if ((best < 0 || d < best) && free(x, y, cw, ch)) { best = d; at.x = x; at.y = y; }
            }
        return best >= 0;
    }
    TRect largest() const {
        TRect best(0, 0, 0, 0);
        std::vector<int> up(w + 1, 0);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) up[x] = free(x, y, 1, 1) ? up[x] + 1 : 0;
            for (int x = 0; x < w; ++x) {
                int low = up[x];
                for (int e = x; e < w && up[e] > 0; ++e) {
                    low = std::min(low, up[e]);
                    if (e - x + 1 >= kMinW && low >= kMinH && (e - x + 1) * low > area(best)) best = TRect(x, y - low + 1, e + 1, y + 1);
                }
            }
        }
        return best;
    }
};

bool planMove(std::vector<Win>& wins, Win& v) {
    int w = v.r.b.x - v.r.a.x, h = v.r.b.y - v.r.a.y;
    Desk desk(wins, &v);
    TPoint at;
    if (desk.nearest(w, h, v.r.a, at)) {
        v.plan = TRect(at.x, at.y, at.x + w, at.y + h);
        v.fix = "move_window id=" + v.id + " x=" + std::to_string(at.x) + " y=" + std::to_string(at.y);
    } else {
        // No room at its size: a somewhat smaller place, if the desk has one.
        TRect room = desk.largest();
        int rw = std::min(w, room.b.x - room.a.x), rh = std::min(h, room.b.y - room.a.y);
        if (rw * 5 < w * 3 || rh * 5 < h * 3 || !(v.w->flags & wfGrow)) return false;
        v.plan = TRect(room.a.x, room.a.y, room.a.x + rw, room.a.y + rh);
        v.fix = "move_many moves=" + v.id + "," + std::to_string(room.a.x) + "," + std::to_string(room.a.y) + "," +
                std::to_string(rw) + "," + std::to_string(rh);
    }
    v.moved = true;
    return true;
}

// ---------------------------------------------------------------- text that is cut off

struct PeekScroller : TScroller {
    static TPoint TScroller::*limit_() { return &PeekScroller::limit; }
    static TScrollBar* TScroller::*h_() { return &PeekScroller::hScrollBar; }
    static TScrollBar* TScroller::*v_() { return &PeekScroller::vScrollBar; }
};

struct Cut { int right = 0, below = 0, lines = 0; };   // columns and rows past the edge; lines that lose their end

struct Views {
    TScroller* scroller = nullptr;
    FrameFilePlayerView* player = nullptr;
    TTextFileView* file = nullptr;
    bool vbar = false, hbar = false;
};

Views viewsOf(TWindow* w) {
    Views v;
    w->forEach([](TView* x, void* p) {
        auto& v = *static_cast<Views*>(p);
        if (auto* s = dynamic_cast<TScroller*>(x)) v.scroller = s;
        if (auto* s = dynamic_cast<FrameFilePlayerView*>(x)) v.player = s;
        if (auto* s = dynamic_cast<TTextFileView*>(x)) v.file = s;
        if (auto* b = dynamic_cast<TScrollBar*>(x)) if (b->maxVal > b->minVal) (b->size.x == 1 ? v.vbar : v.hbar) = true;
    }, &v);
    return v;
}

// From the view's own numbers where it has them. Otherwise a line of the model counts as cut only when the
// picture shows its beginning run into the edge with the rest nowhere below it (a wrapped line is not cut).
Cut cutOf(TWindow* w, const std::vector<std::string>& model) {
    Cut c;
    Views v = viewsOf(w);
    if (v.player) {
        c.right = std::max(0, (int)v.player->getContentWidth() - v.player->size.x);
        c.below = std::max(0, (int)v.player->getContentLines() - v.player->size.y);
        return c;
    }
    if (v.file) {   // it scrolls down but not across
        c.right = std::max(0, (int)v.file->getContentWidth() - v.file->size.x);
        return c;
    }
    if (v.scroller) {
        TPoint lim = v.scroller->*PeekScroller::limit_();
        if (!(v.scroller->*PeekScroller::h_())) c.right = std::max(0, lim.x - v.scroller->size.x);
        if (!(v.scroller->*PeekScroller::v_())) c.below = std::max(0, lim.y - v.scroller->size.y);
        return c;
    }
    if (model.empty()) return c;
    TRect r = inside(w);
    if (auto* view = dynamic_cast<TView*>(ww::describableOf(w))) if (view->owner == w) r = view->getBounds();
    auto rows = rowsOf(w, r);
    size_t lastShown = model.size();
    for (size_t y = 0; y < rows.size(); ++y) {
        if (rtrim(rows[y]).empty()) continue;
        for (size_t i = 0; i < model.size(); ++i) {
            if (rtrim(model[i]) == rtrim(rows[y])) { if (y + 1 == rows.size()) lastShown = i; break; }
            if (v.hbar || !startsWith(model[i], rows[y])) continue;
            std::string rest = model[i].substr(rows[y].size());
            std::string next = y + 1 < rows.size() ? ltrim(rtrim(rows[y + 1])) : "";
            if (rtrim(rest).empty() || (!next.empty() && startsWith(ltrim(rest), next))) break;
            if (y + 1 == rows.size() && v.vbar) break;   // the rest may be wrapped just below the edge
            ++c.lines;
            c.right = std::max(c.right, (int)strwidth(rest));
            if (y + 1 == rows.size()) lastShown = i;
            break;
        }
    }
    if (!v.vbar && lastShown < model.size())
        for (size_t i = lastShown + 1; i < model.size(); ++i) if (!rtrim(model[i]).empty()) c.below = (int)(i - lastShown);
    return c;
}

// ---------------------------------------------------------------- sprites

struct Sprite { std::string name, win; int x, y, w, h, air; bool moving; };

std::vector<Sprite> spritesNow() {
    std::vector<Sprite> out;
    std::string js = sprites::command("sprite_state", {});
    size_t p = js.find("\"sprites\":[");
    while (p != std::string::npos && (p = js.find("{\"name\":\"", p)) != std::string::npos) {
        size_t e = js.find('}', p);
        std::string o = js.substr(p, e - p);
        auto text = [&](const char* k) {
            size_t a = o.find(std::string("\"") + k + "\":\"");
            if (a == std::string::npos) return std::string();
            a += std::string(k).size() + 4;
            return o.substr(a, o.find('"', a) - a);
        };
        auto n = [&](const char* k) {
            size_t a = o.find(std::string("\"") + k + "\":");
            return a == std::string::npos ? 0 : std::atoi(o.c_str() + a + std::string(k).size() + 3);
        };
        out.push_back(Sprite{text("name"), text("win"), n("x"), n("y"), n("w"), n("h"), n("air"), o.find("\"moving\":true") != std::string::npos});
        p = e;
    }
    return out;
}

// ---------------------------------------------------------------- the check

struct Check {
    std::vector<Win> wins;   // front first
    std::vector<Finding> found;

    void run() {
        TDeskTop* d = TProgram::deskTop;
        TRect desk = d->getExtent();
        for (TWindow* w : arrange::windows()) {
            arrange::Place p = arrange::placeOf(w);
            wins.push_back(Win{w, p.id, p.title, p.type, w->getBounds(), w->getBounds(), p.zoomed, d->current == w});
        }
        bool panned = api_pan_x() || api_pan_y();

        for (auto& v : wins) {   // off the desk
            if (v.zoomed) continue;
            int all = area(v.r), out = all - area(meet(v.r, desk));
            if (!out) continue;
            TRect home = v.r;
            home.move(api_pan_x(), api_pan_y());
            std::string fix;
            if (panned)   // the desk is a view on a larger world: bring the camera, not the window
                fix = area(meet(home, desk)) == all ? "pan_home" : "pan_to x=" + std::to_string(home.a.x - 2) + " y=" + std::to_string(home.a.y - 1);
            else if (planMove(wins, v)) fix = v.fix;
            add("off_desk", {v.id}, num("cells_off", out) + num("pct_off", out * 100L / all),
                named(v.id, v.title) + (out == all ? " is wholly off the desk" : " is " + std::to_string(out * 100L / all) + "% off the desk") +
                (panned ? " (the camera is at " + std::to_string(api_pan_x()) + "," + std::to_string(api_pan_y()) + ")" : ""), fix);
        }

        for (size_t i = 0; i < wins.size(); ++i)
            if (wins[i].zoomed && i + 1 < wins.size())
                add("zoomed", {wins[i].id}, num("covers", (long)(wins.size() - i - 1)),
                    named(wins[i].id, wins[i].title) + " is zoomed and covers " + count((long)(wins.size() - i - 1), "window", "windows"), "");

        struct Pair { size_t top, low; int cells; };
        std::vector<Pair> pairs;
        for (size_t i = 0; i < wins.size(); ++i)
            for (size_t j = i + 1; j < wins.size(); ++j)
                if (!wins[i].zoomed && !wins[j].zoomed)
                    if (int c = area(meet(wins[i].r, wins[j].r))) pairs.push_back(Pair{i, j, c});
        std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.cells > b.cells; });
        for (auto& p : pairs) {
            Win &top = wins[p.top], &low = wins[p.low];
            std::string fix;
            if (area(meet(top.plan, low.plan)) == 0) fix = (low.moved ? low : top).fix;   // an earlier suggestion already parts them
            else {
                // The smaller one moves, and the person's window only when nothing else can.
                Win* first = area(top.r) < area(low.r) ? &top : &low;
                Win* second = first == &top ? &low : &top;
                if (first->focused) std::swap(first, second);
                if (!first->moved && planMove(wins, *first)) fix = first->fix;
                else if (!second->moved && planMove(wins, *second)) fix = second->fix;
                else fix = "tile";
            }
            TRect in = inside(low.w);
            in.move(low.r.a.x, low.r.a.y);
            TRect hid = meet(in, top.r);
            int hiddenPct = area(in) ? area(hid) * 100 / area(in) : 0;
            hid.move(-low.r.a.x, -low.r.a.y);
            int text = ink(low.w, hid);
            add("overlap", {top.id, low.id}, num("cells", p.cells) + ",\"on_top\":" + json_quote(top.id) + num("hidden_pct", hiddenPct) + num("hidden_text", text) + wordsJson(wordsUnder(low.w, hid)),
                named(top.id, top.title) + " lies over " + named(low.id, low.title) + ": " + count(p.cells, "cell", "cells") + ", " +
                std::to_string(hiddenPct) + "% of its inside, " + count(text, "character", "characters") + " hidden", fix);
        }

        checkSprites();
        for (auto& v : wins) checkContent(v, desk);
        if (deskmosh::on())
            add("mosh", {}, "", "the desk mosh is on: its shards cover the windows", "mosh_off");

        std::vector<TRect> taken;   // free space on the desk as it is, not as planned
        std::vector<Win> as = wins;
        for (auto& v : as) v.plan = v.r;
        for (int k = 0; k < 3; ++k) {
            TRect r = Desk(as, nullptr, taken).largest();
            if (r.isEmpty()) break;
            taken.push_back(r);
            int w = r.b.x - r.a.x, h = r.b.y - r.a.y;
            std::string at = " x=" + std::to_string(r.a.x) + " y=" + std::to_string(r.a.y) + " w=" + std::to_string(w) + " h=" + std::to_string(h);
            add("free", {}, num("x", r.a.x) + num("y", r.a.y) + num("w", w) + num("h", h),
                "free: " + std::to_string(w) + "x" + std::to_string(h) + " at " + std::to_string(r.a.x) + "," + std::to_string(r.a.y),
                "create_window type=text_editor" + at);
        }
    }

    // Cells of a figure bound to w that lie outside it and not on the bare desk: its frame or a window behind
    // hides them there. What stands in front of w hides the figure with it and is an overlap, not a cut.
    int lostOutside(TRect r, TWindow* w) {
        r.move(w->origin.x + 1, w->origin.y + 1);
        TRect in = w->getBounds();
        if (hasVisibleFrame(w)) in.grow(-1, -1);
        int n = 0;
        for (int y = r.a.y; y < r.b.y; ++y)
            for (int x = r.a.x; x < r.b.x; ++x) {
                if (in.contains(TPoint{x, y})) continue;
                bool behind = false;
                for (auto& v : wins) {
                    behind = behind || v.w == w;
                    if (v.r.contains(TPoint{x, y})) { n += behind; break; }
                }
            }
        return n;
    }

    void checkSprites() {
        std::vector<Sprite> all = spritesNow();
        for (auto& s : all) {
            if (s.moving || !s.w || !s.h || s.name == sprites::kScramble) continue;
            TRect r(s.x, s.y, s.x + s.w, s.y + s.h);
            if (!s.win.empty()) {   // bound: at home in its window; air=1 shows on the bare desk too, air=2 anywhere
                TWindow* w = arrange::find(s.win);
                if (!w) continue;
                TRect in = inside(w);
                in.move(-in.a.x, -in.a.y);
                int cut = s.air >= 2 ? 0 : s.air == 1 ? lostOutside(r, w) : area(r) - area(meet(r, in));
                if (cut)
                    add("sprite_cut", {s.win}, ",\"sprite\":" + json_quote(s.name) + num("cells", cut),
                        "sprite " + s.name + " loses " + count(cut, "cell", "cells") + " at the edge of " + named(s.win, arrange::titleOf(w)),
                        s.w <= in.b.x && s.h <= in.b.y ? "sprite name=" + s.name + " x=" + std::to_string(std::max(0, std::min(s.x, in.b.x - s.w))) +
                                                             " y=" + std::to_string(std::max(0, std::min(s.y, in.b.y - s.h))) : "");
                continue;
            }
            if (s.air < 0) continue;   // ground: windows stand in front of it
            r.move(-api_pan_x(), -api_pan_y());
            for (auto& v : wins) {   // the front window it touches
                TRect on = meet(r, v.r);
                if (!area(on)) continue;
                TRect local = on;
                local.move(-v.r.a.x, -v.r.a.y);
                int text = ink(v.w, local);
                TPoint at;
                std::string fix;
                if (Desk(wins, nullptr).nearest(s.w, s.h, r.a, at))
                    fix = "sprite name=" + s.name + " x=" + std::to_string(at.x + api_pan_x()) + " y=" + std::to_string(at.y + api_pan_y()) +
                          (s.air == 0 ? " air=1" : "");   // air=0 shows inside windows only
                add("sprite_on_window", {v.id}, ",\"sprite\":" + json_quote(s.name) + num("cells", area(on)) + num("hidden_text", text) + wordsJson(wordsUnder(v.w, local)),
                    "sprite " + s.name + " stands on " + named(v.id, v.title) + ": " + count(area(on), "cell", "cells") + ", " +
                    count(text, "character", "characters") + " under it", fix);
                break;
            }
        }
    }

    void checkContent(Win& v, const TRect& desk) {
        int w = v.r.b.x - v.r.a.x, h = v.r.b.y - v.r.a.y;
        auto resize = [&](int nw, int nh) {
            nw = std::min(nw, std::max(w, desk.b.x - v.r.a.x));
            nh = std::min(nh, std::max(h, desk.b.y - v.r.a.y));
            if (v.zoomed || !(v.w->flags & wfGrow) || (nw <= w && nh <= h)) return std::string();
            return "resize_window id=" + v.id + " width=" + std::to_string(nw) + " height=" + std::to_string(nh);
        };
        int title = strwidth(v.title), room = w - 10;   // TFrame::draw keeps ten cells for the corners and icons
        auto* primer = dynamic_cast<TFrameAnimationWindow*>(v.w);       // called by its file, which nobody chose to fit
        if (hasVisibleFrame(v.w) && title > room && title && !(primer && fileNameOf(primer->getFilePath()) == v.title))
            add("title_cut", {v.id}, num("title", title) + num("room", std::max(0, room)),
                "the title of " + named(v.id, v.title) + " needs " + std::to_string(title) + " cells and the frame has " + std::to_string(std::max(0, room)),
                resize(title + 10, h));

        std::string state, cls;
        std::vector<std::string> model;
        bool hasModel = false;
        ww::describeWindow(v.w, state, model, hasModel, cls);
        bool blank = true;
        for (auto& l : model) if (!rtrim(l).empty()) blank = false;
        Views views = viewsOf(v.w);
        if (blank && (hasModel || (v.w->buffer && !views.player && !views.file))) {
            if (ink(v.w, inside(v.w)) <= 0) {   // a clean sheet with its inks under it is not empty: it is waiting
                add("empty", {v.id}, "", named(v.id, v.title) + " (" + v.type + ") is empty",
                    resident::ownerName(v.w) == resident::currentWho().actor ? "close_window id=" + v.id : "");
                return;
            }
        }
        if (v.type == "terminal") return;   // its program draws to the size it is given
        Cut c = cutOf(v.w, model);
        if (!c.right && !c.below) return;
        std::string what;
        if (c.right) what = std::to_string(c.right) + " columns past the right edge" + (c.lines ? " (" + count(c.lines, "line", "lines") + ")" : "");
        if (c.below) what += (what.empty() ? "" : " and ") + count(c.below, "row", "rows") + " below the bottom";
        add("content_cut", {v.id}, num("cut_right", c.right) + num("cut_below", c.below),
            named(v.id, v.title) + " is cut off: " + what + ", with no scroll bar to reach it", resize(w + c.right, h + c.below));
    }

    void add(const std::string& kind, std::vector<std::string> ids, const std::string& numbers, const std::string& text, const std::string& fix) {
        found.push_back(Finding{kind, std::move(ids), numbers, text, fix});
    }
};

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    auto get = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    bool fix = get("fix") == "1", show = get("action") == "show";
    if (name == "look_layout" && (fix || show)) return "err look_layout only looks; use layout_check";
    if (fix && deskmosh::on()) return "err the desk mosh is on: mosh_off before fix=1";
    if (fix && TheTopView && TheTopView != TProgram::application) return "err a dialog or menu is open: close it before fix=1";

    Check c;
    c.run();
    std::string only = get("kind");
    int limit = get("limit").empty() ? 40 : std::max(1, std::atoi(get("limit").c_str()));

    std::vector<std::string> fixed;
    if (fix) {
        deskundo::capture();
        TProgram::deskTop->lock();
        for (auto& v : c.wins) if (v.moved) { arrange::put(v.w, v.plan); fixed.push_back(v.id); }
        TProgram::deskTop->unlock();
        resident::settle();   // logged as the caller's, so the step is too
        deskundo::capture();
    }

    std::map<std::string, int> counts;
    std::vector<std::string> lines;
    int problems = 0, shown = 0;
    std::ostringstream list;
    for (auto& f : c.found) {
        ++counts[f.kind];
        if (f.kind != "free") ++problems;
        if (!only.empty() && f.kind != only) continue;
        if (shown >= limit) continue;
        list << (shown++ ? "," : "") << "{\"kind\":" << json_quote(f.kind) << ",\"windows\":[";
        for (size_t i = 0; i < f.windows.size(); ++i) list << (i ? "," : "") << json_quote(f.windows[i]);
        list << "]" << f.numbers << ",\"text\":" << json_quote(f.text) << ",\"fix\":" << json_quote(f.fix) << "}";
        lines.push_back(f.text);
        if (!f.fix.empty() && f.kind != "free") lines.push_back("  try: " + f.fix);
    }
    if (show) {
        if (!problems) lines.insert(lines.begin(), "Nothing overlaps, nothing is cut off, nothing is empty.");
        return "{\"ok\":true,\"id\":" + json_quote(arrange::showText(app, "Layout check", lines)) + "}";
    }
    std::ostringstream os;
    os << "{\"clean\":" << (problems ? "false" : "true") << ",\"windows\":" << c.wins.size() << num("problems", problems)
       << ",\"desk\":{\"w\":" << TProgram::deskTop->size.x << ",\"h\":" << TProgram::deskTop->size.y << ",\"pan_x\":" << api_pan_x()
       << ",\"pan_y\":" << api_pan_y() << "},\"counts\":{";
    bool first = true;
    for (auto& k : counts) { os << (first ? "" : ",") << json_quote(k.first) << ":" << k.second; first = false; }
    os << "},\"findings\":[" << list.str() << "]" << num("shown", shown);
    if (fix) {
        os << ",\"fixed\":[";
        for (size_t i = 0; i < fixed.size(); ++i) os << (i ? "," : "") << json_quote(fixed[i]);
        os << "],\"undo\":" << json_quote(fixed.empty() ? "" : "desk_undo");
    }
    os << "}";
    return os.str();
}

}  // namespace

WW_DESK_FEATURE(layout_check) {
    f.commands = {
        {"layout_check", "What is wrong with the desk's layout: windows that overlap (cells, which is on top, how much is hidden), stand off the desk, have their title or content cut off, or are empty; sprites on windows; the largest free places. Each finding has the window ids and a command line that would mend it. kind= and limit= narrow it; fix=1 makes the window moves, one desk_undo step; action=show opens it as a window", false},
        {"look_layout", "layout_check as a look: reads only, logs no act", false},
    };
    f.exec = exec;
    f.menu = {{"La~y~out check", "layout_check action=show"}};
}
