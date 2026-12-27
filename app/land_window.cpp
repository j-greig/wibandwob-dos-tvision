// A block world in a window (docs/land.md): land/ makes the picture, this gives it a clock, a camera that moves, two walkers
// and commands. Every command answers what is wrong in words, and land_state says what would spoil the shot.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TKeys
#define Uses_TText
#include "art_view.h"
#include "command_params.h"
#include "core/json_utils.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "land/land.h"

#include <cstring>
#include <sstream>

namespace {

using KV = std::map<std::string, std::string>;
using land::Vec;

const char* const kSame = " id actor source name x y w h width height ";     // what any of these may be given besides its own

float number(const KV& kv, const char* k, float d) { auto i = kv.find(k); return i == kv.end() || i->second.empty() ? d : (float)std::atof(i->second.c_str()); }
bool three(const std::string& s, Vec& v) { return std::sscanf(s.c_str(), "%f,%f,%f", &v.x, &v.y, &v.z) == 3; }
std::string to1(float v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }
std::string at3(Vec v) { return "[" + to1(v.x) + "," + to1(v.y) + "," + to1(v.z) + "]"; }

struct Walker { land::Being b; std::vector<Vec> way; float speed {3}, face {0}; bool nothing {false}; };

class TLandView : public TArtView {
public:
    explicit TLandView(const TRect& r) : TArtView(r, "land", 40) {
        begin("hill");
        eventMask |= evMouse;
    }

    std::string begin(const std::string& name, const std::string& text = "") {
        land::World w;
        w.name = name;
        const char* known = land::worldText(name);
        if (text.empty() && !known) return "err no world called " + name;
        const std::string wrong = w.load(text.empty() ? known : text);
        if (!wrong.empty()) return "err " + wrong;
        world = std::move(w);
        walkers.clear();
        to = from = land::Camera {};
        const int x = world.X / 2, y = world.Y / 2;
        to.at = from.at = {(float)x, (float)y, (float)std::max(0, world.top(x, y))};
        to.dist = from.dist = std::max(world.X, world.Y) * .75f;
        to.pitch = from.pitch = 28; to.yaw = from.yaw = 20;
        moved = took = 0; follow.clear(); turning = 0;
        return "";
    }

    void draw() override {
        std::vector<land::Being> all;
        for (const Walker& w : walkers) all.push_back(w.b);
        const auto t0 = std::chrono::steady_clock::now();
        painter.paint(picture, size.x, size.y, world, camera(), look, all);
        cost = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::vector<TScreenCell> row((size_t)std::max(1, size.x));
        for (int y = 0; y < size.y; ++y) {
            for (int x = 0; x < size.x; ++x) {
                const land::Cell& c = picture.cells[(size_t)y * size.x + x];
                const land::RGB i = picture.colours[c.ink], p = picture.colours[c.paper];
                row[x] = TScreenCell {};
                TText::drawStr(TSpan<TScreenCell>(&row[x], 1), 0, c.g, 0, TColorAttr(TColorRGB(i.r, i.g, i.b), TColorRGB(p.r, p.g, p.b)));
            }
            writeLine(0, y, size.x, 1, row.data());
        }
    }

    land::Camera camera() const {
        land::Camera c = to;
        if (moved < took) {
            const float k = moved / took, u = k * k * (3 - 2 * k);
            auto go = [u](float a, float b) { return a + (b - a) * u; };
            c.at = {go(from.at.x, to.at.x), go(from.at.y, to.at.y), go(from.at.z, to.at.z)};
            c.yaw = go(from.yaw, to.yaw); c.pitch = go(from.pitch, to.pitch); c.dist = go(from.dist, to.dist); c.fov = go(from.fov, to.fov);
        }
        return c;
    }
    Vec middle() const {                                    // of whom the camera follows
        Vec m;
        int n = 0;
        for (const Walker& w : walkers) if (follow == "both" ? w.b.who != "scramble" : w.b.who == follow) { m = {m.x + w.b.at.x, m.y + w.b.at.y, m.z + w.b.at.z + 1.8f}; ++n; }
        return n ? Vec {m.x / n, m.y / n, m.z / n} : to.at;
    }
    void move(const land::Camera& c, float seconds) { from = camera(); to = c; took = seconds; moved = 0; }
    Walker* walker(const std::string& who) { for (Walker& w : walkers) if (w.b.who == who) return &w; return nullptr; }

    std::string describeState() const override {
        std::string s = "the block world " + world.name + " at " + to1(look.hour) + " o'clock in " + land::modeName(look.mode);
        for (const Walker& w : walkers) s += "; " + w.b.who + (w.way.empty() ? " stands" : " walks") + " at " + to1(w.b.at.x) + ", " + to1(w.b.at.y);
        return s + running();
    }

    void handleEvent(TEvent& ev) override {
        if (ev.what == evMouseWheel) { land::Camera c = camera(); c.dist = std::max(4.f, c.dist * (ev.mouse.wheel == mwUp ? .88f : 1.14f)); move(c, .2f); clearEvent(ev); return; }
        TArtView::handleEvent(ev);
        if (ev.what != evMouseDown) return;
        const TPoint a = makeLocal(ev.mouse.where);
        const land::Camera c = camera();
        do {                                                // drag to go round it
            const TPoint b = makeLocal(ev.mouse.where);
            land::Camera n = c;
            n.yaw += (a.x - b.x) * 1.5f; n.pitch = std::max(-20.f, std::min(88.f, c.pitch + (b.y - a.y) * 2.f));
            move(n, 0);
            drawView();
        } while (mouseEvent(ev, evMouseMove));
        clearEvent(ev);
    }

    std::vector<std::string> moans() const {                // what somebody looking at this would say is wrong
        std::vector<std::string> out;
        if (picture.inside) out.push_back("the camera is inside a block");
        for (const Walker& w : walkers) {
            const auto s = picture.seen.find(w.b.who);
            if (s == picture.seen.end() || !s->second.shown) out.push_back(w.b.who + " cannot be seen from here");
            else if (s->second.hidden > .5f) out.push_back(w.b.who + " is more than half hidden");
            else if (s->second.h < 5 && w.b.who != "scramble") out.push_back(w.b.who + " is too small to have a face: come nearer than dist=" + std::to_string((int)(camera().dist * s->second.h / 5)));
            if (w.b.at.z < 0 || w.nothing) out.push_back(w.b.who + " has nothing to stand on");
        }
        if (cost > 40) out.push_back("a picture takes " + std::to_string((int)cost) + " ms, and there are 25 a second");
        return out;
    }

    land::World world;
    land::Look look;
    land::Picture picture;
    std::vector<Walker> walkers;
    std::string follow;
    float turning {0}, hours {0};                           // degrees a second; hours a second
    double moved {0}, took {0};
    land::Camera from, to;
    float cost {0};

protected:
    bool press(const KeyDownEvent& k) override {
        land::Camera c = camera();
        const ushort key = k.keyCode;
        if (key == kbLeft) c.yaw += 10; else if (key == kbRight) c.yaw -= 10;
        else if (key == kbUp) c.pitch = std::min(88.f, c.pitch + 6); else if (key == kbDown) c.pitch = std::max(-20.f, c.pitch - 6);
        else switch (k.charScan.charCode) {
            case '+': case '=': c.dist = std::max(4.f, c.dist * .85f); break;
            case '-': c.dist *= 1.18f; break;
            case 'm': look.mode = (land::Mode)(((int)look.mode + 1) % 5); drawView(); return true;
            case 'h': look.hour = std::fmod(std::floor(look.hour) + 1, 24.f); drawView(); return true;
            case 'w': { const auto all = land::worldNames(); size_t i = 0; while (i < all.size() && all[i] != world.name) ++i; begin(all[(i + 1) % all.size()]); drawView(); return true; }
            default: return TArtView::press(k);
        }
        move(c, .25f);
        return true;
    }
    void restart() override { last = ww::Clock::now(); }
    void step() override {
        const auto now = ww::Clock::now();
        const float dt = std::min(.5f, std::chrono::duration<float>(now - last).count());
        last = now;
        look.seconds += dt;
        if (hours != 0) look.hour = std::fmod(look.hour + hours * dt + 24, 24.f);
        for (Walker& w : walkers) walk(w, dt);
        if (moved < took) moved += dt;
        if (turning != 0) { to.yaw += turning * dt; from.yaw += turning * dt; }
        if (!follow.empty()) { const Vec m = middle(); const float k = 1 - std::exp(-dt * 5); to.at = {to.at.x + (m.x - to.at.x) * k, to.at.y + (m.y - to.at.y) * k, to.at.z + (m.z - to.at.z) * k * .6f}; }
        ++frame;
    }

private:
    void walk(Walker& w, float dt) {
        w.b.beat += dt;
        float ground = world.stand(w.b.at.x, w.b.at.y, w.b.at.z);
        w.nothing = ground < w.b.at.z - 3.5f;                                     // over a hole they go on as they were, and land_state says so
        if (w.nothing) ground = w.b.at.z;
        w.b.at.z += std::max(-9 * dt, std::min(9 * dt, ground - w.b.at.z));       // a step up or down takes a moment
        w.b.walking = !w.way.empty();
        for (float left = w.speed * dt; left > 0 && !w.way.empty();) {
            const float dx = w.way[0].x - w.b.at.x, dy = w.way[0].y - w.b.at.y, far = std::sqrt(dx * dx + dy * dy);
            if (far <= left) { w.b.at.x = w.way[0].x; w.b.at.y = w.way[0].y; w.way.erase(w.way.begin()); left -= far; }
            else { w.b.at.x += dx / far * left; w.b.at.y += dy / far * left; left = 0; }
        }
    }
    land::Painter painter;
    ww::Clock::time_point last {ww::Clock::now()};
};

TLandView* viewIn(TWindow* w) {
    if (!w || !artKind(w) || std::strcmp(artKind(w), "land")) return nullptr;
    TView* first = w->first();
    for (TView* v = first; v; v = v->next == first ? nullptr : v->next) if (auto* l = dynamic_cast<TLandView*>(v)) return l;
    return nullptr;
}
TLandView* find(TWwdosApp& app, const KV& kv) {             // the window id= names, else the front one of these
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

std::string setLook(TLandView& v, const KV& kv) {
    const Params p(kv);
    if (p.has("mode") && !land::modeOf(p.str("mode"), v.look.mode)) return "err mode is mono, cga, ega, ega64 or vga";
    if (p.has("ink")) {
        const std::string i = p.str("ink");
        if (i == "amber") v.look.ink = {255, 176, 0}; else if (i == "green") v.look.ink = {85, 255, 85}; else if (i == "white") v.look.ink = {224, 224, 224}; else return "err ink is amber, green or white";
    }
    if (p.has("hour")) { const float h = number(kv, "hour", 0); if (h < 0 || h > 24) return "err hour is 0 to 24"; v.look.hour = std::fmod(h, 24.f); }
    if (p.has("rate")) v.hours = number(kv, "rate", 0);
    if (p.has("haze")) v.look.haze = std::max(10.f, number(kv, "haze", 120));
    if (p.has("lines")) v.look.lines = p.on("lines");
    return "";
}

const char kLook[] = " world text mode ink hour rate haze lines title ";

const char* spawn(TWwdosApp& app, const KV& kv) {
    static std::string said;
    said = strange("open_land", kv, kLook);
    if (!said.empty()) return said.c_str();
    const Params p(kv);
    TRect r;
    if (!p.bounds(r)) r = TRect(2, 1, 2 + p.wide(84), 1 + p.high(34));
    TWindow* w = artWindow<TLandView>(r, p.str("title", "land").c_str());
    TLandView* v = viewIn(w);
    if (p.has("world") || p.has("text")) said = v->begin(p.str("world", "mine"), p.str("text"));
    if (said.empty()) said = setLook(*v, kv);
    if (!said.empty()) { TObject::destroy(w); return said.c_str(); }
    ww::deskInsert(app, w);
    return nullptr;
}

std::string state(TLandView& v) {
    v.drawView();                                           // as it is now, not as it was at the last tick
    const land::Camera c = v.camera();
    std::ostringstream o;
    o << "{\"world\":" << json_quote(v.world.name) << ",\"size\":[" << v.world.X << "," << v.world.Y << "],\"mode\":\"" << land::modeName(v.look.mode) << "\",\"hour\":" << to1(v.look.hour)
      << ",\"camera\":{\"at\":" << at3(c.at) << ",\"yaw\":" << to1(c.yaw) << ",\"pitch\":" << to1(c.pitch) << ",\"dist\":" << to1(c.dist) << ",\"fov\":" << to1(c.fov) << ",\"moving\":" << (v.moved < v.took ? "true" : "false") << ",\"follow\":" << json_quote(v.follow) << "}";
    o << ",\"beings\":[";
    const TPoint corner = v.makeGlobal({0, 0});
    for (size_t i = 0; i < v.walkers.size(); ++i) {
        const Walker& w = v.walkers[i];
        const auto s = v.picture.seen.find(w.b.who);
        o << (i ? "," : "") << "{\"who\":\"" << w.b.who << "\",\"at\":" << at3(w.b.at) << ",\"walking\":" << (w.way.empty() ? "false" : "true");
        if (s != v.picture.seen.end() && s->second.shown) o << ",\"head\":[" << corner.x + s->second.x << "," << corner.y + s->second.y << "],\"tall\":" << s->second.h;
        o << "}";
    }
    o << "],\"pieces\":[";
    for (size_t i = 0; i < v.world.lines.size(); ++i) o << (i ? "," : "") << json_quote(v.world.lines[i]);
    o << "],\"moans\":[";
    const auto m = v.moans();
    for (size_t i = 0; i < m.size(); ++i) o << (i ? "," : "") << json_quote(m[i]);
    o << "],\"ms\":" << to1(v.cost) << "}";
    return o.str();
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    if (name == "land_pieces") {
        std::string s = "{\"pieces\":{";
        for (const auto& n : land::pieceNames()) s += (s.back() == '{' ? "" : ",") + json_quote(n) + ":" + json_quote(land::pieceHelp(n));
        s += "},\"worlds\":[";
        for (const auto& n : land::worldNames()) s += (s.back() == '[' ? "" : ",") + json_quote(n);
        return s + "]}";
    }
    if (name != "open_land" && name.rfind("land_", 0) != 0) { *handled = false; return ""; }
    if (name == "open_land") { const char* err = spawn(app, kv); return err ? err : "ok"; }
    TLandView* v = find(app, kv);
    if (!v) return "err no land window (open_land)";
    std::string wrong;
    if (name == "land_state") return state(*v);
    if (name == "land_new") {
        wrong = strange(name, kv, " world text ");
        if (wrong.empty()) wrong = v->begin(p.str("world", "mine"), p.str("text"));
    } else if (name == "land_put") {
        const std::string piece = p.str("piece");
        if (piece.empty()) return "err missing piece (land_pieces lists them)";
        std::string line = piece;
        for (const auto& a : kv) if (a.first != "piece" && a.first != "id" && a.first != "actor" && a.first != "source" && a.first != "name") line += " " + a.first + "=" + (a.second.find(' ') == std::string::npos ? a.second : "\"" + a.second + "\"");
        wrong = v->world.add(line);
        if (!wrong.empty()) wrong = "err " + wrong;
    } else if (name == "land_take") {
        wrong = strange(name, kv, " n ");
        if (wrong.empty() && !v->world.take(p.num("n", (int)v->world.lines.size() - 1))) wrong = "err there is no such line, or the rest cannot stand without it (land_state lists pieces from 0)";
    } else if (name == "land_look") {
        wrong = strange(name, kv, " mode ink hour rate haze lines ");
        if (wrong.empty()) wrong = setLook(*v, kv);
    } else if (name == "land_camera") {
        wrong = strange(name, kv, " at yaw pitch dist fov seconds follow turn ");
        if (!wrong.empty()) return wrong;
        land::Camera c = v->to;
        if (p.has("follow")) {
            const std::string f = p.str("follow");
            if (f != "both" && f != "" && f != "none" && !v->walker(f)) return "err follow is both, none, or somebody who is there: " + f;
            v->follow = f == "none" ? "" : f;
            if (!v->follow.empty()) c.at = v->middle();
        }
        if (p.has("at")) { if (!three(p.str("at"), c.at)) return "err at is x,y,z"; if (!p.has("follow")) v->follow.clear(); }
        c.yaw = number(kv, "yaw", c.yaw); c.pitch = std::max(-60.f, std::min(89.f, number(kv, "pitch", c.pitch)));
        c.dist = std::max(1.f, number(kv, "dist", c.dist)); c.fov = std::max(10.f, std::min(100.f, number(kv, "fov", c.fov)));
        if (p.has("turn")) v->turning = number(kv, "turn", 0);
        v->move(c, std::max(0.f, number(kv, "seconds", 0)));
    } else if (name == "land_walk") {
        wrong = strange(name, kv, " who to speed lamp talking gone ");
        if (!wrong.empty()) return wrong;
        const std::string who = p.str("who");
        if (who != "wib" && who != "wob" && who != "scramble") return "err who is wib, wob or scramble";
        Walker* w = v->walker(who);
        if (p.on("gone")) { for (size_t i = 0; i < v->walkers.size(); ++i) if (v->walkers[i].b.who == who) v->walkers.erase(v->walkers.begin() + i--); v->drawView(); return "ok"; }
        if (!w && !p.has("x")) return "err " + who + " is not there yet: say where with x= y=";
        std::vector<Vec> way;
        std::istringstream in(p.str("to"));
        for (std::string s; std::getline(in, s, ';');) { Vec q; if (std::sscanf(s.c_str(), "%f,%f", &q.x, &q.y) != 2) return "err to is x,y or x,y;x,y"; way.push_back({q.x + .5f, q.y + .5f, 0}); }
        if (!w) { v->walkers.push_back({}); w = &v->walkers.back(); w->b.who = who; }
        if (p.has("x")) { w->b.at = {number(kv, "x", 0) + .5f, number(kv, "y", 0) + .5f, 0}; w->b.at.z = v->world.stand(w->b.at.x, w->b.at.y, (float)v->world.top((int)w->b.at.x, (int)w->b.at.y)); w->way.clear(); }
        if (p.has("to")) w->way = way;
        w->speed = std::max(.1f, number(kv, "speed", w->speed));
        if (p.has("lamp")) w->b.lamp = p.on("lamp");
        if (p.has("talking")) w->b.talking = p.on("talking");
    } else { *handled = false; return ""; }
    if (!wrong.empty()) return wrong;
    v->drawView();
    return "ok";
}

TWindow* create(const TRect& r) { return artWindow<TLandView>(r, "land"); }

}  // namespace

WW_DESK_FEATURE(land) {
    f.commands = {
        {"open_land", "A window onto a block world: world=hill|edge|night|words|pieces, or text= a world of your own, a piece a line; mode=mono|cga|ega|ega64|vga hour=0..24 [x= y= w= h= title=]. Keys: arrows go round it, + - nearer and further, m the mode, h the hour, w the world", false},
        {"land_new", "Another world in the window: world= or text= [id=]", false},
        {"land_pieces", "The pieces a world is put together from and the words each takes, and the worlds that come with the desk", false},
        {"land_put", "Put a piece in the world: piece=tree x=20 y=31 turn=1. It stands on the ground there. x is east, y is north", false},
        {"land_take", "Take a piece out: n= its number in land_state (none: the last)", false},
        {"land_look", "How the world is shown: mode= hour= rate=hours a second, ink=amber|green|white for mono, haze=blocks, lines=0|1", false},
        {"land_camera", "Move the camera: at=x,y,z it looks at, yaw=0 north 90 east, pitch=, dist=, fov=, seconds= it takes, follow=wib|wob|both|none, turn=degrees a second", false},
        {"land_walk", "Wib, Wob or Scramble in the world: who= x= y= to stand, to=x,y;x,y to walk, speed=blocks a second, lamp=1 to carry a light, talking=1, gone=1", false},
        {"land_state", "The world, camera and beings, where each head is on the screen, and moans: what would spoil the picture", false},
    };
    f.exec = exec;
    f.says = [](const std::string& name, const KV&) { return name == "land_state" || name == "land_pieces" ? std::string() : name; };
    f.windowTypes = {{"land", spawn, nullptr, create, 86, 36}};
    f.menu = {{"~L~and", "open_land"}};
}
