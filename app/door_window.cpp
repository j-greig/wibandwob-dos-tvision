// A door (docs/garden-and-door.md). Wib & Wob: "a window that opens onto another place in the castle, with that
// room and its sound behind it."
//
// The places are files in places/, read when a door is hung or opened:
//
//   name: the grate                                   on the nameplate, and the ears' who=
//   says: This is where the frogs croak.              one line under the picture
//   art: modules/.../x.txt                            where the picture was copied from
//   live: garden                                      the picture is Niff's garden as it is now
//   move: ' from=19,1 to=19,8 over=1200 every=6400    a mark that crosses the picture in 1200 ms, every 6400;
//                                                     over=day: from six to eighteen o'clock, by the wall clock
//   sound: frogs croak G-2,A-2 every=2600-9000 first=0 for=260 vel=30
//                                                     what it is, a patch (sound/soft.h), notes to pick from,
//                                                     ms between them, before the first, and how long each lasts
//   ---                                               and the picture itself, to the end of the file
#define Uses_TDeskTop
#define Uses_TEvent
#define Uses_TFrame
#define Uses_TKeys
#define Uses_TProgram
#define Uses_TWindow
#include <tvision/tv.h>

#include "desk_clock.h"
#include "command_params.h"
#include "core/files.h"
#include "core/json_utils.h"
#include "describe.h"
#include "desk_feature.h"
#include "garden.h"
#include "resident_senses.h"
#include "row_view.h"
#include "sound/soft.h"
#include "sound/sound_host.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sstream>

namespace {

using KV = std::map<std::string, std::string>;

struct Move { std::string mark; int x0 = 0, y0 = 0, x1 = 0, y1 = 0; double over = 0, every = 0; bool day = false; };
struct Strand {
    std::string what;
    sound::Note note;
    std::vector<int> notes;
    double least = 0, most = 0, first = -1, nextAt = 0;
};
struct Place {
    std::string slug, name, says, art, live;
    std::vector<Move> moves;
    std::vector<Strand> sounds;
    std::vector<std::string> picture;
};

// ---------------------------------------------------------------- the places

std::vector<std::string> placeDirs() {
    std::vector<std::string> dirs;
    if (const char* r = std::getenv("WWDOS_REPO")) if (*r) dirs.push_back(std::string(r) + "/places");
    dirs.push_back("places");
#ifdef WWDOS_SOURCE_DIR
    dirs.push_back(std::string(WWDOS_SOURCE_DIR) + "/places");
#endif
    return dirs;
}

const std::string kExt = ".place";

std::vector<std::string> placeNames() {
    for (const auto& d : placeDirs()) {
        auto names = ww::namesIn(d, kExt);
        if (names.empty()) continue;
        for (auto& n : names) n.resize(n.size() - kExt.size());
        return names;
    }
    return {};
}

// "a b k=v k=v": the bare words in order, and the pairs.
void readWords(const std::string& s, std::vector<std::string>& words, KV& kv) {
    std::istringstream in(s);
    for (std::string w; in >> w;) {
        const size_t eq = w.find('=');
        if (eq == std::string::npos || eq == 0) words.push_back(w);
        else kv[w.substr(0, eq)] = w.substr(eq + 1);
    }
}

bool readMove(const std::string& s, Move& m) {
    std::vector<std::string> words;
    KV kv;
    readWords(s, words, kv);
    if (words.size() != 1 || std::sscanf(kv["from"].c_str(), "%d,%d", &m.x0, &m.y0) != 2 ||
        std::sscanf(kv["to"].c_str(), "%d,%d", &m.x1, &m.y1) != 2) return false;
    m.mark = words[0];
    m.day = kv["over"] == "day";
    m.over = std::atof(kv["over"].c_str());
    m.every = std::max(m.over, std::atof(kv["every"].c_str()));
    return m.day || m.over > 0;
}

bool readSound(const std::string& s, Strand& t) {
    std::vector<std::string> words;
    KV kv;
    readWords(s, words, kv);
    if (words.size() != 3 || !sound::softPatch(words[1], t.note.patch)) return false;
    t.what = words[0];
    std::istringstream notes(words[2]);
    for (std::string n; std::getline(notes, n, ',');) {
        t.notes.push_back(sound::parseNote(n));
        if (t.notes.back() < 0) return false;
    }
    const int got = std::sscanf(kv["every"].c_str(), "%lf-%lf", &t.least, &t.most);
    if (got == 1) t.most = t.least;
    if (kv.count("first")) t.first = std::atof(kv["first"].c_str());
    t.note.durMs = std::atof(kv["for"].c_str());
    t.note.vel = std::max(1, std::min(60, std::atoi(kv["vel"].c_str())));   // a place is never loud
    return got >= 1 && t.least >= 100 && t.most >= t.least && t.note.durMs > 0 && !t.notes.empty();
}

// "" or what is wrong.
std::string readPlace(const std::string& slug, Place& out) {
    const std::string none = "err no place " + ww::clipText(slug) + "; door action=list names them";
    if (slug.empty() || slug.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_") != std::string::npos) return none;
    std::vector<std::string> lines;
    bool found = false;
    for (const auto& d : placeDirs()) if ((found = ww::readLines(d + "/" + slug + kExt, lines))) break;
    if (!found) return none;
    Place p;
    p.slug = p.name = slug;
    size_t i = 0;
    for (; i < lines.size() && lines[i] != "---"; ++i) {
        const std::string& l = lines[i];
        if (l.empty() || l[0] == ';') continue;
        const size_t colon = l.find(": ");
        const std::string key = l.substr(0, colon), value = colon == std::string::npos ? "" : l.substr(colon + 2);
        Move m;
        Strand s;
        if (key == "name") p.name = value;
        else if (key == "says") p.says = value;
        else if (key == "art") p.art = value;
        else if (key == "live" && value == "garden") p.live = value;
        else if (key == "move" && readMove(value, m)) p.moves.push_back(m);
        else if (key == "sound" && readSound(value, s)) p.sounds.push_back(s);
        else return "err places/" + slug + kExt + " line " + std::to_string(i + 1) + " is not understood";
    }
    for (++i; i < lines.size(); ++i) p.picture.push_back(lines[i]);
    out = p;
    return "";
}

// The hour as the courtyard has it; WWDOS_DOOR_HOUR holds it still for tests and pictures.
double hourNow() {
    if (const char* h = std::getenv("WWDOS_DOOR_HOUR")) return std::atof(h);
    const std::time_t t = ww::wallTime();
    const std::tm* l = std::localtime(&t);
    return l->tm_hour + l->tm_min / 60.0 + l->tm_sec / 3600.0;
}

// The whole picture with its marks where they are, ms after the door was opened.
ww::Grid scene(const Place& p, double ms) {
    size_t w = 0;
    for (const auto& l : p.picture) w = std::max(w, ww::cellsOf(l).size());
    ww::Grid g((int)w, (int)p.picture.size());
    for (size_t y = 0; y < p.picture.size(); ++y) g.put(0, (int)y, p.picture[y]);
    for (const auto& m : p.moves) {
        const double f = m.day ? (hourNow() - 6) / 12 : std::fmod(ms, m.every) / m.over;
        if (f < 0 || f >= 1) continue;
        g.put(m.x0 + (int)std::lround(f * (m.x1 - m.x0)), m.y0 + (int)std::lround(f * (m.y1 - m.y0)), m.mark);
    }
    return g;
}

// ---------------------------------------------------------------- the window

// Where a picture longer than the doorway stands now: the look goes along it and back, a cell each 700 ms,
// and rests at both ends.
int look(int picture, int doorway, double ms) {
    const int far = picture - doorway;
    if (far <= 0) return 0;
    const int rest = 6, turn = 2 * (far + rest), at = (int)(ms / 700) % turn;
    return at < far + rest ? std::min(far, std::max(0, at - rest / 2)) : std::max(0, std::min(far, turn - at - rest / 2));
}

std::vector<std::string> wrap(const std::string& text, int w) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string word; in >> word;) {
        if (!out.empty() && (int)(out.back().size() + 1 + word.size()) <= w) out.back() += " " + word;
        else out.push_back(word);
    }
    return out;
}

class TDoorWindow : public TWindow, public ww::Describable {
public:
    TDoorWindow(const TRect& r, const Place& p) : TWindowInit(&TWindow::initFrame), TWindow(r, "a door", wnNoNumber), place(p) {
        options |= ofTileable;
        TRect in = getExtent();
        in.grow(-1, -1);
        insert(view = new ww::TRowView(in));
        refresh();
    }
    void handleEvent(TEvent& ev) override;
    void changeBounds(const TRect& r) override { TWindow::changeBounds(r); refresh(); }
    void sizeLimits(TPoint& min, TPoint& max) override { TWindow::sizeLimits(min, max); min.x = 24; min.y = 10; }
    void shutDown() override { hush(); TWindow::shutDown(); }
    std::string describeState() const override {
        return !isOpen ? "a closed door; the plate says " + place.name
                       : "an open door onto " + place.name + ": " + telling();
    }
    bool describeText(std::vector<std::string>& out) const override { out = behind(); return true; }
    WW_COLOUR_PALETTE_OVERRIDE

    void live();
    void setOpen(bool open);
    void lead(const Place& p);          // the same door, onto another place
    std::string stateJson() const;

    Place place;
    bool isOpen = false;
    std::string id;
private:
    void refresh() { view->show(isOpen ? opened() : closed()); }
    void hush();
    double ms() const { return sound::clockMs() - openedAt; }
    std::string telling() const { return place.live.empty() ? place.says : garden::says(); }
    std::vector<std::string> closed() const;
    std::vector<std::string> opened() const;
    // What a resident reads: the whole picture, not the part in the doorway.
    std::vector<std::string> behind() const {
        if (!isOpen) return view->rows;
        return place.live.empty() ? scene(place, ms()).rows() : garden::rows(36, 13);
    }

    double openedAt = 0;
    sound::SoftVoice voice;
    ww::TRowView* view;
};

std::vector<TDoorWindow*> doors(TWwdosApp&);

std::vector<std::string> TDoorWindow::closed() const {
    const int w = view->size.x, h = view->size.y;
    ww::Grid g(w, h);
    auto bar = [](int n, const char* c) { std::string s; for (int i = 0; i < n; ++i) s += c; return s; };
    const std::string plate = ww::cellsOf(place.name).size() > (size_t)(w - 10) ? place.slug : place.name;
    const int inner = std::max(16, (int)ww::cellsOf(plate).size() + 6), x = (w - inner - 2) / 2, sill = h - 2;
    g.put(x, 0, "╔" + bar(inner, "═") + "╗");
    for (int y = 1; y < sill; ++y) { g.put(x, y, "║"); g.put(x + inner + 1, y, "║"); }
    g.put(0, sill, bar(w, "─"));
    g.put(x, sill, "╨");
    g.put(x + inner + 1, sill, "╨");
    const int n = (int)ww::cellsOf(plate).size();
    if (sill > 5) {
        g.centre(2, "┌" + bar(n + 2, "─") + "┐");
        g.centre(3, "│ " + plate + " │");
        g.centre(4, "└" + bar(n + 2, "─") + "┘");
    } else g.centre(2, plate);
    g.put(x + inner - 1, std::min(sill - 1, sill / 2 + 2), "o");
    g.centre(h - 1, w > 34 ? "Enter opens it   ← → another door" : "Enter opens it");
    return g.rows();
}

std::vector<std::string> TDoorWindow::opened() const {
    const int w = view->size.x, h = view->size.y;
    if (!place.live.empty()) return garden::rows(w, h);
    ww::Grid g(w, h);
    const auto words = wrap(place.says, w - 2);
    const int room = std::max(1, h - (int)words.size() - (h > 12 ? 1 : 0));
    const ww::Grid s = scene(place, ms());
    const int x0 = std::max(0, (w - s.w) / 2), y0 = std::max(0, (room - s.h) / 2);
    const int fromX = look(s.w, w, ms()), fromY = look(s.h, room, ms());
    for (int y = 0; y < room && y0 + y < room && fromY + y < s.h; ++y)
        for (int x = 0; x0 + x < w && fromX + x < s.w; ++x)
            g.cells[(size_t)(y0 + y)][(size_t)(x0 + x)] = s.cells[(size_t)(fromY + y)][(size_t)(fromX + x)];
    for (size_t i = 0; i < words.size(); ++i) g.centre(h - (int)words.size() + (int)i, words[i]);
    return g.rows();
}

void TDoorWindow::hush() {
    voice.stop();
    if (isOpen && !place.live.empty()) garden::leave(id);
}

void TDoorWindow::setOpen(bool open) {
    if (open == isOpen) return;
    hush();
    isOpen = open;
    if (open) {
        openedAt = sound::clockMs();
        voice.begin(id);
        // One sound is there as the door opens; the others come in their own time.
        for (auto& s : place.sounds)
            s.nextAt = openedAt + (s.first >= 0 ? s.first : &s == &place.sounds.front() ? 0 : sound::chance() * s.most);
        if (!place.live.empty()) garden::show(id);
    }
    delete[] title;
    title = newStr(open ? place.name.c_str() : "a door");
    if (frame) frame->drawView();
    refresh();
}

void TDoorWindow::lead(const Place& p) {
    const bool was = isOpen;
    setOpen(false);
    place = p;
    setOpen(was);
    refresh();
}

void TDoorWindow::live() {
    if (!isOpen) return;
    const double now = sound::clockMs();
    for (auto& s : place.sounds) {
        if (now < s.nextAt) continue;
        s.note.midi = s.notes[(size_t)(sound::chance() * s.notes.size())];
        voice.at(now, s.note, place.name, s.what);
        s.nextAt += s.least + sound::chance() * (s.most - s.least);
        if (s.nextAt < now) s.nextAt = now + s.least;      // the desk was stopped for a while
    }
    voice.tick(now);
    refresh();
}

std::string inQuotes(const std::string& s) { return "\"" + json_escape(s) + "\""; }
std::string soundsJson(const Place& p) {
    std::string out;
    for (const auto& s : p.sounds) if (out.find(inQuotes(s.what)) == std::string::npos) out += (out.empty() ? "" : ",") + inQuotes(s.what);
    return "[" + (p.live.empty() ? out : inQuotes("hum")) + "]";
}

std::string TDoorWindow::stateJson() const {
    std::string out = "{\"ok\":true,\"id\":" + inQuotes(id) + ",\"open\":" + (isOpen ? "true" : "false") + ",\"place\":" +
                      inQuotes(place.slug) + ",\"name\":" + inQuotes(place.name) + ",\"says\":" + inQuotes(describeState());
    if (!isOpen) return out + "}";
    out += ",\"sounds\":" + soundsJson(place) + ",\"art\":" + inQuotes(place.art) + ",\"picture\":[";
    const auto rows = behind();
    for (size_t i = 0; i < rows.size(); ++i) out += (i ? "," : "") + inQuotes(rows[i]);
    out += "]";
    if (!place.live.empty()) out += ",\"garden\":" + garden::stateJson();
    return out + "}";
}

// ---------------------------------------------------------------- at the desk

TWwdosApp* g_app = nullptr;

void TDoorWindow::handleEvent(TEvent& ev) {
    if (ev.what == evKeyDown) {
        const ushort k = ev.keyDown.keyCode;
        std::string act;
        if (k == kbEnter || ev.keyDown.charScan.charCode == ' ') act = isOpen ? "action=close" : "action=open";
        else if (k == kbLeft || k == kbRight) {
            const auto names = placeNames();
            const size_t n = names.size(), at = (size_t)(std::find(names.begin(), names.end(), place.slug) - names.begin());
            if (n) act = "action=to place=" + names[(at + (k == kbRight ? 1 : n - 1)) % n];
        }
        if (!act.empty()) {
            clearEvent(ev);
            ww::featureRunAs(*g_app, "door " + act + " id=" + id, resident::eventWho());
            return;
        }
    }
    TWindow::handleEvent(ev);
    // The first click on a door behind another window only brings it to the front.
    if (ev.what == evMouseDown) {
        TRect in = getExtent();
        in.grow(-1, -1);
        const bool here = in.contains(makeLocal(ev.mouse.where));
        clearEvent(ev);
        if (here) ww::featureRunAs(*g_app, std::string("door action=") + (isOpen ? "close" : "open") + " id=" + id, resident::eventWho());
    }
}

// ---------------------------------------------------------------- commands

std::vector<TDoorWindow*> doors(TWwdosApp&) {              // front first
    std::vector<TDoorWindow*> out;
    TView* first = TProgram::deskTop ? TProgram::deskTop->first() : nullptr;
    if (TView* v = first) do {
        if (auto* d = dynamic_cast<TDoorWindow*>(v)) out.push_back(d);
        v = v->next;
    } while (v != first);
    return out;
}

const int kW = 52, kH = 19;   // the widest picture whole, on a screen of 24 rows

// The new door's window, or nullptr and why.
TDoorWindow* hang(TWwdosApp& app, const KV& kv, std::string& err) {
    const Params p(kv);
    Place place;
    if (!(err = readPlace(p.str("place", "castle"), place)).empty()) return nullptr;
    const TRect d = TProgram::deskTop->getExtent();
    const int w = std::max(24, p.num("w", kW)), h = std::max(10, p.num("h", std::min(kH, (int)d.b.y)));
    const int x = p.num("x", std::max(0, (d.b.x - w) / 2)), y = p.num("y", std::max(0, (d.b.y - h) / 2));
    auto* door = new TDoorWindow(TRect(x, y, x + w, y + h), place);
    door->id = ww::deskInsert(app, door);
    if (p.on("open")) door->setOpen(true);
    return door;
}

std::string list() {
    std::string out;
    for (const auto& slug : placeNames()) {
        Place p;
        const std::string err = readPlace(slug, p);
        out += std::string(out.empty() ? "" : ",") + "{\"place\":" + inQuotes(slug);
        out += err.empty() ? ",\"name\":" + inQuotes(p.name) + ",\"says\":" + inQuotes(p.says) + ",\"sounds\":" + soundsJson(p) + ",\"art\":" + inQuotes(p.art) + "}"
                           : ",\"error\":" + inQuotes(err) + "}";
    }
    return "{\"ok\":true,\"places\":[" + out + "]}";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    std::string err;
    if (name == "open_door") {
        TDoorWindow* d = hang(app, kv, err);
        return d ? "{\"ok\":true,\"id\":" + inQuotes(d->id) + "}" : err;
    }
    const std::string action = p.str("action", "state");
    if (action == "list") return list();
    if (action != "state" && action != "open" && action != "close" && action != "to") return "err action is state, open, close, to or list";
    if (action == "to" && !p.has("place")) return "err door action=to needs place=";
    Place to;
    if (action != "state" && p.has("place") && !(err = readPlace(p.str("place"), to)).empty()) return err;

    const auto all = doors(app);
    TDoorWindow* d = nullptr;
    for (auto* one : all) if (!d && (!p.has("id") || one->id == p.str("id"))) d = one;
    if (!d) {
        if (p.has("id")) return "err no door " + ww::clipText(p.str("id"));
        if (action == "state") return "{\"ok\":true,\"id\":\"\",\"open\":false,\"says\":\"there is no door on the desk; open_door place= hangs one\"}";
        if (action == "close") return "err there is no door on the desk";
        KV at;
        if (p.has("place")) at["place"] = p.str("place");
        if (!(d = hang(app, at, err))) return err;
    } else if (action != "state" && action != "close" && p.has("place") && to.slug != d->place.slug) d->lead(to);
    if (action == "open") d->setOpen(true);
    if (action == "close") d->setOpen(false);
    return d->stateJson();
}

std::string says(const std::string& name, const KV& kv) {
    const Params p(kv);
    const std::string action = p.str("action", "state"), place = ww::clipText(p.str("place"), 24);
    if (name == "door" && (action == "state" || action == "list")) return "";
    return name + (name == "door" ? " action=" + ww::clipText(action, 12) : "") + (place.empty() ? "" : " place=" + place);
}

const char* spawn(TWwdosApp& app, const KV& kv) {
    std::string err;
    return hang(app, kv, err) ? nullptr : "err no such place";
}
bool matches(TWindow* w) { return dynamic_cast<TDoorWindow*>(w) != nullptr; }

}  // namespace

WW_DESK_FEATURE(door) {
    f.commands = {
        {"open_door", "Hang a door on the desk, closed: place= (door action=list names them; default castle), open=1 to open it at once, optional x, y, w, h", false},
        {"door", "A door onto another place. action=state (what is behind it when it is open: picture, name, sounds; hear window=<id> gives the sound), open, close, "
                 "to place= (it leads somewhere else), list (the places). id= picks one of several doors, else the front one; open and to hang a door when there is none", false},
    };
    f.exec = exec;
    f.says = says;
    // The slug "door" is taken by the residents' list of who came in (life::isDoorWindow).
    f.windowTypes = {{"castle_door", spawn, matches, nullptr, kW, kH}};
    f.menu = {{"A ~d~oor", "open_door"}};
    f.start = [](TWwdosApp& app) { g_app = &app; };
    f.tick = [](TWwdosApp& app) { for (auto* d : doors(app)) d->live(); };
}
