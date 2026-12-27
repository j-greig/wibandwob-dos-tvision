// A world of land/ playing in a window (docs/land.md): the window gives it a clock, a camera to turn by hand and commands.
// land_state says who can be seen and what would spoil the picture; land_check looks through the whole film.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TKeys
#define Uses_TText
#include "art_view.h"
#include "command_params.h"
#include "core/json_utils.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "land/place.h"
#include "sound/soft.h"
#include "sound/sound_host.h"
#include "speak.h"

#include <cstring>
#include <sstream>

namespace {

using KV = std::map<std::string, std::string>;
using land::V;

const char* const kSame = " id type actor source name x y w h width height ";     // what any of these may be given besides its own

float number(const KV& kv, const char* k, float d) { auto i = kv.find(k); return i == kv.end() || i->second.empty() ? d : (float)std::atof(i->second.c_str()); }
std::string to1(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }
std::string to2(double v) { char b[32]; std::snprintf(b, sizeof b, "%.2f", v); return b; }
const std::string* textOf(const std::string& name) { for (const auto& w : land::worlds()) if (w.first == name) return &w.second; return nullptr; }

class TLandView : public TArtView {
public:
    explicit TLandView(const TRect& r) : TArtView(r, "land", 40) {
        begin("hill", *textOf("hill"));
        eventMask |= evMouse;
    }

    std::string begin(const std::string& called, std::string text) {
        std::string lines;
        const bool whole = text.find('\n') != std::string::npos;        // it has lines of its own, so | is a sign like any other
        for (size_t i = 0; i < text.size(); ++i) {                      // on a command line, | ends a line and \| is the sign
            if (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == '|' && !whole) { lines += '|'; ++i; }
            else lines += text[i] == '|' && !whole ? '\n' : text[i];
        }
        text = lines;
        auto p = std::make_unique<land::Place>();
        p->load(text);
        if (!p->moans.empty()) return "err line " + std::to_string(p->moans[0].line) + ": " + p->moans[0].what;
        place = std::move(p);
        name = called;
        at = 0;
        held = seen = false;
        looks = 0;
        view = -1; visits.clear(); found = 0;
        owed = lift = 0;
        soft.stop();
        display.clear();
        return "";
    }

    void draw() override {
        const auto t0 = std::chrono::steady_clock::now();
        const land::Shot s = shot();
        const land::Look here {live, looks, since, seen, view >= 0 ? line : -1};
        picture = place->frame(at, std::max(1, size.x), std::max(1, size.y), held ? &s : nullptr, display, &here);
        cost = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::vector<TScreenCell> row((size_t)std::max(1, size.x));
        for (int y = 0; y < size.y; ++y) {
            for (int x = 0; x < size.x; ++x) {
                const land::Cell& c = picture.cells[(size_t)y * size.x + x];
                row[x] = TScreenCell {};
                TText::drawStr(TSpan<TScreenCell>(&row[x], 1), 0, letter(c.ch), 0, TColorAttr(TColorRGB(c.ink), TColorRGB(c.paper)));
            }
            writeLine(0, y, size.x, 1, row.data());
        }
    }

    // The camera by hand goes round what was in the middle of the picture when it was taken.
    void take() {
        if (held) return;
        const land::Eye e = place->camera(at, std::max(1, size.x), std::max(1, size.y));
        const float off = land::size(e.look - e.at);
        far = off < 4 ? 16 : std::min(2000.f, off);                          // round what the shot looks at
        lens = 2 * std::atan(size.x / 2.f / e.fx) / land::kTurn;
        middle = place->onTheSpot() ? e.at : e.at + e.ahead * far;          // on the spot, the middle is one's own head
        yaw = std::atan2(e.ahead.x, e.ahead.z) / land::kTurn;
        pitch = std::asin(land::clamp(-e.ahead.y, -1, 1)) / land::kTurn;
        held = true;
    }
    void turn(float right, float up) {
        take();
        turned = live;
        if (place->onTheSpot()) { owed -= right * 1.6f; lift -= up; return; }          // a head turns there, it is not there at once; right is right
        yaw += right; pitch = std::max(-30.f, std::min(88.f, pitch + up)); }
    void near(float k) { take(); far = std::max(3.f, std::min(2000.f, far * k)); }
    land::Shot shot() const {
        land::Shot s;
        const float a = yaw * land::kTurn, b = pitch * land::kTurn;
        const V way {std::sin(a) * std::cos(b), -std::sin(b), std::cos(a) * std::cos(b)};
        s.look = middle;
        s.eye = middle - way * far;
        if (place->onTheSpot()) { s.eye = middle; s.look = middle + way; }
        s.lens = lens;
        s.drift = 0;
        return s;
    }
    // Close to a view they are drawn to it, once they stop turning, and somebody says what is to be said there.
    void stand(float dt) {
        const int at1 = place->standing(yaw, pitch);
        if (at1 < 0) { view = -1; return; }
        const int here = place->lineAt(at1, 1);
        if (here != view) {
            const int n = ++visits[here];
            found += n == 1;
            view = here; line = place->lineAt(here, n); since = live;
            const auto& s = place->view(line).say;
            if (aloud) speak::say({{s.who, s.words, ""}});
        }
        if (live - turned < .35) return;
        const float k = 1 - std::exp(-dt * 6);
        yaw += std::remainder(place->view(here).around - yaw, 360.f) * k;
        pitch += (place->view(here).up - pitch) * k;
    }
    std::string mode() const { return display.empty() ? place->shows(at) : display; }

    std::string describeState() const override {
        std::string s = "the block world " + name + " at " + to1(at) + " of " + to1(place->length()) + " seconds, on a " + mode() + " display";
        for (const auto& b : picture.seen) if (!b.thing && !b.out && b.hidden < .6f) s += "; " + b.name + (b.saying.empty() ? " is there" : " says \"" + b.saying + "\"");
        return s + (playing ? running() : ", held");
    }

    void handleEvent(TEvent& ev) override {
        if (ev.what == evMouseWheel) { near(ev.mouse.wheel == mwUp ? .88f : 1.14f); drawView(); clearEvent(ev); return; }
        TArtView::handleEvent(ev);
        if (ev.what != evMouseDown) return;
        TPoint a = makeLocal(ev.mouse.where);
        do {                                                            // drag to go round it
            const TPoint b = makeLocal(ev.mouse.where);
            if (a == b) continue;
            turn((a.x - b.x) * 1.5f, (b.y - a.y) * 2.f);
            a = b;
            drawView();
        } while (mouseEvent(ev, evMouseMove));
        clearEvent(ev);
    }

    std::vector<std::string> moans() const {                            // what somebody looking at this would say is wrong
        std::vector<std::string> out;
        for (const auto& s : picture.seen) {
            if (s.thing) continue;
            if (s.out) out.push_back(s.name + " is not in the picture");
            else if (s.hidden > .5f) out.push_back(s.name + " is more than half hidden");
            else if (s.face < 5) out.push_back(s.name + " is too small to have a face");
        }
        if (cost > 40) out.push_back("a picture takes " + std::to_string((int)cost) + " ms, and there are 25 a second");
        return out;
    }

    std::unique_ptr<land::Place> place;
    land::Frame picture;
    std::string name, display;                                          // display: a mode in place of the world's own
    double at {0};
    bool playing {true}, held {false};
    V middle;
    float yaw {0}, pitch {0}, far {16}, cost {0}, lens {58};
    double live {0}, since {0};                                         // the clock of the wind and the sea, and when somebody last looked
    int looks {0};
    int view {-1}, line {-1}, found {0};                                // the view they stand in, what is said there, how many they have found
    std::map<int, int> visits;
    double turned {-1};                                                 // when the camera was last turned by hand
    bool seen {false}, aloud {false};                                   // seen: one who is shy is in view, and the story waits
    float owed {0}, lift {0};                                           // how far the head still has to turn

protected:
    bool press(const KeyDownEvent& k) override {
        const ushort key = k.keyCode;
        if (key == kbLeft) turn(8, 0); else if (key == kbRight) turn(-8, 0);
        else if (key == kbUp) turn(0, 5); else if (key == kbDown) turn(0, -5);
        else switch (k.charScan.charCode) {
            case '+': case '=': near(.85f); break;
            case '-': near(1.18f); break;
            case ' ': playing = !playing; break;
            case 'v': aloud = !aloud; break;
            case 'c': held = false; break;
            case 'r': at = 0; looks = 0; seen = false; break;
            case ',': at = std::max(0., at - 2); break;
            case '.': at = std::min(place->length(), at + 2); break;
            case 'm': { const auto& all = land::modes(); size_t i = 0; while (mode() != all[i].name) ++i; display = all[(i + 1) % all.size()].name; break; }
            case 'w': { const auto& all = land::worlds(); size_t i = 0; while (i < all.size() && all[i].first != name) ++i; const auto& next = all[i < all.size() ? (i + 1) % all.size() : 0]; begin(next.first, next.second); break; }
            default: return TArtView::press(k);
        }
        drawView();
        return true;
    }
    sound::SoftVoice soft;
    void restart() override { last = ww::Clock::now(); }
    void step() override {
        const auto now = ww::Clock::now();
        const double was = at, dt = playing ? std::min(.5, std::chrono::duration<double>(now - last).count()) : 0;
        live += dt;
        if (std::fabs(owed) + std::fabs(lift) > .01f) {
            const float k = 1 - std::exp((float) -dt * 7);
            yaw += owed * k; owed -= owed * k;
            pitch = std::max(-30.f, std::min(60.f, pitch + lift * k)); lift -= lift * k;
        }
        const double led = place->takes(at);
        if (held && led >= 0 && at < led + 5) {                         // led to where the film wants them, and then free again
            const land::Eye e = place->camera(place->length(), std::max(1, size.x), std::max(1, size.y));
            const float k = 1 - std::exp((float) -dt * 1.3f);
            const float to = std::atan2(e.ahead.x, e.ahead.z) / land::kTurn, down = std::asin(land::clamp(-e.ahead.y, -1, 1)) / land::kTurn;
            middle = middle + (e.at - middle) * k;
            yaw += std::remainder(to - yaw, 360.f) * k;
            pitch += (down - pitch) * k;
            lens += (2 * std::atan(size.x / 2.f / e.fx) / land::kTurn - lens) * k;
            owed = lift = 0;
        }
        if (held && dt > 0 && !place->onTheSpot()) stand((float) dt);
        bool any = false;
        for (const auto& s : picture.seen) any |= !s.out && s.hidden < .7f && place->shy(s.name, at);
        if (any && !seen) { ++looks; since = live; view = -1; const land::Heard h = place->answered(looks); if (aloud && !h.who.empty()) speak::say({{h.who, h.what, ""}}); }
        seen = any;
        if (!seen) at += dt;
        const double wait = place->meets(was, at);
        if (wait >= 0 && !place->met(wait, picture)) at = wait;
        if (dt > 0 && !seen) for (const auto& h : place->heard(was, at)) {
            if (!h.who.empty()) { if (aloud && (h.who == "wib" || h.who == "wob")) speak::say({{h.who, h.what, ""}}); continue; }
            sound::Note n;
            n.midi = sound::parseNote(h.what);
            n.durMs = h.over * 1000;
            n.vel = std::max(1, (int) (h.loud * 127));
            if (n.midi >= 0 && sound::softPatch(h.tone, n.patch)) soft.at(sound::clockMs(), n, "land", h.tone);
        }
        soft.tick(sound::clockMs());
        if (at > place->length()) { if (place->anyShy()) at = place->length(); else at = 0; }          // and round again, unless it happens once
        last = now;
        ++frame;
    }

private:
    static std::string letter(uint32_t c) {
        std::string s;
        if (c < 0x80) s += (char)c;
        else if (c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { s += (char)(0xE0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
        else { s += (char)(0xF0 | c >> 18); s += (char)(0x80 | (c >> 12 & 63)); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
        return s;
    }
    ww::Clock::time_point last {ww::Clock::now()};
};

TLandView* viewIn(TWindow* w) {
    if (!w || !artKind(w) || std::strcmp(artKind(w), "land")) return nullptr;
    TView* first = w->first();
    for (TView* v = first; v; v = v->next == first ? nullptr : v->next) if (auto* l = dynamic_cast<TLandView*>(v)) return l;
    return nullptr;
}
TLandView* find(TWwdosApp& app, const KV& kv) {                         // the window id= names, else the front one of these
    const std::string id = Params(kv).str("id");
    if (!id.empty()) return viewIn(ww::deskFind(app, id));
    TView* first = TProgram::deskTop->first();
    for (TView* v = first; v; v = v->next == first ? nullptr : v->next) if (auto* l = viewIn(dynamic_cast<TWindow*>(v))) return l;
    return nullptr;
}

std::string strange(const std::string& name, const KV& kv, const char* own) {      // a word it does not know is refused, not passed over
    for (const auto& a : kv) if (!std::strstr(kSame, (" " + a.first + " ").c_str()) && !std::strstr(own, (" " + a.first + " ").c_str()))
        return "err " + name + " does not know " + a.first + "= (it takes" + std::string(own, std::strlen(own) - 1) + ")";
    return "";
}

std::string show(TLandView& v, const KV& kv) {
    const Params p(kv);
    if (p.has("mode")) {
        const std::string m = p.str("mode");
        std::string all;
        for (const auto& o : land::modes()) all += std::string(" ") + o.name;
        if (m != "film" && !land::mode(m)) return "err mode is film (the world's own) or one of" + all;
        v.display = m == "film" ? "" : m;
    }
    if (p.has("t")) {
        const float t = number(kv, "t", 0);
        if (t < 0 || t > v.place->length()) return "err t is 0 to " + to1(v.place->length());
        v.at = t;
    }
    if (p.has("play")) v.playing = p.on("play");
    if (p.has("voices")) v.aloud = p.on("voices");
    return "";
}
std::string begin(TLandView& v, const KV& kv) {
    const Params p(kv);
    if (p.has("text")) return v.begin("mine", p.str("text"));
    const std::string* text = textOf(p.str("world"));
    std::string all;
    for (const auto& w : land::worlds()) all += " " + w.first;
    return text ? v.begin(p.str("world"), *text) : "err world is one of" + all + ", or give text=";
}

std::string opened;                                                     // the id of the window that came last
const char* spawn(TWwdosApp& app, const KV& kv) {
    static std::string said;
    said = strange("open_land", kv, " world text mode t play title voices ");
    if (!said.empty()) return said.c_str();
    const Params p(kv);
    TRect r;
    if (!p.bounds(r)) r = TRect(2, 1, 2 + p.wide(82), 1 + p.high(42));
    TWindow* w = artWindow<TLandView>(r, p.str("title", "land").c_str());
    TLandView* v = viewIn(w);
    if (p.has("world") || p.has("text")) said = begin(*v, kv);
    if (said.empty()) said = show(*v, kv);
    if (!said.empty()) { TObject::destroy(w); return said.c_str(); }
    opened = ww::deskInsert(app, w);
    return nullptr;
}

std::string listed(const std::vector<std::string>& all) {
    std::string s = "[";
    for (const auto& a : all) s += (s.size() > 1 ? "," : "") + json_quote(a);
    return s + "]";
}
std::string state(TLandView& v) {
    v.drawView();                                                       // as it is now, not as it was at the last tick
    std::ostringstream o;
    o << "{\"world\":" << json_quote(v.name) << ",\"t\":" << to1(v.at) << ",\"length\":" << to1(v.place->length()) << ",\"playing\":" << (v.playing ? "true" : "false") << ",\"waits\":" << (v.seen ? "true" : "false") << ",\"looks\":" << v.looks << ",\"views\":[" << v.found << "," << v.place->viewsToFind() << "],\"view\":" << (v.view < 0 ? json_quote("") : json_quote(v.place->view(v.line).say.words)) << ",\"mode\":\"" << v.mode()
      << "\",\"camera\":" << (v.held ? "{\"turned\":" + to1(v.yaw) + ",\"above\":" + to1(v.pitch) + ",\"away\":" + to1(v.far) + "}" : "\"film\"") << ",\"seen\":[";
    const TPoint corner = v.makeGlobal({0, 0});
    bool any = false;
    for (const auto& s : v.picture.seen) if (!s.thing) {
        o << (any ? "," : "") << "{\"who\":" << json_quote(s.name) << ",\"out\":" << (s.out ? "true" : "false");
        if (!s.out) o << ",\"face\":[" << corner.x + (int)s.x << "," << corner.y + (int)s.y << "],\"wide\":" << s.face << ",\"hidden\":" << to1(s.hidden);
        if (!s.saying.empty()) o << ",\"saying\":" << json_quote(s.saying);
        o << "}";
        any = true;
    }
    o << "],\"lines\":" << listed(v.place->written()) << ",\"moans\":" << listed(v.moans()) << ",\"ms\":" << to1(v.cost) << "}";
    return o.str();
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    if (name == "land_words") return "{\"words\":" + json_quote(land::Place::language()) + "}";
    if (name == "open_land") { const char* err = spawn(app, kv); return err ? err : "{\"ok\":true,\"id\":" + json_quote(opened) + "}"; }
    if (name.rfind("land_", 0) != 0) { *handled = false; return ""; }
    TLandView* v = find(app, kv);
    if (!v) return "err no land window (open_land)";
    std::string wrong;
    if (name == "land_state") return state(*v);
    if (name == "land_check") {                                         // on a copy, so the one that plays stays where it is
        land::Place copy;
        for (const auto& l : v->place->written()) copy.line(l);
        std::vector<std::string> all;
        for (const auto& m : copy.check(std::max(1, v->size.x), std::max(1, v->size.y))) all.push_back((m.line ? "line " + std::to_string(m.line) + ": " : "") + m.what);
        return "{\"moans\":" + listed(all) + "}";
    }
    if (name == "land_new") {
        wrong = strange(name, kv, " world text ");
        if (wrong.empty()) wrong = begin(*v, kv);
    } else if (name == "land_line") {
        wrong = strange(name, kv, " line ");
        if (!wrong.empty()) return wrong;
        std::string line = p.str("line");
        if (line.empty()) return "err missing line (land_words lists what one can say)";
        for (size_t i = 0; (i = line.find("=now", i)) != std::string::npos; ++i) {         // at=now is the second the window is at, until=now+20 is 20 later
            char* end = nullptr;
            const char* rest = line.c_str() + i + 4;
            const double more = *rest == '+' ? std::strtod(rest + 1, &end) : 0;
            const size_t stop = end && end > rest + 1 ? (size_t)(end - line.c_str()) : i + 4;
            if (stop == line.size() || line[stop] == ' ') line.replace(i + 1, stop - i - 1, to2(v->at + more));
        }
        land::Place next;                                               // a line that is refused changes nothing
        for (const auto& l : v->place->written()) next.line(l);
        wrong = next.line(line);
        if (!wrong.empty()) return "err " + wrong;
        *v->place = std::move(next);
    } else if (name == "land_show") {
        wrong = strange(name, kv, " mode t play voices ");
        if (wrong.empty()) wrong = show(*v, kv);
    } else if (name == "land_camera") {
        wrong = strange(name, kv, " turn up away film ");
        if (!wrong.empty()) return wrong;
        if (p.on("film")) v->held = false;
        else {
            v->turn(number(kv, "turn", 0), number(kv, "up", 0));
            if (p.has("away")) v->far = std::max(3.f, std::min(2000.f, number(kv, "away", 16)));
        }
    } else { *handled = false; return ""; }
    if (!wrong.empty()) return wrong;
    v->drawView();
    return "ok";
}

TWindow* create(const TRect& r) { return artWindow<TLandView>(r, "land"); }

}  // namespace

WW_DESK_FEATURE(land) {
    f.commands = {
        {"open_land", "A window onto a place of blocks and drawings, as it plays: world=hill|edge|small, or text= a world of your own, | between its lines (\\| is the sign itself); mode= t= play=0|1 voices=0|1 [x= y= w= h= title=]. Keys: space holds it, v the voices, arrows go round, + - nearer and further, c the film's own camera, m the display, , . two seconds, r from the start, w the next world", false},
        {"land_new", "Another world in the window: world= or text= [id=]", false},
        {"land_line", "One more line for the world in the window, as in a world file: line=\"put tree 4 9\". now is the second it is at: line=\"walk wib 3 9 at=now over=2\", line=\"weather rain at=now until=now+20\"", false},
        {"land_show", "What the window shows: mode=ega|ega64|vga|cga|green|amber|film, t=seconds, play=0|1, voices=0|1 (Wib and Wob say their lines aloud)", false},
        {"land_camera", "Turn the camera by hand: turn=degrees round, up=degrees, away=blocks; film=1 gives it back to the film", false},
        {"land_words", "Everything a line of a world can say, and every material, drawing and display", false},
        {"land_state", "The world, its lines, the second it is at, where each face is on the screen, and moans: what spoils this picture", false},
        {"land_check", "Looks through the whole film for what a viewer would miss", false},
    };
    f.exec = exec;
    f.says = [](const std::string& name, const KV&) { return name == "land_state" || name == "land_words" || name == "land_check" ? std::string() : name; };
    f.windowTypes = {{"land", spawn, nullptr, create, 82, 42}};
    f.menu = {{"~L~and", "open_land"}};
}
