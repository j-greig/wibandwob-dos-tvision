// Windows onto one place at different times (docs/when.md).
//
// Every window draws the place at the desk's own coordinates, so moving a window looks along the
// place and never moves it. Where two windows overlap, whoever is in either is in both.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TKeys
#define Uses_TText
#include "desk_clock.h"
#include "when_window.h"
#include "art_view.h"
#include "art_windows.h"
#include "desk_sprites.h"
#include "screen_text.h"
#include "ega_theme.h"
#include "when_place.h"

#include <chrono>
#include <sstream>

int api_pan_x();
int api_pan_y();

namespace when {

void (*heard)(const std::string& what) = nullptr;

namespace {

const int kTurn = 9;                // frames a window takes to turn from one age to another
const size_t kMost = 12;            // words the place remembers

std::vector<Left> g_left;
std::vector<Waiting> g_waiting;
bool g_met = false;

void tell(const std::string& s) { ww::deskRecordMark("when " + s); if (heard) heard(s); }
int clockFrame() {
    using namespace std::chrono;
    static const auto t0 = ww::Clock::now();
    return (int)(duration_cast<milliseconds>(ww::Clock::now() - t0).count() / 80);
}
int cells(const std::string& s) { return strwidth(s.c_str()); }

class TWhenView;
std::vector<TWhenView*> g_views;

class TWhenView : public TArtView {
public:
    explicit TWhenView(const TRect& r) : TArtView(r, "when", 80), age(nowAge()), before(age) { eventMask |= evMouse; g_views.push_back(this); }
    ~TWhenView() override { g_views.erase(std::find(g_views.begin(), g_views.end(), this)); }

    void draw() override;
    void handleEvent(TEvent& ev) override;
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;

    void turn(int to) {
        to = std::max(0, std::min(ages() - 1, to));
        if (to == age) return;
        before = age; age = to; turned = clockFrame();
        tell(std::string("turn ") + ageId(age));
    }
    void begin(int a) { age = before = a; drawView(); }      // a new window is there already; only turn() dissolves
    TRect onPlace() const {                             // what this window shows of the place
        TPoint o = const_cast<TWhenView*>(this)->makeGlobal({0, 0});
        TRect d = TProgram::deskTop->getBounds();
        int x = o.x - d.a.x + api_pan_x() - (d.b.x - d.a.x) / 2, y = o.y - d.a.y + api_pan_y() - (d.b.y - d.a.y) * 5 / 8;
        x += dx; y += dy;
        return TRect(x, y, x + size.x, y + size.y);
    }
    void leave(const std::string& word, int x) {
        auto put = [&](int a) {
            g_left.push_back({word, a, x});
            if (g_left.size() > kMost) g_left.erase(g_left.begin());
            tell("leave " + word + " " + ageId(a));
        };
        put(age);
        for (auto* o : g_views) if (o != this && o->age != age && shares(o, x, ground(age, x) - 1)) put(o->age);
    }
    bool shares(const TWhenView* o, int x, int y) const { return onPlace().contains({x, y}) && o->onPlace().contains({x, y}); }

    int age, before, turned {-99}, asked {-99};
    int dx {0}, dy {0};                                 // looks at another part than the one it stands over
    std::string typing;

private:
    void bar(std::vector<TScreenCell>& row);
};

// Where two windows share the spot that wib is at in one and wob in the other, they have met.
bool meeting() {
    for (const auto& a : g_waiting) for (const auto& b : g_waiting) {
        if (a.who != wib || b.who != wob || std::abs(a.x - b.x) > 8) continue;
        if (a.age == b.age) return true;
        for (auto* v : g_views) for (auto* o : g_views)
            if (v->age == a.age && o->age == b.age && v->shares(o, a.x + 3, ground(a.age, a.x + 3) - 5)) return true;
    }
    return false;
}

void TWhenView::draw() {
    const int W = size.x, H = size.y;
    if (W <= 0 || H <= 0) return;
    const int f = clockFrame();
    const TRect r = onPlace();
    const bool met = meeting();
    auto who = [&](int a) {                             // who is there, and beside each other when they meet
        auto list = g_waiting;
        for (auto& w : list) {
            if (met && w.who == wob) for (const auto& o : g_waiting) if (o.who == wib && std::abs(o.x - w.x) < 7) w.x = o.x + 7;
            if (w.age != a) w.age = -1;
        }
        return list;
    };
    auto scene = [&](int a) {
        Picture p(r.a.x, r.a.y, W, H);
        paint(p, a, f, g_left);
        paintBeings(p, a, f, who(a), true, f - std::max(turned, asked) < 34 ? catSays(a) : "");
        for (const auto* o : g_views) {
            if (o == this || o->age == a) continue;
            TRect s = o->onPlace();
            s.intersect(r);
            if (s.isEmpty()) continue;
            Picture q(s.a.x, s.a.y, s.b.x - s.a.x, s.b.y - s.a.y);
            for (int y = s.a.y; y < s.b.y; ++y) for (int x = s.a.x; x < s.b.x; ++x) *q.at(x, y) = *p.at(x, y);
            paintBeings(q, o->age, f, who(o->age), false, "");
            for (int y = s.a.y; y < s.b.y; ++y) for (int x = s.a.x; x < s.b.x; ++x) *p.at(x, y) = *q.at(x, y);
        }
        return p;
    };
    Picture p = scene(age);
    if (f - turned < kTurn && f >= turned) {
        Picture old = scene(before);
        for (int i = 0; i < W * H; ++i) if (art::hash(i % W, i / W) * kTurn > f - turned) p.cells[i] = old.cells[i];
    }
    std::vector<TScreenCell> row(W);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const Cell& c = p.cells[y * W + x];
            TScreenCell s;
            TText::drawStr(TSpan<TScreenCell>(&s, 1), 0, c.g.c_str(), 0, TColorAttr(0));
            s.attribute = TColorAttr(TColor(ww::egaRGB(c.fg)), TColor(ww::egaRGB(c.bg)));
            row[x] = s;
        }
        if (y == H - 1) bar(row);
        writeBuf(0, y, W, 1, row.data());
    }
    if (met != g_met) { g_met = met; tell(met ? std::string("meet ") + ageId(age) : "part"); }
}

// The bottom row: the date, and the two ends that turn it.
void TWhenView::bar(std::vector<TScreenCell>& row) {
    std::string s = typing.empty() ? ageName(age) : "leave: " + typing + "_";
    if (cells(s) > size.x - 6 && s.find(',') != std::string::npos && typing.empty()) {
        // too narrow for all the noughts
        size_t a = s.find_first_of("0123456789"), b = s.find_last_of("0123456789");
        int commas = (int)std::count(s.begin() + a, s.begin() + b, ',');
        std::string n = s.substr(a, s.find(',') - a) + (commas == 3 ? "." + s.substr(s.find(',') + 1, 1) + "bn" : commas == 2 ? "m" : "k");
        s = s.substr(0, a) + n + s.substr(b + 1);
    }
    int n = cells(s), from = std::max(2, (size.x - n) / 2);
    std::vector<TScreenCell> text(n);
    TText::drawStr(TSpan<TScreenCell>(text.data(), text.size()), 0, s.c_str(), 0, TColorAttr(0));
    const TColorAttr ink(TColor(ww::egaRGB(0)), TColor(ww::egaRGB(state & sfSelected || typing.size() ? 15 : 7)));
    for (int x = 0; x < size.x; ++x) {
        TScreenCell c;
        TText::drawStr(TSpan<TScreenCell>(&c, 1), 0, x == 1 && age > 0 ? "◄" : x == size.x - 2 && age + 1 < ages() ? "►" : " ", 0, TColorAttr(0));
        if (x >= from && x < from + n && x < size.x - 2) c = text[x - from];
        c.attribute = ink;
        row[x] = c;
    }
}

void TWhenView::handleEvent(TEvent& ev) {
    if (ev.what == evKeyDown) {
        const ushort k = ev.keyDown.keyCode;
        const uchar c = ev.keyDown.charScan.charCode;
        if (k == kbLeft || k == kbRight) turn(age + (k == kbLeft ? -1 : 1));
        else if (k == kbEnter && !typing.empty()) { leave(typing, -8); typing.clear(); }
        else if (k == kbEsc && !typing.empty()) typing.clear();
        else if (k == kbBack && !typing.empty()) typing.pop_back();
        else if (c > 32 && c < 127 && typing.size() < 10) typing += (char)std::tolower(c);
        else { TArtView::handleEvent(ev); return; }
        drawView();
        clearEvent(ev);
        return;
    }
    TArtView::handleEvent(ev);
    if (ev.what == evMouseWheel) { turn(age + (ev.mouse.wheel == mwUp || ev.mouse.wheel == mwLeft ? -1 : 1)); drawView(); clearEvent(ev); }
    else if (ev.what == evMouseDown) {
        TPoint m = makeLocal(ev.mouse.where);
        if (m.y == size.y - 1) {
            if (m.x < size.x / 3) turn(age - 1);
            else if (m.x >= size.x - size.x / 3) turn(age + 1);
            else do {                                    // along the middle: through all of it
                TPoint at = makeLocal(ev.mouse.where);
                if (std::abs(at.x - m.x) > 1) turn((int)((long)at.x * ages() / std::max(1, size.x)));
                drawView();
            } while (mouseEvent(ev, evMouseMove));
        } else {
            TRect r = onPlace();
            int x = r.a.x + m.x, y = r.a.y + m.y;
            if (x > kStone && x < kStone + 10 && y < 0 && y > -7) { asked = clockFrame(); tell(std::string("cat ") + ageId(age)); }
            else if (y > -7) { leave(typing.empty() ? (g_left.empty() ? "hello" : g_left.back().word) : typing, x); typing.clear(); }
        }
        drawView();
        clearEvent(ev);
    }
}

std::string TWhenView::describeState() const {
    const Left* k = knownAt(g_left, age);
    std::string s = std::string("the place as it is ") + ageName(age) + (k ? ", where they know the word " + k->word : "");
    for (const auto& w : g_waiting) if (w.age == age) s += std::string("; ") + (w.who == wib ? "Wib" : "Wob") + " is there";
    return s + (g_met ? "; they have met" : "") + running();
}

bool TWhenView::describeText(std::vector<std::string>& out) const {
    out.push_back(ageName(age));
    out.push_back(std::string("scramble: ") + catSays(age));
    for (const auto& w : g_waiting) if (w.age == age && !w.says.empty()) out.push_back((w.who == wib ? "wib: " : "wob: ") + w.says);
    return true;
}

TWhenView* viewIn(TWindow* w) {
    for (auto* v : g_views) if (v->owner == w) return v;
    return nullptr;
}

TWhenView* inFront() {
    TView* first = TProgram::deskTop->first();
    for (TView* v = first; v; v = v->next == first ? nullptr : v->next)
        for (auto* w : g_views) if (w->owner == v) return w;
    return nullptr;
}

std::string quoted(const std::string& s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if ((unsigned char)c >= 32) o += c; } return o + '"'; }

std::string stateJson() {
    std::ostringstream o;
    TWhenView* front = inFront();
    o << "{\"met\":" << (g_met ? "true" : "false") << ",\"front\":" << quoted(front ? ageId(front->age) : "") << ",\"windows\":[";
    for (size_t i = 0; i < g_views.size(); ++i) {
        const Left* k = knownAt(g_left, g_views[i]->age);
        TRect r = g_views[i]->onPlace();
        o << (i ? "," : "") << "{\"age\":" << quoted(ageId(g_views[i]->age)) << ",\"name\":" << quoted(ageName(g_views[i]->age)) << ",\"from\":[" << r.a.x << "," << r.a.y
          << "],\"to\":[" << r.b.x << "," << r.b.y << "],\"knows\":" << quoted(k ? k->word : "") << "}";
    }
    o << "],\"left\":[";
    for (size_t i = 0; i < g_left.size(); ++i) o << (i ? "," : "") << "{\"word\":" << quoted(g_left[i].word) << ",\"age\":" << quoted(ageId(g_left[i].age)) << ",\"x\":" << g_left[i].x << "}";
    o << "],\"waiting\":[";
    for (size_t i = 0; i < g_waiting.size(); ++i) o << (i ? "," : "") << "{\"who\":\"" << (g_waiting[i].who == wib ? "wib" : "wob") << "\",\"age\":" << quoted(ageId(g_waiting[i].age)) << ",\"x\":" << g_waiting[i].x << ",\"says\":" << quoted(g_waiting[i].says) << "}";
    o << "],\"ages\":[";
    for (int i = 0; i < ages(); ++i) o << (i ? "," : "") << quoted(ageId(i));
    o << "]}";
    return o.str();
}

}  // namespace

const char* const kNoAge = "err no such age (when_state lists them)";
bool isAge(const std::string& id) { return ageOf(id) >= 0; }
const char* setAge(TWindow* w, const std::string& id) {
    int a = ageOf(id);
    TWhenView* v = viewIn(w);
    if (!v) return "err not a window onto the place";
    if (a < 0) return kNoAge;
    v->begin(a);
    return nullptr;
}


void lookAt(TWindow* w, int dx, int dy) { if (TWhenView* v = viewIn(w)) { v->dx = dx; v->dy = dy; v->drawView(); } }

std::string command(const std::string& name, const std::map<std::string, std::string>& kv) {
    auto has = [&](const char* k) { auto i = kv.find(k); return i != kv.end() && !i->second.empty(); };
    auto str = [&](const char* k) { auto i = kv.find(k); return i == kv.end() ? std::string() : i->second; };
    auto num = [&](const char* k, int d) { return has(k) ? std::atoi(str(k).c_str()) : d; };
    std::string answer;
    if (name == "when_turn") {
        TWindow* w = has("id") && sprites::findWindow ? sprites::findWindow(str("id")) : nullptr;
        if (has("id") && !w) return "err no window " + str("id");
        TWhenView* v = w ? viewIn(w) : inFront();
        if (!v) return "err no window onto the place";
        if (has("by")) v->turn(v->age + num("by", 0));
        else if (!isAge(str("age"))) return kNoAge;
        else v->turn(ageOf(str("age")));
    } else if (name == "when_leave") {
        int a = ageOf(str("age"));
        std::string word;
        for (char c : str("word")) if (c > 32 && c < 127 && word.size() < 10) word += (char)std::tolower((unsigned char)c);
        if (word.empty()) return "err missing word";
        if (a < 0) return kNoAge;
        g_left.push_back({word, a, num("x", -8)});
        if (g_left.size() > kMost) g_left.erase(g_left.begin());
        tell("leave " + word + " " + ageId(a));
    } else if (name == "when_put") {
        if (str("who") != "wib" && str("who") != "wob") return "err who is wib or wob";
        Who who = str("who") == "wib" ? wib : wob;
        auto it = std::find_if(g_waiting.begin(), g_waiting.end(), [&](const Waiting& w) { return w.who == who; });
        if (has("gone")) { if (it != g_waiting.end()) g_waiting.erase(it); }
        else {
            int a = has("age") ? ageOf(str("age")) : it != g_waiting.end() ? it->age : nowAge();
            if (a < 0) return kNoAge;
            if (it == g_waiting.end()) it = g_waiting.insert(g_waiting.end(), {who, a, kMeet, ""});
            it->age = a;
            it->x = num("x", it->x);
            if (kv.count("says")) it->says = str("says");
            it->walking = num("walking", 0) != 0;
        }
    } else if (name == "when_clear") { g_left.clear(); g_waiting.clear(); g_met = false; }
    for (auto* v : g_views) v->drawView();
    return stateJson();
}

}  // namespace when

TWindow* createWhenWindow(const TRect& bounds) {
    return artWindow(bounds, "here", [](const TRect& r) -> TArtView* { return new when::TWhenView(r); });
}
