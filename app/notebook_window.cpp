// A notebook for each resident: they write in it, and nobody is asked to read it. Wib & Wob asked for it.
// Docs: docs/leave-and-notebook.md.
//
// The privacy is manners, not security: the pages are plain text in WWDOS_HOME/NOTEBOOK. What this file
// promises is that the desk does not pass them on. The window shows a closed cover, the describer says
// "a closed notebook, N pages" and never a line of it, the act log says that something was written and not what,
// and a cover the person opens is written down where its owner will find it (read_by).
#include "desk_feature.h"

#include "core/json_utils.h"
#include "describe.h"
#include "ega_theme.h"
#include "resident_life.h"
#include "resident_senses.h"
#include "screen_text.h"
#include "text_wrap.h"

#define Uses_TDeskTop
#define Uses_TDrawBuffer
#define Uses_TEvent
#define Uses_TKeys
#define Uses_TProgram
#define Uses_TWindow
#include <tvision/tv.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

namespace {

using KV = std::map<std::string, std::string>;

const char* const kOwners[] = {"wib", "wob", "scramble"};
const size_t kPageBytes = 4000;
const int kWide = 40, kHigh = 14;

std::string get(const KV& kv, const char* k, const std::string& def = "") {
    auto it = kv.find(k);
    return it == kv.end() ? def : it->second;
}
std::string lower(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
bool isOwner(const std::string& s) {
    for (auto o : kOwners) if (s == o) return true;
    return false;
}
std::string titled(std::string s) { s[0] = (char)std::toupper((unsigned char)s[0]); return s; }
std::string count(size_t n) { return n == 0 ? "no pages yet" : std::to_string(n) + (n == 1 ? " page" : " pages"); }

// ---------------------------------------------------------------- the book on disk

struct Page { std::string when, text; };

std::string file(const std::string& who, const char* ext) {
    std::string n = who;
    for (auto& c : n) c = (char)std::toupper((unsigned char)c);
    return life::home() + "/NOTEBOOK/" + n + ext;
}

// WIB.TXT: a line for anyone who opens the file, then each page after a form feed: its date, then its text.
// Read from the disk each time: a page is small, writing is rare, and nothing is kept in memory to leak.
std::vector<Page> readBook(const std::string& who) {
    std::ifstream f(file(who, ".TXT"));
    std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::vector<Page> out;
    for (size_t p = all.find('\f'); p != std::string::npos;) {
        size_t next = all.find('\f', p + 1);
        std::string one = all.substr(p + 1, next == std::string::npos ? next : next - p - 1);
        size_t nl = one.find('\n');
        Page g{one.substr(0, nl), nl == std::string::npos ? "" : one.substr(nl + 1)};
        while (!g.text.empty() && g.text.back() == '\n') g.text.pop_back();
        out.push_back(g);
        p = next;
    }
    return out;
}

bool writeBook(const std::string& who, const std::vector<Page>& pages) {
    const std::string path = file(who, ".TXT"), tmp = path + ".tmp";
    mkdir((life::home() + "/NOTEBOOK").c_str(), 0700);
    {
        std::ofstream f(tmp, std::ios::trunc);
        chmod(tmp.c_str(), 0600);
        f << "This is " << titled(who) << "'s notebook. Nobody is asked to read it.\n";
        for (const auto& p : pages) f << "\f" << p.when << "\n" << p.text << "\n";
        f.close();
        if (!f) { std::remove(tmp.c_str()); return false; }
    }
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}

std::string stampNow() {
    char b[32];
    std::time_t t = std::time(nullptr);
    std::strftime(b, sizeof b, "%Y-%m-%d %H:%M", std::localtime(&t));
    return b;
}

// Who opened the cover and was not the owner, on disk: the act log ends with the waking, and the owner may
// only come back in a later one.
void noteReader(const std::string& who, const std::string& reader) {
    mkdir((life::home() + "/NOTEBOOK").c_str(), 0700);
    std::ofstream(file(who, ".READ"), std::ios::app) << stampNow() << "\t" << reader << "\n";
}

std::string readersJson(const std::string& who) {
    std::ifstream f(file(who, ".READ"));
    std::vector<std::string> lines;
    std::string l;
    while (std::getline(f, l)) lines.push_back(l);
    std::string out = "[";
    for (size_t i = lines.size() > 5 ? lines.size() - 5 : 0; i < lines.size(); ++i) {
        size_t tab = lines[i].find('\t');
        if (tab == std::string::npos) continue;
        out += (out.size() > 1 ? "," : "") + ("{\"when\":\"" + json_escape(lines[i].substr(0, tab))) + "\",\"who\":\"" + json_escape(lines[i].substr(tab + 1)) + "\"}";
    }
    return out + "]";
}

// ---------------------------------------------------------------- the window

class TNotebookView : public TView {
public:
    TNotebookView(const TRect& r, const std::string& owner) : TView(r), who(owner) {
        growMode = gfGrowHiX | gfGrowHiY;
        options |= ofSelectable;
        eventMask |= evKeyboard;
        pages = readBook(who).size();
    }
    void draw() override;
    void handleEvent(TEvent& ev) override;

    bool open() const { return page > 0; }
    void turnTo(size_t n);
    void close();
    void recount();

    std::string who;
    size_t pages = 0;
    size_t page = 0;       // the open page, from 1; 0 is the closed cover
private:
    void drawCover(TColorAttr ink, TColorAttr bright);
    void redraw();
    Page shown;            // the open page's text; empty while the cover is closed
    int top = 0;
    bool asked = false;    // the person pressed O once and has been told that the owner will know
};

class TNotebookWindow : public TWindow, public ww::Describable {
public:
    TNotebookWindow(const TRect& r, const std::string& who)
        : TWindowInit(&TWindow::initFrame), TWindow(r, (titled(who) + "'s notebook").c_str(), wnNoNumber) {
        TRect in = getExtent();
        in.grow(-1, -1);
        insert(book = new TNotebookView(in, who));
    }
    WW_COLOUR_PALETTE_OVERRIDE
    std::string describeState() const override {
        if (!book->open()) return "a closed notebook, " + count(book->pages) + " (" + book->who + "'s)";
        return book->who + "'s notebook, open at page " + std::to_string(book->page) + " of " + std::to_string(book->pages);
    }
    // The cover's words even while it is open: what is on a page is not the desk's to pass on.
    bool describeText(std::vector<std::string>& out) const override {
        out = {titled(book->who), count(book->pages)};
        return true;
    }
    TNotebookView* book;
};

// The books on the desk, front first.
std::vector<TNotebookWindow*> books() {
    std::vector<TNotebookWindow*> out;
    TView* first = TProgram::deskTop ? TProgram::deskTop->first() : nullptr;
    if (!first) return out;
    TView* v = first;
    do {
        if (auto* w = dynamic_cast<TNotebookWindow*>(v)) out.push_back(w);
        v = v->next;
    } while (v != first);
    return out;
}
TNotebookWindow* bookOf(const std::string& who) {
    for (auto* w : books()) if (w->book->who == who) return w;
    return nullptr;
}

bool filmed() { return ww::deskRecord("state", "", 12).find("\"recording\":true") != std::string::npos; }

// Drops the window's cached picture as well: a covered window does not redraw, and its old cells would
// still hold the page.
void TNotebookView::redraw() {
    if (owner) ww::redrawDeep(owner);
}

void TNotebookView::turnTo(size_t n) {
    auto all = readBook(who);
    pages = all.size();
    if (all.empty()) { close(); return; }
    page = std::min(std::max<size_t>(n, 1), pages);
    shown = all[page - 1];
    top = 0;
    asked = false;
    redraw();
}

void TNotebookView::close() {
    page = 0;
    shown = Page{};
    top = 0;
    asked = false;
    redraw();
}

void TNotebookView::recount() {
    size_t n = readBook(who).size();
    if (open()) turnTo(page);
    else if (n != pages) { pages = n; drawView(); }
}

void TNotebookView::drawCover(TColorAttr ink, TColorAttr bright) {
    // A book: a spine of dots and a plain cover, with its owner's name and how thick it is.
    const int bw = std::min(24, size.x - 2), bh = std::min(9, size.y - 2);
    const int bx = (size.x - bw) / 2, by = std::max(0, (size.y - 1 - bh) / 2);
    const std::string name = titled(who), thick = count(pages);
    for (int y = 0; y < size.y; ++y) {
        TDrawBuffer b;
        b.moveChar(0, ' ', ink, size.x);
        const int r = y - by;
        if (bw > 12 && r >= 0 && r < bh) {
            const bool edge = r == 0 || r == bh - 1;
            b.moveStr(bx, r == 0 ? "\xE2\x94\x8C" : edge ? "\xE2\x94\x94" : "\xE2\x94\x82", ink);
            b.moveStr(bx + bw - 1, r == 0 ? "\xE2\x94\x90" : edge ? "\xE2\x94\x98" : "\xE2\x94\x82", ink);
            if (edge) for (int x = 1; x < bw - 1; ++x) b.moveStr(bx + x, "\xE2\x94\x80", ink);
            else b.moveStr(bx + 2, "\xE2\x94\x8A", ink);
            if (r == bh / 2 - 1) b.moveStr(bx + 2 + (bw - 2 - (int)name.size()) / 2, name.c_str(), bright);
            if (r == bh / 2 + 1) b.moveStr(bx + 2 + (bw - 2 - (int)thick.size()) / 2, thick.c_str(), ink);
        }
        if (y == size.y - 1) {
            const std::string say = asked ? titled(who) + " will know. O opens it, Esc leaves it." : "";
            b.moveStr(std::max(0, (size.x - (int)say.size()) / 2), say.c_str(), bright);
        }
        writeLine(0, y, size.x, 1, b);
    }
}

void TNotebookView::draw() {
    TColorAttr ink(TColorBIOS(7), TColorBIOS(0)), bright(TColorBIOS(15), TColorBIOS(0));
    if (ww::contentAttr(this, 15, ink)) bright = ink;
    if (!open()) { drawCover(ink, bright); return; }
    const auto lines = wrapText(shown.text, std::max(1, size.x - 2));
    const int rows = std::max(1, size.y - 2);
    top = std::max(0, std::min(top, (int)lines.size() - rows));
    for (int y = 0; y < size.y; ++y) {
        TDrawBuffer b;
        b.moveChar(0, ' ', ink, size.x);
        if (y == 0) {
            const std::string n = std::to_string(page) + "/" + std::to_string(pages);
            b.moveStr(1, shown.when.c_str(), bright, size.x - 2 - (int)n.size());
            b.moveStr(ushort(std::max(0, size.x - 1 - (int)n.size())), n.c_str(), bright);
        } else if (y > 1 && top + y - 2 < (int)lines.size()) {
            b.moveStr(1, lines[top + y - 2].c_str(), ink, size.x - 1);
        }
        writeLine(0, y, size.x, 1, b);
    }
}

void openedBy(const std::string& reader, TNotebookView* v, const std::string& window);

void TNotebookView::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);
    if (ev.what != evKeyDown) return;
    const ushort k = ev.keyDown.keyCode;
    const char c = (char)std::tolower((unsigned char)ev.keyDown.charScan.charCode);
    if (!open()) {
        if (k == kbEsc && asked) { asked = false; drawView(); clearEvent(ev); return; }
        if (c != 'o') return;
        clearEvent(ev);
        // The owner opens it at once; the person is told once that the owner will know; nobody else's hand does it.
        const resident::Who by = resident::currentWho();
        const bool person = by.source == resident::Source::Console;
        if ((!person && by.actor != who) || !pages || filmed()) return;
        if (person && !asked) { asked = true; drawView(); return; }
        turnTo(pages);
        auto* w = static_cast<TWindow*>(owner);
        openedBy(by.actor, this, resident::hooks().idOf ? resident::hooks().idOf(w) : "");
        return;
    }
    if (k == kbEsc || c == 'o') close();
    else if (k == kbPgUp || k == kbLeft) turnTo(page > 1 ? page - 1 : 1);
    else if (k == kbPgDn || k == kbRight) turnTo(page + 1);
    else if (k == kbUp) { --top; drawView(); }
    else if (k == kbDown) { ++top; drawView(); }
    else return;
    clearEvent(ev);
}

void openedBy(const std::string& reader, TNotebookView* v, const std::string& window) {
    if (reader == v->who) return;
    noteReader(v->who, reader);
    resident::addAct(resident::currentWho(), "opened the cover of " + v->who + "'s notebook and read in it", window, "");
}

// ---------------------------------------------------------------- commands

TNotebookWindow* openWindow(TWwdosApp& app, const std::string& who, const KV& kv, int place) {
    if (auto* w = bookOf(who)) { w->select(); return w; }
    TRect d = TProgram::deskTop->getExtent();
    int w = kv.count("w") ? std::max(16, std::atoi(get(kv, "w").c_str())) : kWide;
    int h = kv.count("h") ? std::max(6, std::atoi(get(kv, "h").c_str())) : kHigh;
    // Side by side where the desk is wide enough, else fanned.
    const bool wide = d.b.x >= 3 * (kWide + 1) + 1;
    int x = kv.count("x") ? std::atoi(get(kv, "x").c_str()) : 1 + place * (wide ? kWide + 1 : 6);
    int y = kv.count("y") ? std::atoi(get(kv, "y").c_str()) : 2 + (wide ? 0 : place * 3);
    auto* win = new TNotebookWindow(TRect(x, y, x + w, y + h), who);
    ww::deskInsert(app, win);
    return win;
}

// Whose book a call is about: who=, else the name the caller goes by.
std::string bookNamed(const KV& kv) {
    std::string w = lower(get(kv, "who"));
    if (w.empty()) w = lower(get(kv, "as"));
    if (w.empty()) w = lower(resident::currentWho().actor);
    return w;
}

// Who is calling: a resident by its actor name, or by as= when the caller gives no name of its own.
std::string callerName(const KV& kv) {
    const std::string actor = lower(resident::currentWho().actor), as = lower(get(kv, "as"));
    const bool nameless = actor == "visitor" || actor == "api" || actor == "resident" || actor == "guest" || actor.empty();
    return nameless && isOwner(as) ? as : actor;
}

std::string oneJson(TWwdosApp& app, const std::string& who) {
    TNotebookWindow* w = bookOf(who);
    auto pages = readBook(who);
    return "{\"who\":\"" + who + "\",\"pages\":" + std::to_string(pages.size()) + ",\"last_written\":\"" +
           (pages.empty() ? "" : json_escape(pages.back().when)) + "\",\"id\":\"" + (w ? ww::deskIdOf(app, w) : "") + "\",\"cover\":\"" +
           (w && w->book->open() ? "open" : "closed") + "\",\"read_by\":" + readersJson(who) + "}";
}

// The text a page keeps: line ends stay, tabs become spaces, other control characters go.
std::string pageText(const std::string& in) {
    std::string out;
    for (char c : in) {
        if (c == '\t') out += ' ';
        else if (c == '\n' || (unsigned char)c >= 32) out += c;
    }
    while (!out.empty() && (out.back() == '\n' || out.back() == ' ')) out.pop_back();
    return out;
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const std::string who = bookNamed(kv);
    if (name == "open_notebook") {
        const bool all = get(kv, "who").empty() && !isOwner(who);
        if (!all && !isOwner(who)) return "err who is wib, wob or scramble";
        std::string ids;
        int place = 0;
        for (auto o : kOwners) {
            if (all || who == o) ids += (ids.empty() ? "\"" : ",\"") + ww::deskIdOf(app, openWindow(app, o, kv, place)) + "\"";
            ++place;
        }
        return "{\"ok\":true,\"id\":" + ids.substr(0, ids.find(',')) + ",\"ids\":[" + ids + "]}";
    }

    const std::string action = get(kv, "action", "state");
    if (action == "state") {
        if (isOwner(who)) return oneJson(app, who);
        if (!get(kv, "who").empty()) return "err who is wib, wob or scramble";
        std::string s = "{\"notebooks\":[";
        for (auto o : kOwners) s += (s.back() == '[' ? "" : ",") + oneJson(app, o);
        return s + "]}";
    }
    if (!isOwner(who)) return "err whose notebook? as= is wib, wob or scramble";
    const std::string me = callerName(kv);
    if (action == "close_cover") {   // anyone may close a book somebody left open
        if (auto* w = bookOf(who)) if (w->book->open()) w->book->close();
        return oneJson(app, who);
    }
    if (me != who) {
        if (action == "open_cover" && resident::currentWho().source != resident::Source::Console)
            return "err this is " + who + "'s notebook: " + who + " opens it, or the person at the desk does (O on its cover, and " + who + " will know)";
        if (action != "open_cover") return "err this is " + who + "'s notebook, and only " + who + " writes or reads in it from here";
    }

    auto pages = readBook(who);
    const std::string asked = get(kv, "page");
    const int page = asked.empty() ? (int)pages.size() : std::atoi(asked.c_str());
    if (action == "write") {
        const std::string text = pageText(get(kv, "text"));
        if (text.empty()) return "err text= is what goes on the page";
        if (text.size() > kPageBytes) return "err a page holds " + std::to_string(kPageBytes) + " bytes; write the rest on the next";
        pages.push_back(Page{stampNow(), text});
        if (!writeBook(who, pages)) return "err the page could not be written to disk; nothing was kept";
        if (auto* w = bookOf(who)) w->book->recount();
        return "{\"ok\":true,\"who\":\"" + who + "\",\"page\":" + std::to_string(pages.size()) + ",\"pages\":" + std::to_string(pages.size()) + "}";
    }
    if (action != "read" && action != "tear" && action != "open_cover") return "err action is state, write, read, tear, open_cover or close_cover";
    if (pages.empty()) return "err " + who + "'s notebook has no pages yet";
    if (page < 1 || page > (int)pages.size()) return "err it has pages 1 to " + std::to_string(pages.size());
    if (action == "read") {
        // One page, or the last ten.
        size_t from = !asked.empty() ? page - 1 : pages.size() > 10 ? pages.size() - 10 : 0, to = page;
        std::string s = "{\"who\":\"" + who + "\",\"pages\":" + std::to_string(pages.size()) + ",\"read\":[";
        for (size_t i = from; i < to; ++i)
            s += (i > from ? ",{" : "{") + ("\"page\":" + std::to_string(i + 1)) + ",\"when\":\"" + json_escape(pages[i].when) + "\",\"text\":\"" + json_escape(pages[i].text) + "\"}";
        // A caller who only says as= is taken at their word, and the reading is written down.
        const resident::Who by = resident::currentWho();
        if (lower(by.actor) != who) resident::addAct(by, "read " + who + "'s notebook as " + who, "", "");
        return s + "]}";
    }
    if (action == "tear") {
        if (asked.empty()) return "err page= is the page to tear out";
        pages.erase(pages.begin() + (page - 1));
        if (!writeBook(who, pages)) return "err the notebook could not be written to disk; the page is still in it";
        if (auto* w = bookOf(who)) w->book->recount();
        return oneJson(app, who);
    }
    if (filmed()) return "err the desk is being filmed (desk_record); a notebook stays closed in a film";
    auto* w = openWindow(app, who, {}, 0);
    w->book->turnTo(page);
    openedBy(me, w->book, ww::deskIdOf(app, w));
    return oneJson(app, who);
}

// The act log says that something was written, never what.
std::string says(const std::string& name, const KV& kv) {
    const std::string who = bookNamed(kv), action = get(kv, "action", "state");
    const std::string whose = isOwner(who) ? who + "'s notebook" : "a notebook";
    if (name == "open_notebook") return isOwner(who) ? "put " + whose + " on the desk" : "put the notebooks on the desk";
    if (action == "write") return "wrote in " + whose;
    if (action == "tear") return "tore a page out of " + whose;
    if (action == "open_cover") return "opened the cover of " + whose;
    if (action == "close_cover") return "closed the cover of " + whose;
    return "";
}

// ---------------------------------------------------------------- the desk's day

// A book left open closes when the residents fall asleep (nobody is there) and before a film's first frame.
void closeAll() {
    for (auto* w : books()) if (w->book->open()) w->book->close();
}
void start(TWwdosApp&) { ww::beforeDeskRecord = closeAll; }
void tick(TWwdosApp&) { if (life::asleep()) closeAll(); }

const char* spawn(TWwdosApp& app, const KV& kv) {
    std::string who = lower(get(kv, "who"));
    if (!who.empty() && !isOwner(who)) return "err who= is wib, wob or scramble";
    if (who.empty()) {   // a window put back from its title, a resident's own, or the first book not on the desk
        const std::string t = lower(get(kv, "title"));
        who = t.substr(0, t.find('\''));
        if (!isOwner(who)) who = lower(resident::currentWho().actor);
        for (auto o : kOwners) if (!isOwner(who) && !bookOf(o)) who = o;
        if (!isOwner(who)) who = kOwners[0];
    }
    openWindow(app, who, kv, 0);
    return nullptr;
}
bool matches(TWindow* w) { return dynamic_cast<TNotebookWindow*>(w) != nullptr; }

}  // namespace

WW_DESK_FEATURE(notebook) {
    f.commands = {
        {"notebook", "A notebook of your own, for wib, wob and scramble: write what you like, nobody is asked to read it. action=write as=<you> text= puts one page in it and it is there "
                     "after a restart; read as=<you> (page=, else the last ten) gives your own pages back; tear as=<you> page= takes one out; state (default) counts pages and says who has "
                     "opened the cover (read_by). The desk, the act log and the look commands say that you wrote, never what. On the desk it is a closed book: open_cover as=<you> (page=) shows a page, "
                     "close_cover shuts it. The person can open it too, and you will find that in read_by", false},
        {"open_notebook", "Put a resident's closed notebook on the desk (who=wib|wob|scramble, else all three; optional x, y): its cover shows the name and the number of pages", false},
    };
    f.exec = exec;
    f.says = says;
    f.windowTypes = {{"notebook", spawn, matches, nullptr, kWide, kHigh}};
    f.menu = {{"~N~otebooks", "open_notebook"}};
    f.start = start;
    f.tick = tick;
}
