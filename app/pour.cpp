// Text poured through several windows (docs/pour.md). What has no room in the first goes on into the second, and so on;
// what has no room anywhere waits behind the last one's +N, and a click there opens a window for it.
//
// One Stream is one text and the windows that it runs through, in order. flow() lays the whole of it out again whenever a
// window changes size, opens or closes, or the text changes, and sends every word that changed windows across the desk.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TDrawBuffer
#define Uses_TEvent
#define Uses_TKeys
#define Uses_TText
#include "art_view.h"
#include "command_params.h"
#include "core/json_utils.h"
#include "describe.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "desk_sprites.h"
#include "ega_theme.h"
#include "figlet_utils.h"
#include "paste_keys.h"

#include <list>
#include <sstream>

namespace {

using KV = std::map<std::string, std::string>;
using ww::Clock;

const size_t kMost = 20000;       // characters in one text
const int kFlyMs = 340;           // a word's way from one window to the next
const int kApartMs = 14;          // between one word and the word after it

class TPourWindow;
class TPourView;

struct Pos { int win = -1, x = 0, y = 0; };             // win: place in Stream::to; -1 has no room
struct Word { int from, to; Pos at; };
struct Flight { int word; TPourWindow* out; TPoint start; Clock::time_point leaves; };   // word: Word::from; start: desk cells

struct Stream {
    std::string name;
    std::vector<std::string> text;                      // one character each
    std::vector<TPourWindow*> to;
    std::vector<Pos> pos;                               // of each character, and of the end
    std::vector<Word> words;
    std::vector<Flight> flights;
    int caret = 0;
    int wide = 1, high = 1;                             // the cells that one letter takes: 1 x 1, or 3 x 5 for big ones

    void add(TPourWindow* w);
    void drop(TPourWindow* w);
    void flow(bool fly = true, bool inside = false);    // inside: words that stay in their window glide to their new place too
    void edit(int from, int gone, const std::vector<std::string>& put);
    int over() const { int n = 0; for (const auto& w : words) n += w.at.win < 0; return n; }
    const Flight* flying(int word) const { for (const auto& f : flights) if (f.word == word) return &f; return nullptr; }
    void draw() const;
};
std::list<Stream> g_streams;

std::vector<std::string> characters(const std::string& s) {
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size() && out.size() < kMost;) {
        size_t n = 1;
        while (i + n < s.size() && ((unsigned char)s[i + n] & 0xC0) == 0x80) ++n;
        std::string c = s.substr(i, n);
        i += n;
        if (c == "\t") c = " ";
        if (c == "\n" || ((unsigned char)c[0] >= 32 && strwidth(c.c_str()) == 1)) out.push_back(c);   // a wide or joining character has no cell of its own
    }
    return out;
}
// Each cell of one letter, as it is or big: put(x, y, what).
template <class Put> void letterCells(const Stream& s, const std::string& ch, const Put& put) {
    if (s.high == 1) return put(0, 0, ch);
    static std::map<std::string, std::vector<std::vector<std::string>>> known;
    auto it = known.find(ch);
    if (it == known.end()) {
        it = known.emplace(ch, std::vector<std::vector<std::string>>()).first;
        if (ch.size() == 1) for (const auto& l : figlet::renderLines(ch, "letters")) it->second.push_back(characters(l));
        else it->second = {{}, {}, {" ", ch}};           // no big one is drawn of it
    }
    for (int y = 0; y < (int)it->second.size() && y < s.high; ++y)
        for (int x = 0; x < (int)it->second[y].size() && x < s.wide; ++x) if (it->second[y][x] != " ") put(x, y, it->second[y][x]);
}
std::string joined(const std::vector<std::string>& v, int a, int b) { std::string s; for (int i = a; i < b; ++i) s += v[i]; return s; }

// ---------------------------------------------------------------- the window

class TPourView : public TView {
public:
    TPourView(const TRect& r, TPourWindow* w) : TView(r), win(w) { growMode = gfGrowHiX | gfGrowHiY; options |= ofSelectable; eventMask |= evMouse | evKeyboard; }
    void draw() override;
    void handleEvent(TEvent& ev) override;
    TPourWindow* win;
};

// On the bottom frame: an arrow when the text goes on, the number of words that have no room when it does not.
class TPourTail : public TView {
public:
    TPourTail(const TRect& r, TPourWindow* w) : TView(r), win(w) { growMode = gfGrowLoX | gfGrowHiX | gfGrowLoY | gfGrowHiY; eventMask |= evMouseDown; }
    void draw() override;
    void handleEvent(TEvent& ev) override;
    std::string says() const;
    TPourWindow* win;
};

class TPourWindow : public TTileWindow, public ww::Describable, public ww::AnyColour {
public:
    TPourWindow(const TRect& r, const std::string& title, Stream* s, double n)
        : TWindowInit(&TWindow::initFrame), TTileWindow(r, title.c_str()), stream(s), n(n) {
        insert(view = new TPourView(inside(), this));
        insert(tail = new TPourTail(TRect(size.x - 9, size.y - 1, size.x - 2, size.y), this));
        view->select();
    }
    void shutDown() override {
        view = nullptr; tail = nullptr;
        if (stream) { stream->drop(this); stream = nullptr; }        // drop asks where the words stood
        TTileWindow::shutDown();
    }
    void sizeLimits(TPoint& min, TPoint& max) override { TTileWindow::sizeLimits(min, max); min = {12, 3}; }
    void changeBounds(const TRect& r) override {
        const bool same = r.b - r.a == size;
        TTileWindow::changeBounds(r);
        if (!same && stream) stream->flow();
    }
    int at() const { return int(std::find(stream->to.begin(), stream->to.end(), this) - stream->to.begin()); }
    bool last() const { return stream->to.back() == this; }
    int cols() const { return (size.x - 4) / stream->wide; }        // in letters; one empty cell each side
    int rows() const { return (size.y - 2) / stream->high; }
    TPoint cell(int x, int y) const { return {origin.x + 2 + x * stream->wide, origin.y + 1 + y * stream->high}; }   // on the desk
    TPoint behind(int len) const { return {origin.x + std::max(1, size.x - 2 - len * stream->wide), origin.y + size.y - 1}; }   // where a word of that length goes under the +N
    std::vector<std::string> lines() const {
        std::vector<std::string> out;
        const int k = at();
        for (size_t i = 0; i < stream->text.size(); ++i) {
            const Pos& p = stream->pos[i];
            if (p.win != k || stream->text[i] == "\n" || p.x >= cols()) continue;
            while ((int)out.size() <= p.y) out.emplace_back();
            out[p.y] += stream->text[i];
        }
        for (auto& l : out) while (!l.empty() && l.back() == ' ') l.pop_back();
        return out;
    }
    int count() const { int c = 0; const int k = at(); for (const auto& w : stream->words) c += w.at.win == k; return c; }
    std::string describeState() const override {
        std::string s = "window " + std::to_string(at() + 1) + " of " + std::to_string(stream->to.size()) + " that one text runs through; " + std::to_string(count()) + " words in it";
        if (last() && stream->over()) s += ", " + std::to_string(stream->over()) + " more have no room";
        return s;
    }
    bool describeText(std::vector<std::string>& out) const override { out = lines(); return true; }
    WW_COLOUR_PALETTE_OVERRIDE

    Stream* stream;
    double n;                                           // its place in the order
    TPourView* view;
    TPourTail* tail;
};

// ---------------------------------------------------------------- the text

void Stream::add(TPourWindow* w) {
    to.insert(std::upper_bound(to.begin(), to.end(), w, [](auto* a, auto* b) { return a->n < b->n; }), w);
    for (auto& word : words) if (word.at.win >= w->at()) ++word.at.win;
}

void Stream::drop(TPourWindow* w) {
    const int k = int(std::find(to.begin(), to.end(), w) - to.begin());
    std::vector<Flight> leaving;
    for (auto& word : words) {
        if (word.at.win == k) leaving.push_back({word.from, nullptr, w->cell(word.at.x, word.at.y), {}}), word.at.win = -2;
        else if (word.at.win > k) --word.at.win;
    }
    for (auto& f : flights) if (f.out == w) f.out = nullptr;
    to.erase(to.begin() + k);
    if (to.empty()) { g_streams.remove_if([&](const Stream& s) { return &s == this; }); return; }
    for (const auto& l : leaving) if (!flying(l.word)) flights.push_back(l);
    flow();
}

void Stream::edit(int from, int gone, const std::vector<std::string>& put) {
    const int by = (int)put.size() - gone;
    if ((int)text.size() + by > (int)kMost) return;
    text.erase(text.begin() + from, text.begin() + from + gone);
    text.insert(text.begin() + from, put.begin(), put.end());
    // The words after it are the same words, further on; the word that changed is where it was.
    for (auto& w : words) if (w.from >= from + gone) w.from += by;
    for (auto& f : flights) if (f.word >= from + gone) f.word += by;
    if (caret >= from + gone) caret += by; else if (caret > from) caret = from;
    flow(true, high > 1);
}

void Stream::flow(bool fly, bool inside) {
    const std::vector<Word> before = std::move(words);
    const int n = (int)text.size();
    words.clear();
    pos.assign(n + 1, Pos());
    int k = -1, x = 0, y = 0;
    auto next = [&] {                                   // on to the next window that has any room
        for (x = y = 0, ++k; k < (int)to.size() && (to[k]->cols() < 1 || to[k]->rows() < 1); ++k) {}
        if (k >= (int)to.size()) k = -1;
        return k >= 0;
    };
    auto down = [&] { x = 0; return ++y < to[k]->rows() || next(); };
    bool room = next();
    for (int i = 0; i < n;) {
        if (!room) {                                    // the rest waits
            if (text[i] == " " || text[i] == "\n") { ++i; continue; }
            int j = i;
            while (j < n && text[j] != " " && text[j] != "\n") ++j;
            words.push_back({i, j, Pos()});
            i = j;
        } else if (text[i] == "\n") {
            pos[i++] = {k, x, y};
            if (x || y || pos[i - 1].win == 0) room = down();     // no empty line at the top of a window
        } else if (text[i] == " ") {
            pos[i++] = {k, x, y};
            if (x && x < to[k]->cols()) ++x;
        } else {
            int j = i;
            while (j < n && text[j] != " " && text[j] != "\n") ++j;
            if (x && x + j - i > to[k]->cols()) { room = down(); if (!room) continue; }
            j = std::min(j, i + to[k]->cols());         // a word wider than the window is cut
            words.push_back({i, j, {k, x, y}});
            for (; i < j; ++i) pos[i] = {k, x++, y};
        }
    }
    if (room) pos[n] = {k, x, y};

    const auto now = Clock::now();
    std::map<int, const Word*> was;
    for (const auto& w : before) was[w.from] = &w;
    int sent = 0;
    for (const auto& w : words) {
        auto it = was.find(w.from);
        if (it == was.end() || flying(w.from)) continue;
        const Pos& p = it->second->at;
        const bool stays = p.win == w.at.win && !(inside && p.win >= 0 && (p.x != w.at.x || p.y != w.at.y));
        if (!fly || stays || p.win == -2) continue;
        TPourWindow* from = to[p.win >= 0 && p.win < (int)to.size() ? p.win : (int)to.size() - 1];
        const TPoint start = p.win >= 0 ? from->cell(p.x, p.y) : from->behind(w.to - w.from);
        flights.push_back({w.from, from, start, now + std::chrono::milliseconds(kApartMs * sent++)});
    }
    for (auto& f : flights) if (f.leaves == Clock::time_point()) f.leaves = now + std::chrono::milliseconds(kApartMs * sent++);
    flights.erase(std::remove_if(flights.begin(), flights.end(), [&](const Flight& f) {
        return std::none_of(words.begin(), words.end(), [&](const Word& w) { return w.from == f.word; }); }), flights.end());
    draw();
}

void Stream::draw() const {
    for (auto* w : to) if (w->view && w->tail) { w->view->drawView(); w->tail->drawView(); }
}

Stream* streamNamed(const std::string& name) {
    for (auto& s : g_streams) if (s.name == name) return &s;
    return nullptr;
}
TPourWindow* asPour(TWindow* w) { return dynamic_cast<TPourWindow*>(w); }

TPourWindow* openInto(TWwdosApp& app, Stream* s, const TRect& r, const Params& p, double n) {
    auto* w = new TPourWindow(r, p.has("title") ? p.str("title") : "page " + std::to_string(s->to.size() + 1), s, n);      // title= with nothing: none
    s->add(w);
    ww::deskInsert(app, w);
    if (ww::windowColour(w).bg < 0 && s->to.size() > 1) {            // the same paper as its neighbours
        const auto c = ww::windowColour(s->to[0] == w ? s->to[1] : s->to[0]);
        if (c.bg >= 0 || c.ink >= 0) ww::setWindowColour(w, c);
    }
    s->flow();
    return w;
}

// Beside the last window where there is room for it, else under it, else over it a little.
TRect beside(const TPourWindow* w) {
    const TRect d = TProgram::deskTop->getExtent();
    TRect r = w->getBounds();
    const TPoint z = w->size;
    if (r.b.x + 1 + z.x <= d.b.x) r.move(z.x + 1, 0);
    else if (r.b.y + 1 + z.y <= d.b.y) r.move(0, z.y + 1);
    else r.move(r.a.x + 3 + z.x <= d.b.x ? 3 : -3, r.a.y + 2 + z.y <= d.b.y ? 2 : -2);
    return r;
}
TPourWindow* openMore(TWwdosApp& app, Stream* s, const KV& kv) {
    TRect r = beside(s->to.back());
    const Params p(kv);
    const int w = std::max(12, p.num("w", r.b.x - r.a.x)), h = std::max(3, p.num("h", r.b.y - r.a.y));
    r.a = {p.num("x", r.a.x), p.num("y", r.a.y)};
    r.b = {r.a.x + w, r.a.y + h};
    return openInto(app, s, r, p, s->to.back()->n + 1);
}

TWwdosApp* g_app = nullptr;

// ---------------------------------------------------------------- drawing and hands

void TPourView::draw() {
    TColorAttr ink(TColorBIOS(7), TColorBIOS(0));
    ww::contentAttr(this, 15, ink);
    const TColorAttr mark(ink.getBackground(), ink.getForeground());
    std::vector<TScreenCell> cells((size_t)std::max(0, size.x) * std::max(0, size.y));
    if (cells.empty()) return;
    for (auto& c : cells) { c = TScreenCell(' ', ink); }
    auto put = [&](int x, int y, const std::string& ch, TColorAttr a) {
        if (x < 0 || y < 0 || x >= size.x || y >= size.y) return;
        TScreenCell& c = cells[(size_t)y * size.x + x];
        TText::drawStr(TSpan<TScreenCell>(&c, 1), 0, ch.c_str(), 0, a);
        c.attribute = a;
    };
    if (win->stream) {
        const Stream& s = *win->stream;
        const int k = win->at();
        for (const auto& w : s.words)
            if (w.at.win == k && !s.flying(w.from)) for (int i = w.from; i < w.to; ++i)
                letterCells(s, s.text[i], [&](int x, int y, const std::string& ch) { put(1 + s.pos[i].x * s.wide + x, s.pos[i].y * s.high + y, ch, ink); });
        const Pos& c = s.pos[s.caret];
        if ((state & sfFocused) && c.win == k) {
            const bool on = s.caret < (int)s.text.size() && s.text[s.caret] != "\n" && s.text[s.caret] != " ";
            const int cx = 1 + c.x * s.wide, cy = c.y * s.high;
            for (int y = 0; y < s.high; ++y) for (int x = 0; x < s.wide; ++x) put(cx + x, cy + y, " ", mark);
            if (on) letterCells(s, s.text[s.caret], [&](int x, int y, const std::string& ch) { put(cx + x, cy + y, ch, mark); });
        }
    }
    writeBuf(0, 0, size.x, size.y, cells.data());
}

std::string TPourTail::says() const {
    if (!win->stream) return "";
    const int more = win->stream->over();
    if (win->last()) return more ? "+" + std::to_string(more) : "";
    const Stream& s = *win->stream;
    const int k = win->at();
    return std::any_of(s.words.begin(), s.words.end(), [&](const Word& w) { return w.at.win > k || w.at.win < 0; }) ? "\xE2\x96\xBA" : "";
}

void TPourTail::draw() {
    TColorAttr frame = win->frame->mapColor((win->state & sfActive) ? 3 : 1), lit(frame.getBackground(), frame.getForeground());
    const std::string s = says();
    TDrawBuffer b;
    const bool active = win->state & sfActive;
    b.moveStr(0, active ? "\xE2\x95\x90\xE2\x95\x90\xE2\x95\x90\xE2\x95\x90\xE2\x95\x90\xE2\x95\x90\xE2\x95\x90" : "\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80", frame);
    if (!s.empty()) {
        const int n = strwidth(s.c_str()) + 2;
        b.moveStr(ushort(std::max(0, size.x - n)), (" " + s + " ").c_str(), lit);
    }
    writeLine(0, 0, size.x, 1, b);
}

void TPourTail::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);
    if (ev.what != evMouseDown || !win->stream) return;
    const std::string s = says();
    const int n = strwidth(s.c_str()) + 2;
    if (s.empty() || makeLocal(ev.mouse.where).x < size.x - n) return;           // the frame, which the window drags by
    Stream* st = win->stream;
    clearEvent(ev);
    if (win->last()) openMore(*g_app, st, {});
    else st->to[win->at() + 1]->select();
}

void TPourView::handleEvent(TEvent& ev) {
    ww::normalisePaste(ev);
    TView::handleEvent(ev);
    if (!win->stream) return;
    Stream& s = *win->stream;
    const int n = (int)s.text.size();
    if (ev.what == evMouseDown) {
        const TPoint cell = makeLocal(ev.mouse.where), m = {(cell.x - 1) / s.wide + 1, cell.y / s.high};
        const int k = win->at();
        int best = -1, far = 1 << 30;
        for (int i = 0; i <= n; ++i) {
            const Pos& p = s.pos[i];
            if (p.win != k) continue;
            const int d = std::abs(p.y - m.y) * 1000 + std::abs(p.x + 1 - m.x);
            if (d < far) far = d, best = i;
        }
        if (best >= 0) s.caret = best;
        clearEvent(ev);
        s.draw();
        return;
    }
    if (ev.what != evKeyDown) return;
    auto step = [&](int dy) {
        const Pos p = s.pos[s.caret];
        int best = s.caret, far = 1 << 30;
        for (int i = s.caret + dy; i >= 0 && i <= n; i += dy) {
            const Pos& q = s.pos[i];
            if (q.win < 0) break;
            if (q.win == p.win && q.y == p.y) continue;
            if (far != 1 << 30 && (q.win != s.pos[best].win || q.y != s.pos[best].y)) break;     // one row only
            if (std::abs(q.x - p.x) < far) far = std::abs(q.x - p.x), best = i;
        }
        s.caret = best;
    };
    const std::string typed(ev.keyDown.text, ev.keyDown.textLength);
    switch (ev.keyDown.keyCode) {
        case kbLeft: s.caret = std::max(0, s.caret - 1); break;
        case kbRight: s.caret = std::min(n, s.caret + 1); break;
        case kbUp: step(-1); break;
        case kbDown: step(1); break;
        case kbHome: while (s.caret > 0 && s.pos[s.caret - 1].win == s.pos[s.caret].win && s.pos[s.caret - 1].y == s.pos[s.caret].y) --s.caret; break;
        case kbEnd: while (s.caret < n && s.pos[s.caret + 1].win == s.pos[s.caret].win && s.pos[s.caret + 1].y == s.pos[s.caret].y) ++s.caret; break;
        case kbBack: if (s.caret > 0) s.edit(s.caret - 1, 1, {}); break;
        case kbDel: if (s.caret < n) s.edit(s.caret, 1, {}); break;
        case kbEnter: s.edit(s.caret, 0, {"\n"}); break;
        default: {
            std::vector<std::string> put;
            const char c = ev.keyDown.charScan.charCode;
            if (!typed.empty()) put = characters(typed);
            else if (c >= 32 && c < 127) put = {std::string(1, c)};
            if (put.empty() || put[0] == "\n") return;
            s.edit(s.caret, 0, put);
        }
    }
    clearEvent(ev);
    const int k = s.pos[s.caret].win;                                // the caret goes on into the next window, and so do the hands
    if (k >= 0 && s.to[k] != win) s.to[k]->select();
    s.draw();
}

// ---------------------------------------------------------------- the words on their way

void onTheirWay(std::vector<sprites::LayerCell>& out) {
    const auto now = Clock::now();
    for (const auto& s : g_streams)
        for (const auto& f : s.flights) {
            auto w = std::find_if(s.words.begin(), s.words.end(), [&](const Word& q) { return q.from == f.word; });
            if (w == s.words.end()) continue;
            TPourWindow* in = s.to[w->at.win >= 0 ? w->at.win : (int)s.to.size() - 1];
            const TPoint end = w->at.win >= 0 ? in->cell(w->at.x, w->at.y) : in->behind(w->to - w->from);
            double t = std::chrono::duration<double, std::milli>(now - f.leaves).count() / kFlyMs;
            if (t >= 1 && w->at.win < 0) continue;                    // gone behind the +N
            t = std::max(0.0, std::min(1.0, t));
            t = t * t * (3 - 2 * t);
            const int x = (int)std::lround(f.start.x + (end.x - f.start.x) * t), y = (int)std::lround(f.start.y + (end.y - f.start.y) * t);
            const auto c = ww::windowColour(in);
            const int ink = c.ink >= 0 ? c.ink : c.bg == 7 || c.bg == 3 || c.bg == 2 ? 0 : 15;
            for (int i = w->from; i < w->to; ++i)
                letterCells(s, s.text[i], [&](int dx, int dy, const std::string& ch) { out.push_back({x + (i - w->from) * s.wide + dx, y + dy, ch, ink, -1, ""}); });
        }
}
using LayerFn = void (*)(std::vector<sprites::LayerCell>&);
bool layerIsOurs() { auto* p = sprites::layer.target<LayerFn>(); return p && *p == onTheirWay; }

void tick(TWwdosApp&) {
    const auto now = Clock::now();
    bool any = false;
    for (auto& s : g_streams) {
        const size_t n = s.flights.size();
        const bool alone = !sprites::layer || layerIsOurs();          // another layer is on: the words are there at once
        s.flights.erase(std::remove_if(s.flights.begin(), s.flights.end(), [&](const Flight& f) {
            return !alone || now >= f.leaves + std::chrono::milliseconds(kFlyMs); }), s.flights.end());
        if (s.flights.size() != n) s.draw();
        any = any || !s.flights.empty();
    }
    if (any && !sprites::layer) sprites::layer = LayerFn(onTheirWay);
    else if (!any && layerIsOurs()) { sprites::layer = nullptr; sprites::layout(); }
}

// ---------------------------------------------------------------- commands

std::string stateJson(TWwdosApp& app) {
    std::ostringstream o;
    o << "{\"streams\":[";
    bool first = true;
    for (const auto& s : g_streams) {
        o << (first ? "" : ",") << "{\"stream\":\"" << json_escape(s.name) << "\",\"text\":\"" << json_escape(joined(s.text, 0, (int)s.text.size()))
          << "\",\"words\":" << s.words.size() << ",\"over\":" << s.over() << ",\"moving\":" << s.flights.size() << ",\"windows\":[";
        first = false;
        for (size_t i = 0; i < s.to.size(); ++i) {
            std::string t;
            for (const auto& l : s.to[i]->lines()) t += (t.empty() || l.empty() ? "" : " ") + l;
            o << (i ? "," : "") << "{\"id\":\"" << ww::deskIdOf(app, s.to[i]) << "\",\"words\":" << s.to[i]->count() << ",\"text\":\"" << json_escape(t) << "\"}";
        }
        o << "]}";
    }
    o << "]}";
    return o.str();
}

// The stream that a command means: stream=, the one id= is in, or the only one.
Stream* meant(TWwdosApp& app, const Params& p, std::string& err) {
    Stream* s = nullptr;
    if (!p.str("stream").empty()) s = streamNamed(p.str("stream"));
    else if (!p.str("id").empty()) { auto* w = asPour(ww::deskFind(app, p.str("id"))); s = w ? w->stream : nullptr; }
    else if (g_streams.size() == 1) s = &g_streams.front();
    if (!s) err = g_streams.size() > 1 ? "err which text? stream= or id= (pour_state lists them)" : "err no such poured text (open_pour text=)";
    return s;
}

const char* spawn(TWwdosApp& app, const KV& kv) {
    g_app = &app;
    const Params p(kv);
    std::string name = p.str("stream");
    if (name.empty()) for (int i = 1; streamNamed(name = "pour" + std::to_string(i)); ++i) {}
    Stream* s = streamNamed(name);
    if (!s) {
        g_streams.push_back({});
        s = &g_streams.back();
        s->name = name;
        s->pos.resize(1);
        if (p.num("big", 0)) s->wide = 3, s->high = 5;
    }
    if (s->text.empty()) {
        const bool given = kv.count("text");
        s->text = characters(given ? p.str("text") : s->to.empty() && p.str("stream").empty()
            ? "Type here. When this window is full, the words go on into the next one. Make it narrower and more of them go. "
              "The number at the bottom is how many have no window yet: click it and they get one." : "");
        s->caret = given ? 0 : (int)s->text.size();
        s->flow(false);
    }
    TRect r;
    const TRect* b = p.bounds(r);
    if (!b) { r = s->to.empty() ? TRect(4, 3, 40, 12) : beside(s->to.back()); }
    openInto(app, s, r, p, p.str("n").empty() ? (s->to.empty() ? 1 : s->to.back()->n + 1) : std::atof(p.str("n").c_str()));
    return nullptr;
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    g_app = &app;
    const Params p(kv);
    if (name != "pour_state" && name != "pour_more" && name != "pour_edit") return "";
    *handled = true;
    if (name == "pour_state") return stateJson(app);
    std::string err;
    Stream* s = meant(app, p, err);
    if (!s) return err;
    if (name == "pour_more") {
        openMore(app, s, kv);
        return "ok";
    }
    const std::string find = p.str("find"), all = joined(s->text, 0, (int)s->text.size());
    int from = (int)s->text.size(), gone = 0;
    if (!find.empty()) {
        const size_t at = all.find(find);
        if (at == std::string::npos) return "err the text does not say that";
        from = (int)characters(all.substr(0, at)).size();
        gone = (int)characters(find).size();
    } else if (p.str("put").empty()) return "err find= the words to change, put= what to write there (put= alone writes at the end)";
    // Only what differs is changed, so a word that stays is the same word and the caret keeps its place.
    auto put = characters(p.str("put"));
    while (gone && !put.empty() && s->text[from] == put.front()) { ++from; --gone; put.erase(put.begin()); }
    while (gone && !put.empty() && s->text[from + gone - 1] == put.back()) { --gone; put.pop_back(); }
    const Pos at = s->pos[from];                         // where it stood, for a script that has something to show there
    const TPoint cell = at.win >= 0 ? s->to[at.win]->cell(at.x, at.y) : TPoint{-1, -1};
    s->edit(from, gone, put);
    return "ok x=" + std::to_string(cell.x) + " y=" + std::to_string(cell.y);
}

std::map<std::string, std::string> keep(TWindow* w) {
    auto* p = asPour(w);
    if (!p || !p->stream) return {};
    std::ostringstream n;
    n << p->n;
    return {{"stream", p->stream->name}, {"text", joined(p->stream->text, 0, (int)p->stream->text.size())}, {"n", n.str()}, {"big", p->stream->high > 1 ? "1" : "0"}, {"title", p->getTitle(80) ? p->getTitle(80) : ""}};
}

}  // namespace

WW_DESK_FEATURE(pour) {
    f.commands = {
        {"pour_state", "Every text that is poured through windows (docs/pour.md): its windows in order, what each one shows, and how many words have no room (over)", false},
        {"pour_more", "Open the next window for a poured text, as a click on its +N does: stream= or id= says which text; optional x, y, w, h, title", false},
        {"pour_edit", "Change a poured text: find= the words, put= what stands there instead (nothing takes them out; put= alone writes at the end), stream= or id=. Every window after it moves up or down. Answers with the desk cell where the change begins (x=-1: it had no room)", false},
    };
    f.exec = exec;
    f.says = [](const std::string& name, const KV&) { return name == "pour_state" ? std::string() : name; };
    f.windowTypes = {{"pour", spawn, [](TWindow* w) { return asPour(w) != nullptr; }, nullptr, 36, 9}};
    f.menu = {{"Pour te~x~t", "open_pour"}};
    f.tick = tick;
    f.keep = keep;
}
