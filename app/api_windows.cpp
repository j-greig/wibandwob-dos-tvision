// The api_* functions about any window, by id: what is open, where it is, its title, colour and text.
// command_registry.cpp and api_ipc.cpp declare them.

#define Uses_TFrame
#define Uses_TScrollBar
#include "wwdos_app.h"
#include "screen_text.h"
#include "command_params.h"

#include "core/json_utils.h"
#include "describe.h"
#include "desk_mosh.h"
#include "desk_shadow.h"
#include "dream.h"
#include "ega_theme.h"
#include "readable.h"
#include "figlet_text_view.h"
#include "pan_mode.h"
#include "text_editor_view.h"
#include "transparent_text_view.h"
#include "tvterm_view.h"
#include "window_type_registry.h"
#include "windows/frame_animation_window.h"

#include <fstream>
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <typeinfo>

// --- Ids ---

std::string TWwdosApp::idOf(TWindow* w) const
{
    auto it = winToId.find(w);
    return it == winToId.end() ? std::string() : it->second;
}

std::string TWwdosApp::assignId(TWindow* w)
{
    std::string id = "w" + std::to_string(apiIdCounter++);
    winToId[w] = id;
    idToWin[id] = w;
    return id;
}

static bool g_shadowless = false;     // window_shadow id=all on=0: every window that opens has none

std::string TWwdosApp::registerWindow(TWindow* w, bool emit_event)
{
    if (!w) return std::string();
    lastRegisteredWindowId_ = idOf(w);
    if (!lastRegisteredWindowId_.empty()) return lastRegisteredWindowId_;
    lastRegisteredWindowId_ = assignId(w);
    ww::forgetWindow(w);  // a new window never inherits a closed one's colour
    if (g_shadowless) w->setState(sfShadow, False);
    if (emit_event) publishWindowEvent("state_changed", lastRegisteredWindowId_);
    return lastRegisteredWindowId_;
}

void TWwdosApp::forgetWindow(TWindow* w)
{
    ww::forgetWindow(w);
    idToWin.erase(idOf(w));
    winToId.erase(w);
}

void TWwdosApp::forgetClosedWindows()
{
    const std::vector<TWindow*> open = ww::deskWindows();
    std::vector<TWindow*> closed;
    for (const auto& known : winToId)
        if (std::find(open.begin(), open.end(), known.first) == open.end()) closed.push_back(known.first);
    for (TWindow* w : closed) forgetWindow(w);
}

// Closed windows lose their ids first, so the pointer returned is a live window. Windows nobody
// registered (dialogs) get theirs here, without an event.
TWindow* TWwdosApp::findWindowById(const std::string& id)
{
    forgetClosedWindows();
    for (TWindow* w : ww::deskWindows())
        if (!winToId.count(w)) assignId(w);
    auto it = idToWin.find(id);
    return it == idToWin.end() ? nullptr : it->second;
}

void TWwdosApp::publishWindowEvent(const char* type, const std::string& id)
{
    if (ipcServer) ipcServer->publish_event(type, "{\"id\":\"" + id + "\"}");
}

std::string api_take_last_registered_window_id(TWwdosApp& app)
{
    std::string out;
    out.swap(app.lastRegisteredWindowId_);
    return out;
}

const char* windowTypeName(TWindow* w)
{
    if (deskmosh::isShard(w)) return "mosh_shard";
    const auto& specs = all_window_type_specs();
    for (const auto& spec : specs)
        if (spec.is(w)) return spec.type;
    return specs.empty() ? "test_pattern" : specs.front().type;   // the first entry stands for a type of its own
}

// --- What is open ---

std::string api_get_state(TWwdosApp& app)
{
    app.forgetClosedWindows();
    const TPoint camera = pan::offset();

    std::ostringstream json;
    json << "{\"theme_variant\":\"" << (dream::on() ? "dream" : ww::themeName(ww::theme())) << "\",\"windows\":[";
    int z = 0;
    for (TWindow* w : ww::deskWindows()) {   // front to back
        const std::string id = app.registerWindow(w, false);
        // A terminal window's shown title comes from getTitle() (fixed title or program title).
        const char* title = w->title;
        if (auto* tw = dynamic_cast<TWibWobTerminalWindow*>(w)) title = tw->getTitle(0);
        json << (z ? "," : "") << "{\"id\":\"" << id << "\",\"type\":\"" << windowTypeName(w)
             << "\",\"x\":" << w->origin.x << ",\"y\":" << w->origin.y
             << ",\"world_x\":" << (w->origin.x + camera.x) << ",\"world_y\":" << (w->origin.y + camera.y)
             << ",\"w\":" << w->size.x << ",\"h\":" << w->size.y << ",\"z\":" << z
             << ",\"focused\":" << (w == app.deskTop->current ? "true" : "false")
             << ",\"title\":\"" << json_escape(title ? title : "") << "\"";
        // The file behind a window: another desk needs it to open the same one.
        std::string path;
        if (auto* text = dynamic_cast<TTransparentTextWindow*>(w)) path = text->getFilePath();
        else if (auto* player = dynamic_cast<TFrameAnimationWindow*>(w)) path = player->getFilePath();
        if (!path.empty()) json << ",\"path\":\"" << json_escape(path) << "\"";
        const ww::WinColour colour = ww::windowColour(w);
        if (colour.bg >= 0) json << ",\"colour\":\"" << ww::wordOf(colour.bg) << "\"";
        if (colour.ink >= 0) json << ",\"ink\":" << colour.ink;
        json << "}";
        ++z;
    }
    // y counts from the row under the menu bar: a window's row on the screen is desk_row + y.
    json << "],\"desk_row\":" << app.deskTop->origin.y << ",\"pan\":{\"x\":" << camera.x << ",\"y\":" << camera.y << "},\"chat_log\":[";
    bool first = true;
    for (const auto& entry : app.chatLog_) {
        json << (first ? "" : ",") << "{\"seq\":" << entry.seq << ",\"sender\":\"" << json_escape(entry.sender)
             << "\",\"text\":\"" << json_escape(entry.text) << "\"}";
        first = false;
    }
    json << "]}";
    return json.str();
}

// The lines a window's model holds, for checking what input produced.
std::string api_window_text(TWwdosApp& app, const std::string& id)
{
    TWindow* w = app.findWindowById(id);
    if (!w) return "err window not found";
    std::string state, cls;
    std::vector<std::string> lines;
    bool model = false;
    if (!ww::describeWindow(w, state, lines, model, cls) || !model)
        return "err no text in this window's model (its cells are its text: look_read)";
    std::string out = "{\"id\":\"" + id + "\",\"type\":\"" + windowTypeName(w) + "\",\"lines\":[";
    for (size_t i = 0; i < lines.size(); ++i) out += (i ? ",\"" : "\"") + json_escape(lines[i]) + "\"";
    return out + "]}";
}

// --- Place and order ---

static const char* const kNoWindow = "{\"error\":\"Window not found\"}";
static const char* const kDone = "{\"success\":true}";

// locate() clamps to TWindow's 16x6 minimum. Windows smaller than that (cursor
// sprites, shape-layout pixels) keep their exact size by bypassing the clamp.
static void relocateExact(TWindow* w, TRect r) {
    TPoint mn, mx;
    w->sizeLimits(mn, mx);
    TPoint sz = r.b - r.a;
    // Larger than the desk is allowed too: the desk is a viewport (docs/pan-mode.md).
    if (sz.x >= mn.x && sz.y >= mn.y && sz.x <= mx.x && sz.y <= mx.y) { w->locate(r); return; }
    if (sz.x < 1 || sz.y < 1) return;
    bool vis = (w->state & sfVisible) != 0;
    if (vis) w->hide();
    TRect rr = r;
    w->changeBounds(rr);
    api_whole_line(w);
    if (vis) w->show();
}

std::string api_move_window(TWwdosApp& app, const std::string& id, int x, int y)
{
    TWindow* w = app.findWindowById(id);
    if (!w) return kNoWindow;
    ww::stopGlide(w);          // or the glide puts it back at its next step
    relocateExact(w, TRect(x, y, x + w->size.x, y + w->size.y));
    app.publishWindowEvent("state_changed", id);
    return kDone;
}

std::string api_resize_window(TWwdosApp& app, const std::string& id, int width, int height)
{
    TWindow* w = app.findWindowById(id);
    if (!w) return kNoWindow;
    ww::stopGlide(w);
    const TPoint at = w->origin;
    relocateExact(w, TRect(at.x, at.y, at.x + width, at.y + height));
    app.publishWindowEvent("state_changed", id);
    return kDone;
}

std::string api_resize_window(TWwdosApp& app, const Params& p)
{
    TWindow* w = app.findWindowById(p.str("id"));
    return w ? api_resize_window(app, p.str("id"), p.wide(w->size.x), p.high(w->size.y)) : kNoWindow;
}

std::string api_move_window(TWwdosApp& app, const Params& p)
{
    const std::string id = p.str("id"), moved = api_move_window(app, id, p.num("x"), p.num("y"));
    return moved == kDone && p.sized() ? api_resize_window(app, p) : moved;
}

// Scrolls any window that has a vertical scroll bar. Lines count from 1; to= wins over by=; neither only reads.
std::string api_scroll_window(TWwdosApp& app, const std::string& id, const std::string& to, const std::string& by)
{
    TWindow* w = app.findWindowById(id);
    if (!w) return kNoWindow;

    TScrollBar* bar = nullptr;
    w->forEach([](TView* v, void* found) {
        auto* b = dynamic_cast<TScrollBar*>(v);
        if (b && b->size.x == 1) *static_cast<TScrollBar**>(found) = b;
    }, &bar);
    if (!bar) return "{\"error\":\"Window has no vertical scroll bar\"}";

    auto number = [](const std::string& s) { char* end; std::strtol(s.c_str(), &end, 10); return *end == 0; };
    if (!to.empty() && to != "end" && to != "start" && !number(to)) return "err to is a line, from 1, or start or end";
    if (!by.empty() && !number(by)) return "err by is a number of lines, below 0 for up";
    if (to == "end") bar->setValue(bar->maxVal);
    else if (to == "start") bar->setValue(bar->minVal);
    else if (!to.empty()) bar->setValue(bar->minVal + std::atoi(to.c_str()) - 1);
    else if (!by.empty()) bar->setValue(bar->value + std::atoi(by.c_str()));
    return "{\"success\":true,\"line\":" + std::to_string(bar->value - bar->minVal + 1) +
           ",\"last\":" + std::to_string(bar->maxVal - bar->minVal + 1) + "}";
}

std::string api_raise_window(TWwdosApp& app, const std::string& id)
{
    TWindow* w = app.findWindowById(id);
    if (!w) return kNoWindow;
    w->select();   // to the front, with the focus
    return kDone;
}
std::string api_focus_window(TWwdosApp& app, const std::string& id) { return api_raise_window(app, id); }

std::string api_lower_window(TWwdosApp& app, const std::string& id)
{
    TWindow* w = app.findWindowById(id);
    if (!w) return kNoWindow;
    if (app.deskTop->background) w->putInFrontOf(app.deskTop->background);
    return kDone;
}

extern TView* TheTopView;   // the dialog or menu being answered (tgroup.cpp), nullptr when there is none

namespace ww {
namespace {
std::vector<TWindow*> g_closed;   // off the desk, not taken apart yet

bool onDesk(TWindow* w)
{
    const std::vector<TWindow*> all = deskWindows();
    return std::find(all.begin(), all.end(), w) != all.end();
}
}  // namespace

void closeWindow(TWindow* w, bool final)
{
    if (!TheTopView) {
        w->close();
        if (final && onDesk(w)) {   // it refused (valid(cmClose) failed)
            TProgram::deskTop->remove(w);
            TObject::destroy(w);
        }
        return;
    }
    if (!w->valid(cmClose) && !final) return;
    TProgram::deskTop->remove(w);
    g_closed.push_back(w);
    for (TView* v = TheTopView; v; v = v->owner)
        if (v == w) {   // the question stood in the window itself, where nobody can answer it now
            TEvent esc = {};
            esc.what = evKeyDown;
            esc.keyDown.keyCode = kbEsc;
            TProgram::application->putEvent(esc);
            break;
        }
}

void takeApartClosed()
{
    if (TheTopView) return;
    for (; !g_closed.empty(); g_closed.pop_back()) {
        TWindow* w = g_closed.back();
        if (TProgram::deskTop->current == w) {   // the dialog gave the focus back to the window it had it from
            TProgram::deskTop->current = nullptr;
            TProgram::deskTop->resetCurrent();
        }
        TObject::destroy(w);
    }
}
}  // namespace ww

std::string api_close_window(TWwdosApp& app, const std::string& id)
{
    TWindow* w = app.findWindowById(id);
    if (!w) return kNoWindow;
    ww::closeWindow(w, true);   // a caller's close is final
    app.forgetWindow(w);
    app.publishWindowEvent("window_closed", id);
    app.publishWindowEvent("state_changed", id);
    return kDone;
}

void api_cascade(TWwdosApp& app) { app.cascade(); }
void api_tile(TWwdosApp& app) { app.tile(); }
void api_close_all(TWwdosApp& app) { app.closeAll(); }
std::string api_screenshot(TWwdosApp& app, const std::string& path)
{
    if (!path.empty()) {
        const bool coloured = path.size() > 4 && path.compare(path.size() - 4, 4, ".ans") == 0;
        std::ofstream out(path);
        out << (coloured ? ww::screenAnsi() : ww::screenText());
        out.close();
        return out ? "ok saved " + path : "err cannot write " + path;
    }
    const std::string saved = app.takeScreenshot(false);
    return saved.empty() ? "err logs/screenshots cannot be written" : "ok saved" + saved;
}
void api_set_pattern_mode(TWwdosApp&, const std::string& mode) { USE_CONTINUOUS_PATTERN = mode == "continuous"; }

// --- Looks ---

std::string api_window_shadow(TWwdosApp& app, const std::string& id, bool on, bool deskOnly)
{
    if (deskOnly) on = false;                  // Turbo Vision's own is off: desk_shadow.cpp draws it
    if (id == "all") {
        g_shadowless = !on;
        for (TWindow* w : ww::deskWindows()) w->setState(sfShadow, on);
        ww::deskShadow(nullptr, deskOnly);
        TProgram::deskTop->redraw();
        return "ok";
    }
    TWindow* w = app.findWindowById(id);
    if (!w) return "err window not found";
    w->setState(sfShadow, on);
    ww::deskShadow(w, deskOnly);
    w->owner->drawView();   // the desk under the shadow
    return "ok";
}

namespace {

// A frame that looks as it was told, in front or behind. Everything else about it is TFrame's.
class TSetFrame : public TFrame {
public:
    explicit TSetFrame(const TRect& r) : TFrame(r) {}
    static const int kNameWidth = 13;                     // ten columns for the icons, and three letters
    enum Lines { Auto, Single, Double, None } lines = Auto;
    int ink = -1, titleInk = -1, paper = -1;
    bool icons = true;

    void draw() override {
        auto* w = (TWindow*) owner;
        if (lines == None) {                              // its paper alone: the window goes to its edge
            TDrawBuffer b;
            b.moveChar(0, ' ', getColor(state & sfActive ? 3 : 1), size.x);
            writeLine(0, 0, size.x, size.y, b);
            return;
        }
        const ushort was = state;
        const uchar flags = w->flags;
        if (lines == Double) state |= sfActive;
        if (lines == Single) state &= ~sfActive;
        const char* title = w->title;
        if (size.x < kNameWidth) w->title = nullptr;      // TFrame would leave a hole where no letter fits
        if (!icons || !(was & sfActive)) w->flags &= ~(wfClose | wfZoom | wfGrow);   // the icons are the front window's
        TFrame::draw();
        w->title = title;
        w->flags = flags;
        state = was;
        if (!icons) wholeTitle(w);
    }
    // TFrame keeps ten columns for the icons, so a small window loses the end of its title.
    void wholeTitle(TWindow* w) {
        const int room = size.x - 4;
        const char* title = w->getTitle(room);
        if (!title || room < 1 || strwidth(title) <= size.x - 10) return;
        const int wide = std::min(room, (int)strwidth(title)), at = (size.x - wide - 2) / 2;
        TDrawBuffer b;
        b.moveChar(0, ' ', getColor(state & sfActive ? 4 : 2), wide + 2);
        b.moveStr(1, title, getColor(state & sfActive ? 4 : 2), wide);
        writeBuf(at, 0, wide + 2, 1, b);
    }
    TColorAttr mapColor(uchar index) noexcept override {
        TColorAttr a = TFrame::mapColor(index);
        const int n = index == 2 || index == 4 ? titleInk : ink;
        if (paper >= 0) { a.setBackground(ww::egaRGB(paper)); a.setForeground(ww::egaRGB(ww::plainInk(paper))); }
        if (n >= 0) a.setForeground(ww::egaRGB(n));
        return a;
    }
};

// "" or what is wrong; "auto" is -1.
bool readInk(const Params& p, const char* key, int& ink)
{
    if (!p.has(key)) return true;
    const std::string s = p.str(key);
    if (s == "auto") { ink = -1; return true; }
    if (s.empty() || s.size() > 2 || s.find_first_not_of("0123456789") != std::string::npos || std::stoi(s) > 15) return false;
    ink = std::stoi(s);
    return true;
}

}  // namespace

static TSetFrame* setFrame(TWindow* w)      // its frame as one that can be told how to look, or nullptr when it draws one of its own
{
    if (auto* f = dynamic_cast<TSetFrame*>(w->frame)) return f;
    if (!w->frame || typeid(*w->frame) != typeid(TFrame)) return nullptr;
    auto* f = new TSetFrame(w->frame->getBounds());
    f->state |= w->frame->state & sfActive;
    w->destroy(w->frame);
    w->frame = f;
    w->insertBefore(f, nullptr);      // behind everything in the window, where TWindow puts it
    return f;
}

void api_whole_line(TWindow* w) { if (w->size.x < TSetFrame::kNameWidth) setFrame(w); }

bool api_frame_paper(TWindow* w, int paper)
{
    auto* f = paper >= 0 ? setFrame(w) : dynamic_cast<TSetFrame*>(w->frame);
    if (f) f->paper = paper;
    return f || paper < 0;
}

std::string api_window_frame(TWwdosApp& app, const Params& p)
{
    TWindow* w = app.findWindowById(p.str("id"));
    if (!w) return "err window not found";
    auto* f = dynamic_cast<TSetFrame*>(w->frame);
    int ink = f ? f->ink : -1, titleInk = f ? f->titleInk : -1;
    const std::string lines = p.str("lines");
    if (!lines.empty() && lines != "double" && lines != "single" && lines != "none" && lines != "auto") return "err lines is double, single, none or auto";
    if (!readInk(p, "ink", ink) || !readInk(p, "title_ink", titleInk)) return "err ink and title_ink are 0 to 15, or auto";
    if (!f && !(f = setFrame(w))) return "err this window draws a frame of its own";
    f->ink = ink;
    f->titleInk = titleInk;
    if (!lines.empty()) f->lines = lines == "double" ? TSetFrame::Double : lines == "single" ? TSetFrame::Single : lines == "none" ? TSetFrame::None : TSetFrame::Auto;
    if (p.has("icons")) f->icons = p.on("icons");
    ww::redrawDeep(w);
    return "ok";
}

std::string api_window_title(TWwdosApp& app, const std::string& id, const std::string& title)
{
    TWindow* w = app.findWindowById(id);
    if (!w) return "err window not found";
    // A terminal window owns its title buffer; give it a fixed title instead.
    if (auto* tw = dynamic_cast<TWibWobTerminalWindow*>(w)) {
        tw->setFixedTitle(title);
        return "ok";
    }
    delete[] (char*) w->title;
    w->title = ww::blank(title) ? nullptr : newStr(title);
    if (w->frame) w->frame->drawView();
    return "ok";
}

// Per-window colour: colour = blue|cyan|grey|black|magenta|red|green|brown (or
// "default" to clear), ink = 0-15. Primer, text, figlet and editor windows take both
// (frame family + content). Other windows take blue|cyan|grey as their frame palette.
std::string api_window_colour(TWwdosApp& app, const std::string& id,
                              const std::string& colour, const std::string& ink) {
    TWindow* w = app.findWindowById(id);
    if (!w) return "err window not found";
    ww::WinColour c = ww::windowColour(w);
    if (colour == "default" || colour == "none") {
        c = ww::WinColour{};
    } else if (!colour.empty()) {
        const int bg = ww::colourOf(colour);
        if (bg < 0) return "err unknown colour (blue|cyan|grey|black|magenta|red|green|brown|dark grey|light blue|light green|light cyan|light red|pink|yellow|white, or 0-15)";
        if (ink.empty() && c.bg > 7 && c.ink == ww::plainInk(c.bg)) c.ink = -1;      // the ink that came with a bright colour goes with it
        c.bg = bg;
    }
    if (!ink.empty()) {
        c.ink = ww::colourOf(ink);
        if (c.ink < 0) return "err ink must be 0-15 or a colour's name";
    }
    bool rich = dynamic_cast<TFrameAnimationWindow*>(w) || dynamic_cast<TFigletTextWindow*>(w)
             || dynamic_cast<TTransparentTextWindow*>(w) || dynamic_cast<TTextEditorWindow*>(w)
             || dynamic_cast<ww::AnyColour*>(w);
    if (c.bg > 7 && c.ink < 0) c.ink = ww::plainInk(c.bg);
    if (!rich) w->palette = c.bg == 3 ? wpCyanWindow : c.bg == 7 ? wpGrayWindow : wpBlueWindow;
    // The palettes know eight papers for a coloured window, and three for one with a picture of its own: the frame is told the rest.
    const bool told = c.bg > 7 || (!rich && c.bg >= 0 && c.bg != 1 && c.bg != 3 && c.bg != 7);
    if (!api_frame_paper(w, told ? c.bg : -1) && !rich) return "err this window draws a frame of its own, and takes blue|cyan|grey only";
    ww::setWindowColour(w, c);
    ww::redrawDeep(w);
    return "ok";
}
