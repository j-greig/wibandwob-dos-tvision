// Pages, and many windows in one command: how a picture is made of windows (docs/picture-desk.md).
//
//   open_page text= [x= y= w= h= title= colour= ink= inks= papers= with= shade= bare=1]
//   page_set id= [text= inks= papers= with= shade=]      the same window, other contents
//   open_windows list=JSON | path=FILE [x= y=]           a list of windows, the back one first
//
// Turbo Vision's own windows have one ink and one paper. A page may have one for every cell (inks=, papers=: rows of hex digits, a
// dot for the window's own), and a paper of two colours (with=, shade=). bare=1 has no frame and is dragged by any cell of it.
#define Uses_TDrawBuffer
#define Uses_TWindow
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TEvent
#define Uses_TFrame
#define Uses_TText
#include "page_window.h"

#include "app_api.h"
#include "art_view.h"
#include "command_params.h"
#include "core/file_text.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_windows.h"
#include "ega_theme.h"
#include "notitle_frame.h"
#include "readable.h"

#include <algorithm>

namespace {

using KV = std::map<std::string, std::string>;
using Rows = std::vector<std::string>;
const char* const kKept[] = {"text", "inks", "papers", "with", "shade", "bare"};
const char* const kShades[] = {"", "\u2591", "\u2592", "\u2593"};
const size_t kMostWindows = 500;

Rows rowsOf(const std::string& s) {
    Rows out;
    for (size_t from = 0; from < s.size();) {
        size_t to = std::min(s.find('\n', from), s.size());
        out.push_back(s.substr(from, to - from - (to > from && s[to - 1] == '\r')));
        from = to + 1;
    }
    return out;
}

// The colour a row of hex digits gives a cell, or otherwise.
int hexAt(const Rows& rows, int x, int y, int otherwise) {
    if (y >= (int)rows.size() || x >= (int)rows[y].size()) return otherwise;
    const char c = rows[y][x];
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : otherwise;
}

std::string wrongRows(const std::string& s, const char* name) {
    return s.find_first_not_of("0123456789abcdefABCDEF. \r\n") == std::string::npos ? "" : std::string("err ") + name + " is rows of hex digits, 0 to f, with . for the window's own";
}

// One character when s is exactly one cell wide, else nothing.
bool oneCell(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) n += (c & 0xC0) != 0x80;
    return n == 1 && (unsigned char)s[0] >= 32 && strwidth(s) == 1;
}

class TPageView : public TArtView {
public:
    TPageView(const TRect& r, bool bare) : TArtView(r, "page", 0), bare(bare) {}

    // Changes what is named. Answers "" or what is wrong, and then nothing is changed.
    std::string set(const KV& kv) {
        const Params p(kv);
        KV next = given;
        for (const char* k : kKept) if (p.has(k)) next[k] = p.str(k);
        int w = -1;
        std::string s, wrong = wrongRows(next["inks"], "inks");
        if (wrong.empty()) wrong = wrongRows(next["papers"], "papers");
        if (!wrong.empty()) return wrong;
        if (!next["with"].empty() && (w = ww::colourOf(next["with"])) < 0) return "err with is a colour's name or 0-15";
        const std::string shade = next["shade"];
        if (shade == "off" || shade == "0") w = -1;
        else if (shade.empty() || shade == "medium" || shade == "2") s = kShades[2];
        else if (shade == "light" || shade == "1") s = kShades[1];
        else if (shade == "dark" || shade == "3") s = kShades[3];
        else if (oneCell(shade)) s = shade;
        else return "err shade is light, medium, dark, off or one character";
        given = next;
        with = w;
        mark = s;
        text = rowsOf(given["text"]);
        inks = rowsOf(given["inks"]);
        papers = rowsOf(given["papers"]);
        return "";
    }
    const KV& kept() const { return given; }

    void draw() override {
        TColorAttr own = ww::egaAttr(7, 0);
        ww::contentAttr(this, 15, own);
        for (int y = 0; y < size.y; ++y) {
            TDrawBuffer b;
            const std::string row = y < (int)text.size() ? text[y] : "";
            size_t i = 0;
            for (int x = 0; x < size.x;) {
                size_t n = 0;
                if (i < row.size()) for (n = 1; i + n < row.size() && ((unsigned char)row[i + n] & 0xC0) == 0x80; ++n) {}
                std::string one = n ? row.substr(i, n) : " ";
                i += n;
                int wide = n > 1 ? (int)strwidth(one) : 1;
                if (n && (wide < 1 || (unsigned char)one[0] < 32)) { if (wide < 1) continue; one = " "; }
                if (x + wide > size.x) { one = " "; wide = 1; }
                TColorAttr a = own;
                const int ink = hexAt(inks, x, y, -1), paper = hexAt(papers, x, y, -1);
                if (ink >= 0) a.setForeground(ww::egaRGB(ink));
                if (paper >= 0) a.setBackground(ww::egaRGB(paper));
                if (one == " " && with >= 0 && paper < 0) { one = mark; a.setForeground(ww::egaRGB(with)); }
                b.moveStr((ushort)x, one, a);
                x += wide;
            }
            writeLine(0, y, size.x, 1, b);
        }
    }
    void handleEvent(TEvent& ev) override {
        if (bare && ev.what == evMouseDown && ev.mouse.buttons == mbLeftButton && owner && owner->owner) {     // no title bar to take it by
            TRect limits = owner->owner->getExtent();
            TPoint least, most;
            owner->sizeLimits(least, most);
            owner->dragView(ev, owner->dragMode | dmDragMove, limits, least, most);
            clearEvent(ev);
            return;
        }
        TArtView::handleEvent(ev);
    }
    std::string describeState() const override {
        return std::string("page of text, ") + std::to_string(text.size()) + " rows" + (inks.empty() && papers.empty() ? "" : ", cells in colours of their own") + (with >= 0 ? ", paper mixed with " + std::string(ww::wordOf(with)) : "");
    }
    bool describeText(std::vector<std::string>& out) const override { out = text; return true; }

    const bool bare;
protected:
    void step() override {}
    void restart() override {}
private:
    KV given;
    Rows text, inks, papers;
    int with = -1;
    std::string mark;
};

class TPageWindow : public TTileWindow, public ww::AnyColour {
public:
    WW_COLOUR_PALETTE_OVERRIDE
    static TFrame* noFrame(TRect r) { return new TGhostFrame(r); }
    TPageWindow(const TRect& r, const char* title, bool bare) : TWindowInit(bare ? &noFrame : &TWindow::initFrame), TTileWindow(r, title) {
        insert(view = new TPageView(bare ? getExtent() : inside(), bare));
    }
    void sizeLimits(TPoint& lo, TPoint& hi) override { TWindow::sizeLimits(lo, hi); lo = view && view->bare ? TPoint{1, 1} : TPoint{3, 3}; }
    TPageView* view = nullptr;
};

TPageWindow* pageOf(TWindow* w) { return dynamic_cast<TPageWindow*>(w); }
bool matches(TWindow* w) { return pageOf(w) != nullptr; }

const char* spawn(TWwdosApp& app, const KV& kv) {
    static std::string wrong;
    const Params p(kv);
    const bool bare = p.on("bare") || p.on("frameless");
    int wide = 1, high = 0;
    for (const std::string& row : rowsOf(p.str("text"))) { wide = std::max(wide, (int)strwidth(row)); ++high; }
    const int edge = bare ? 0 : 2;
    const TRect r = p.within(TRect(0, 0, wide + edge, std::max(1, high) + edge));
    if (r.b.x - r.a.x < 1 + edge || r.b.y - r.a.y < 1 + edge) return bare ? "err a page is at least 1 by 1" : "err a page with a frame is at least 3 by 3";
    const std::string colour = p.str("colour", p.str("bg").c_str()), ink = p.str("ink", p.str("fg").c_str());
    if ((!colour.empty() && colour != "default" && ww::colourOf(colour) < 0) || (!ink.empty() && ww::colourOf(ink) < 0)) return "err colour and ink are a colour's name or 0-15";
    auto* w = new TPageWindow(r, p.str("title").c_str(), bare);
    wrong = w->view->set(kv);
    if (!wrong.empty()) { TObject::destroy(w); return wrong.c_str(); }
    const std::string id = ww::deskInsert(app, w);
    if (!colour.empty() || !ink.empty()) api_window_colour(app, id, colour, ink);
    return nullptr;
}

// ---- many windows at once

// An object of plain values as the words of a command. A list of texts is one text, a row each.
bool readObject(const std::string& s, size_t& at, KV& out) {
    auto skip = [&] { at = std::min(s.find_first_not_of(" \t\r\n,", at), s.size()); };
    for (++at;;) {
        skip();
        if (at < s.size() && s[at] == '}') { ++at; return true; }
        if (at >= s.size() || s[at] != '"') return false;
        const std::string key = json_read_string(s, at, &at);
        at = std::min(s.find_first_not_of(" \t\r\n", at), s.size());
        if (at >= s.size() || s[at] != ':') return false;
        at = std::min(s.find_first_not_of(" \t\r\n", at + 1), s.size());
        if (at >= s.size()) return false;
        std::string value;
        if (s[at] == '"') value = json_read_string(s, at, &at);
        else if (s[at] == '[') {
            for (++at, skip(); at < s.size() && s[at] == '"'; skip()) value += json_read_string(s, at, &at) + "\n";
            if (at >= s.size() || s[at] != ']') return false;
            ++at;
        } else if (s[at] == '{') return false;
        else {
            const size_t end = std::min(s.find_first_of(",}] \t\r\n", at), s.size());
            value = s.substr(at, end - at);
            at = end;
            if (value == "null") continue;
        }
        out[key] = value;
    }
}

// What is taken out of an item before the window is opened, and the command that is told it afterwards.
struct After { const char* key; const char* command; const char* as; };
const After kAfter[] = {{"lines", "window_frame", "lines"}, {"frame_ink", "window_frame", "ink"}, {"title_ink", "window_frame", "title_ink"},
                        {"icons", "window_frame", "icons"}, {"shadow", "window_shadow", "on"}};

std::string openWindows(TWwdosApp& app, const Params& p) {
    std::string s = p.str("list");
    const std::string path = p.str("path");
    if (s.empty() && path.empty()) return "err missing list or path";
    if (s.empty() && !readFileText(path, s)) return "err cannot read " + path;
    size_t at = s.find_first_not_of(" \t\r\n");
    KV desk;
    std::string shadow;
    if (at != std::string::npos && s[at] == '{') {            // the desk and its windows
        const size_t list = json_find_value(s, "windows");
        size_t d = json_find_value(s, "desk");
        if (d != std::string::npos && d < list && s[d] == '{' && !readObject(s, d, desk)) return "err desk is an object of char, fg and bg";
        const size_t sh = json_find_value(s, "shadow");
        if (sh < list) { KV one; size_t o = 0; const std::string wrapped = "{\"v\":" + s.substr(sh, s.find_first_of(",}", sh) - sh) + "}"; if (readObject(wrapped, o, one)) shadow = one["v"]; }
        at = list;
    }
    if (at == std::string::npos || s[at] != '[') return "err the list is [ {window}, ... ] or {\"windows\": [ ... ]}";
    std::vector<KV> items;
    for (++at;; ) {
        at = s.find_first_not_of(" \t\r\n,", at);
        if (at == std::string::npos) return "err the list has no end";
        if (s[at] == ']') break;
        KV item;
        if (s[at] != '{' || !readObject(s, at, item)) return "err window " + std::to_string(items.size()) + " of the list cannot be read; values are texts, numbers, true, false, or a list of texts for rows";
        items.push_back(item);
        if (items.size() > kMostWindows) return "err at most " + std::to_string(kMostWindows) + " windows";
    }
    const resident::Who who = resident::currentWho();
    auto run = [&](const std::string& name, const KV& kv) { return ww::deskRunAs(app, name, kv, who); };
    const int dx = p.num("x"), dy = p.num("y");
    std::string ids, trouble;
    auto check = [&](size_t i, const std::string& said) {
        if (said.rfind("err", 0) != 0 && said.find("not_read") == std::string::npos && said.find("colour_error") == std::string::npos && said.find("not read") == std::string::npos) return;
        trouble += (trouble.empty() ? "" : ",") + ("{\"n\":" + std::to_string(i)) + ",\"said\":" + json_quote(said) + "}";
    };
    TProgram::deskTop->lock();                                // drawn once, when all of them are there
    if (desk.count("char")) check(0, run("desktop_texture", {{"char", desk["char"]}}));
    if (desk.count("fg") || desk.count("bg")) check(0, run("desktop_color", {{"fg", desk.count("fg") ? desk["fg"] : "7"}, {"bg", desk.count("bg") ? desk["bg"] : "0"}}));
    if (!shadow.empty()) check(0, run("window_shadow", {{"id", "all"}, {"on", shadow}}));
    for (size_t i = 0; i < items.size(); ++i) {
        KV& kv = items[i];
        kv.emplace("type", "page");
        if (dx && kv.count("x")) kv["x"] = std::to_string(std::atoi(kv["x"].c_str()) + dx);
        if (dy && kv.count("y")) kv["y"] = std::to_string(std::atoi(kv["y"].c_str()) + dy);
        std::map<std::string, KV> later;
        for (const After& a : kAfter) {
            const auto it = kv.find(a.key);
            if (it == kv.end()) continue;
            later[a.command][a.as] = it->second;
            kv.erase(it);
        }
        const std::string said = run("create_window", kv), id = json_string_field(said, "id");
        check(i, said);
        ids += (i ? "," : "") + (id.empty() ? std::string("null") : json_quote(id));
        if (id.empty()) continue;
        for (auto& l : later) { l.second["id"] = id; check(i, run(l.first, l.second)); }
    }
    TProgram::deskTop->unlock();
    TProgram::deskTop->redraw();
    return "{\"ok\":" + std::string(trouble.empty() ? "true" : "false") + ",\"ids\":[" + ids + "]" + (trouble.empty() ? "" : ",\"trouble\":[" + trouble + "]") + "}";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    if (name == "open_page") { const char* err = spawn(app, kv); return err ? err : "ok"; }
    if (name == "page_set") {
        TPageWindow* w = pageOf(ww::deskFind(app, p.str("id")));
        if (!w) return "err id is not a page: " + p.str("id");
        const std::string wrong = w->view->set(kv);
        if (!wrong.empty()) return wrong;
        w->view->drawView();
        return "ok";
    }
    if (name == "open_windows") return openWindows(app, p);
    *handled = false;
    return "";
}

}  // namespace

std::string api_page_paper(TWindow* w, const std::string& with, const std::string& shade) {
    TPageWindow* page = pageOf(w);
    if (!page) return "err only a page mixes two colours (open_page)";
    KV kv;
    if (!with.empty()) kv["with"] = with;
    if (!shade.empty()) kv["shade"] = shade;
    const std::string wrong = page->view->set(kv);
    page->view->drawView();
    return wrong.empty() ? "ok" : wrong;
}

WW_DESK_FEATURE(page_window) {
    f.commands = {
        {"open_page", "Open a window with the text given here, no file: text= (rows parted by line ends) [x= y= w= h= title= colour= ink=]. As big as its text without w and h, down to 3 by 3. inks= papers= a colour for each cell: rows of hex digits 0-f, . for the window's own. "
                      "Half-tone paper, two colours mixed: with=COLOUR shade=light|medium|dark. bare=1: no frame, down to 1 by 1, dragged by any cell", false},
        {"page_set", "Change a page: id= and any of text= inks= papers= with= shade= (shade=off: one colour again)", false},
        {"open_windows", "Open many windows with one command, the back one first: list= JSON, or path= a file of it: [{\"text\":[\"row\",\"row\"],\"x\":1,\"y\":2,\"w\":20,\"h\":8,\"colour\":\"blue\"}, ...]. Each takes the words of open_page, or of its own \"type\" "
                         "(as create_window), and lines, frame_ink, title_ink, icons, shadow (0|1|desk). Or {\"desk\":{\"char\":\" \",\"fg\":7,\"bg\":0},\"shadow\":\"desk\",\"windows\":[...]}. x= y= move them all. Answers ids, and trouble for what was wrong. From a picture: tools/picture_desk.py", false},
    };
    f.exec = exec;
    f.windowTypes = {{"page", spawn, matches, nullptr, 40, 12}};
    f.keep = [](TWindow* w) {
        KV out;
        if (TPageWindow* p = pageOf(w)) { for (const auto& k : p->view->kept()) if (!k.second.empty()) out.insert(k); if (p->view->bare) out["bare"] = "1"; }
        return out;
    };
}
