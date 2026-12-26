// The one box (docs/find.md): F9, some words, and what the desk has of them, the best first. Enter opens it.
// With nothing typed it shows what was touched last. When what is typed asks for something to be done, and not found, that
// comes first, in words, and Enter does it (docs/ask.md).
#define Uses_TText
#define Uses_TProgram
#define Uses_TDeskTop
#include "art_view.h"

#include <chrono>
#include <ctime>
#include <set>

#include "ask.h"
#include "command_params.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_windows.h"
#include "ega_theme.h"
#include "finder.h"
#include "line_edit.h"
#include "paste_keys.h"

namespace {

using KV = std::map<std::string, std::string>;
TWwdosApp* g_app = nullptr;
struct Chosen { std::string window; finder::Doc doc; };
std::vector<Chosen> g_chosen;                 // opened on the tick: opening one may close the box

std::string ago(long long when) {
    if (!when) return "";
    const std::time_t now = std::time(nullptr), t = (std::time_t)when;
    const long long s = (long long)now - when;
    char b[24];
    if (s < 90) return "now";
    if (s < 3600) std::snprintf(b, sizeof b, "%lld min", s / 60);
    else if (s < 86400) std::snprintf(b, sizeof b, "%lld h", s / 3600);
    else std::strftime(b, sizeof b, s < 300 * 86400 ? "%d %b" : "%b %Y", std::localtime(&t));
    return b;
}

class TFindView : public TArtView {
public:
    TFindView(const TRect& r) : TArtView(r, "find", 0) { eventMask |= evMouseDown; box.most = 200; look(); }

    std::string id;
    ww::LineEdit box;

    std::string describeState() const override { return "find: \"" + box.text + "\", " + std::to_string(rows.size()) + " found" + (rows.empty() ? "" : "; on " + rows[(size_t)at].doc.title); }
    bool describeText(std::vector<std::string>& out) const override {
        out.push_back("Find " + box.text);
        for (const auto& r : rows) out.push_back(r.doc.kind + "  " + r.doc.title + "  " + r.line);
        return true;
    }

    void look() {
        rows.clear();
        for (const auto& h : finder::find(*g_app, box.text, 40)) rows.push_back({*h.doc, h.line});
        std::set<std::string> want;
        for (const auto& w : finder::read(box.text, (long long)std::time(nullptr)).words) want.insert(w);
        words = want;
        at = top = 0;
        said.clear();
        typedAt = std::chrono::steady_clock::now();
        asking = box.text.find(' ') != std::string::npos;
    }
    // The model is asked once the typing has stopped for a moment, or Enter was pressed.
    void consider(bool now) {
        if (!asking || (!now && std::chrono::steady_clock::now() - typedAt < std::chrono::milliseconds(300))) return;
        asking = false;
        const ask::Plan p = ask::plan(box.text);
        if (!ask::worthOffering(p)) return;
        finder::Doc d;
        d.kind = "do"; d.key = "do"; d.title = ask::inWords(p.program());
        d.open = ww::commandLine("ask_do", {{"program", p.program()}});
        rows.insert(rows.begin(), {d, p.program()});
        if (at) ++at;
        drawView();
    }
    void answer(const std::string& why) { said = why; drawView(); }
    void type(const std::string& s) { box.put(s); look(); drawView(); }

    void draw() override {
        TColorAttr ink(TColorBIOS(7), TColorBIOS(0));
        ww::contentAttr(this, 15, ink);
        TColorAttr face = ink, lit = ink, dim = ink;
        face.setForeground(ink.getBackground()); face.setBackground(ink.getForeground());
        if (ink.getForeground().isBIOS()) { lit.setForeground(TColorBIOS(15)); dim.setForeground(TColorBIOS(8)); }
        std::vector<TScreenCell> c((size_t)size.x * size.y, TScreenCell(' ', ink));
        auto put = [&](int x, int y, const std::string& s, TColorAttr a, int most = 999) {
            if (y < size.y && x < size.x && most > 0) TText::drawStr(TSpan<TScreenCell>(&c[(size_t)y * size.x + x], (size_t)std::min(most, size.x - x)), 0, s, 0, a);
        };
        put(1, 0, "Find", lit);
        if (size.x > 8) box.draw(&c[6], size.x - 7, face, lit, (state & sfFocused) != 0);
        const int fit = std::max(1, (size.y - 2) / 2);
        if (at < top) top = at;
        if (at >= top + fit) top = at - fit + 1;
        for (int i = 0; i < fit && top + i < (int)rows.size(); ++i) {
            const Row& r = rows[(size_t)(top + i)];
            const int y = 2 + i * 2;
            const bool here = top + i == at;
            const TColorAttr a = here ? face : ink;
            if (here) put(0, y, std::string(size.x, ' '), face);
            const std::string when = r.doc.kind == "window" ? "open" : r.doc.away ? "put away" : ago(r.doc.when);
            put(1, y, r.doc.kind, here ? face : dim, 8);
            put(9, y, r.doc.title, here ? face : lit, size.x - 11 - (int)when.size());
            put(size.x - 1 - (int)when.size(), y, when, a);
            // Its line, with the words that were asked for bright.
            int x = 9;
            std::string word;
            for (size_t k = 0; k <= r.line.size(); ++k) {
                const unsigned char ch = k < r.line.size() ? (unsigned char)r.line[k] : ' ';
                if (std::isalnum(ch) || ch >= 0x80) { word += (char)ch; continue; }
                bool hit = false;
                const std::string s = finder::stem(lower(word));
                for (const auto& w : words) hit = hit || (!s.empty() && s.compare(0, w.size(), w) == 0);
                put(x, y + 1, word, hit ? lit : dim, size.x - x - 1);
                x += strwidth(TStringView(word));
                word.clear();
                if (k < r.line.size()) put(x++, y + 1, std::string(1, ch < ' ' ? ' ' : (char)ch), dim, size.x - x);
            }
        }
        if (!said.empty()) put(6, size.y - 1, said, lit);
        if (rows.empty()) put(6, 2, box.text.empty() ? "Nothing here yet." : "Nothing of that on this desk.", dim);
        for (int y = 0; y < size.y; ++y) writeLine(0, y, size.x, 1, &c[(size_t)y * size.x]);
    }

    void handleEvent(TEvent& ev) override {
        ww::normalisePaste(ev);
        if (ev.what == evMouseDown) {
            const int i = top + (makeLocal(ev.mouse.where).y - 2) / 2;
            if (makeLocal(ev.mouse.where).y >= 2 && i < (int)rows.size()) { if (i == at || (ev.mouse.eventFlags & meDoubleClick)) choose(); at = i; drawView(); }
            clearEvent(ev);
            return;
        }
        TArtView::handleEvent(ev);
    }

protected:
    bool press(const KeyDownEvent& k) override {
        const int fit = std::max(1, (size.y - 2) / 2), last = std::max(0, (int)rows.size() - 1);
        if (k.keyCode == kbUp) at = std::max(0, at - 1);
        else if (k.keyCode == kbDown) at = std::min(last, at + 1);
        else if (k.keyCode == kbPgUp) at = std::max(0, at - fit);
        else if (k.keyCode == kbPgDn) at = std::min(last, at + fit);
        else if (k.keyCode == kbEnter) choose();
        else if (k.keyCode == kbEsc) { if (box.text.empty()) g_chosen.push_back({id, {}}); else { box.put(""); look(); } }
        else {
            const std::string was = box.text;
            if (!box.key(k)) return false;
            if (box.text != was) look();
        }
        return true;
    }

private:
    struct Row { finder::Doc doc; std::string line; };
    static std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
    void choose() { consider(true); if (at < (int)rows.size()) g_chosen.push_back({id, rows[(size_t)at].doc}); }
    std::vector<Row> rows;
    std::set<std::string> words;
    int at = 0, top = 0;
    std::string said;                             // why something could not be done
    bool asking = false;
    std::chrono::steady_clock::time_point typedAt;
};

class TFindWindow : public TTileWindow {
public:
    TFindWindow(const TRect& r) : TWindowInit(&TWindow::initFrame), TTileWindow(r, "Find") { insert(view = new TFindView(inside())); }
    void sizeLimits(TPoint& lo, TPoint& hi) override { TWindow::sizeLimits(lo, hi); lo = TPoint{24, 7}; }
    TFindView* view;
};
bool matches(TWindow* w) { return dynamic_cast<TFindWindow*>(w) != nullptr; }

const char* spawn(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    auto* w = ww::frontWindow<TFindWindow>();
    if (w) w->select();
    else {
        TRect r;
        const TPoint desk = TProgram::deskTop->size;
        if (!p.bounds(r)) r = ww::centred(TRect(0, 0, desk.x, desk.y), 66, 22);
        w = new TFindWindow(r);
        w->view->id = ww::deskInsert(app, w);
    }
    if (p.has("text")) w->view->type(p.str("text"));
    return nullptr;
}

void tick(TWwdosApp& app) {
    if (auto* w = ww::frontWindow<TFindWindow>()) w->view->consider(false);
    if (g_chosen.empty()) return;
    const auto all = std::move(g_chosen);
    g_chosen.clear();
    for (const auto& c : all) {
        const std::string r = c.doc.key.empty() ? "" : finder::open(app, c.doc, resident::personWho());
        auto* w = dynamic_cast<TFindWindow*>(ww::deskFind(app, c.window));
        const std::string why = r.compare(0, 3, "err") == 0 ? r.substr(std::min<size_t>(4, r.size())) : json_string_field(r, "stopped");
        if (w && why.empty()) w->close();
        else if (w) { w->select(); w->view->answer(why); }
    }
}

void afterEvent(TWwdosApp& app, TEvent& e) {
    if (e.what != evKeyDown || e.keyDown.keyCode != kbF9) return;
    ww::featureRunAs(app, "open_find", resident::eventWho());
    e.what = evNothing;
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = name == "open_find";
    if (!*handled) return "";
    spawn(app, kv);
    return "{\"ok\":true,\"id\":\"" + ww::frontWindow<TFindWindow>()->view->id + "\"}";
}

void start(TWwdosApp& app) { g_app = &app; }

}  // namespace

WW_DESK_FEATURE(finder_window) {
    f.commands = {{"open_find", "The find box (F9): text= x= y= w= h=. Typing finds, Up and Down choose, Enter opens", false}};
    f.exec = exec;
    f.start = start;
    f.tick = tick;
    f.afterEvent = afterEvent;
    f.windowTypes = {{"find", spawn, matches, nullptr, 66, 22}};
    f.menu = {{"~F~ind...  F9", "open_find"}};
}
