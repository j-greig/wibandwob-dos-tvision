// The plan, the light, the family and the director of removals (house.h, docs/removals.md). Drawing is in draw.cpp.
#include "script.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <sstream>

namespace removals {

extern const char* const kRoomsText;            // rooms.txt (rooms.cpp)

// ---------------------------------------------------------------- letters

std::u32string wide(const std::string& s) {
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = s[i];
        const int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        char32_t v = n == 1 ? c : c & (0xFF >> (n + 1));
        for (int k = 1; k < n && i + k < s.size(); ++k) v = v << 6 | (s[i + k] & 0x3F);
        out += v;
        i += n;
    }
    return out;
}
std::string narrow(const std::u32string& s) {
    std::string o;
    for (char32_t c : s) {
        if (c < 0x80) o += (char) c;
        else if (c < 0x800) { o += (char) (0xC0 | c >> 6); o += (char) (0x80 | (c & 63)); }
        else if (c < 0x10000) { o += (char) (0xE0 | c >> 12); o += (char) (0x80 | (c >> 6 & 63)); o += (char) (0x80 | (c & 63)); }
        else { o += (char) (0xF0 | c >> 18); o += (char) (0x80 | (c >> 12 & 63)); o += (char) (0x80 | (c >> 6 & 63)); o += (char) (0x80 | (c & 63)); }
    }
    return o;
}
void Picture::text(int x, int y, const std::u32string& s, int fg, int bg, bool solid) {
    for (size_t i = 0; i < s.size(); ++i) if (solid || s[i] != U' ') put(x + (int) i, y, s[i] == U'`' ? U' ' : s[i], fg, bg);
}

// ---------------------------------------------------------------- the rooms

static const std::vector<Kind>& kinds() {
    static const std::vector<Kind> all = [] {
        std::vector<Kind> out;
        std::istringstream in(kRoomsText);
        std::string line, word;
        bool picture = false;
        while (std::getline(in, line)) {
            if (line.compare(0, 5, "room ") == 0) {
                std::istringstream l(line);
                Kind k;
                l >> word >> k.name >> k.w >> k.h;
                out.push_back(k);
                picture = false;
            } else if (picture) out.back().art.push_back(wide(line));
            else if (line == "---") picture = true;
            else if (!line.empty() && line[0] != ';' && !out.empty()) {
                std::istringstream l(line);
                Kind& k = out.back();
                l >> word;
                if (word == "title") { std::getline(l, k.title); k.title.erase(0, 1); }
                else if (word == "needs") l >> k.needs;
                else if (word == "seat") for (int x; l >> x;) k.seats.push_back(x);
                else if (word == "tint") { Tint t; l >> t.colour >> t.x >> t.y >> t.w >> t.h; k.tints.push_back(t); }
                else { Lamp m; std::string kind = word; if (word == "lamp") { l >> m.x >> m.drop >> m.reach >> kind; } else l >> m.x >> m.drop >> m.reach; m.kind = kind[0]; k.lamps.push_back(m); }
            }
        }
        return out;
    }();
    return all;
}

int House::find(const std::string& name) const {
    for (size_t i = 0; i < rooms.size(); ++i) if (rooms[i].kind->name == name || rooms[i].kind->title == name) return (int) i;
    return -1;
}

void House::place(Room& r) { r.x = left + r.col * kWide; r.y = ground - (r.floor + r.kind->h) * kTall; }

void House::begin(int width, int height, unsigned seed) {
    W = width; H = height; dice.seed(seed);
    const bool gary = W >= 300;
    cols = std::max(2, (W - (gary ? 53 : 0) - 1) / kWide);
    ground = H - (H >= 80 ? 4 : 2);
    floors = std::max(2, ground / kTall);
    left = gary ? 3 : (W - cols * kWide) / 2;
    rooms.clear(); said.clear(); things.clear(); carried.clear(); plan.clear(); recent.clear(); past.clear(); glides.clear();
    pointing = about = false; menuAt = -2; active = -1; shotNow = "wide";
    top = 1; shape = -1; wait = 5; table = false;
    // The ones a small desk has too come first.
    static const char* const order[] = {"kitchen", "study", "studio", "boiler", "bath", "bedroom", "library", "door", "stairs", "telly", "garden", "dining", "clock", "pantry", "weather", "wibblers", "flat", "laundry", "loo", "spare"};
    int area = 0;
    for (const char* name : order) for (const Kind& k : kinds()) if (k.name == name) {
        if (area + k.w * k.h > cols * floors * .66 || k.w > cols - 1 || k.h > floors) continue;
        area += k.w * k.h;
        Room r;
        r.kind = &k;
        r.lamps = k.lamps;
        r.warm.assign((size_t) r.W() * r.H(), 0); r.cool = r.warm;
        if (k.name == "bath" || k.name == "weather") { r.water.assign(r.W(), 0); r.flow = r.water; }
        rooms.push_back(r);
    }
    for (Being& b : who) b = Being();
    auto home = [&](int w, const char* name, int seat) {
        const int i = find(name);
        if (i < 0) return;
        const auto& s = rooms[i].kind->seats;
        who[w].room = i; who[w].x = who[w].to = s[std::min(seat, (int) s.size() - 1)];
    };
    home(kWib, "studio", 0); home(kWob, "study", 0); home(kCat, "kitchen", 1);
    home(kNiff, "garden", 0); home(kBart, "flat", 0); home(kMech, "laundry", 0); home(kWibbler, "wibblers", 0); home(kWibbler2, "wibblers", 1);
    // Straight to the shape this hour has.
    const double h = hour();
    arrange(h < 6 || h > 22.5 ? "night" : h < 9 ? "dawn" : h < 12 ? "work" : h < 14 ? "lunch" : h < 18.5 ? "work" : "supper");
    for (auto& c : carried) { rooms[c.m.room].col = c.m.col; rooms[c.m.room].floor = c.m.floor; rooms[c.m.room].hand = 0; }
    carried.clear(); plan.clear();
    for (Room& r : rooms) { place(r); for (Lamp& l : r.lamps) l.on = .5; }
    doors();
    count["moved"] = 0;
    for (size_t i = 0; i < rooms.size(); ++i) light(rooms[i], (int) i);
}

// ---------------------------------------------------------------- the plan of the house

// Which room is in each module; -1 is nobody. The second row up is grid[cols + col].
std::vector<int> House::grid(int without) const {
    std::vector<int> g((size_t) cols * floors, -1);
    for (size_t i = 0; i < rooms.size(); ++i) if ((int) i != without)
        for (int f = 0; f < rooms[i].kind->h; ++f) for (int c = 0; c < rooms[i].kind->w; ++c) {
            const int x = rooms[i].col + c, y = rooms[i].floor + f;
            if (x >= 0 && x < cols && y >= 0 && y < floors) g[(size_t) y * cols + x] = (int) i;
        }
    return g;
}

int House::below(const std::vector<int>& g, int w, int col, int floor) const {    // modules of its floor with something under them
    if (floor == 0) return w;
    int n = 0;
    for (int c = 0; c < w; ++c) n += g[(size_t) (floor - 1) * cols + col + c] >= 0;
    return n;
}

bool House::best(std::vector<int>& g, int room, int& col, int& floor, const std::function<double(int, int)>& cost) {
    const Kind& k = *rooms[room].kind;
    double least = 1e9;
    for (int f = 0; f + k.h <= floors; ++f) for (int c = 0; c + k.w <= cols; ++c) {
        bool free = true;
        for (int y = 0; free && y < k.h; ++y) for (int x = 0; x < k.w; ++x) if (g[(size_t) (f + y) * cols + c + x] >= 0) { free = false; break; }
        if (!free) continue;
        const double v = cost(c, f) + 7. * (k.w - below(g, k.w, c, f)) / k.w + (k.needs == "ground" && f ? 14 : 0) + (f + k.h > floors - 1 ? 12 : 0) + roll() * .4;
        if (v < least) { least = v; col = c; floor = f; }
    }
    if (least > 1e8) return false;
    for (int y = 0; y < k.h; ++y) for (int x = 0; x < k.w; ++x) g[(size_t) (floor + y) * cols + col + x] = room;
    return true;
}

// How to have b beside a, on the same floor, moving as little as will do.
std::vector<Move> House::beside(int a, int b) {
    std::vector<Move> least;
    double leastCost = 1e9;
    const Room &A = rooms[a], &B = rooms[b];
    for (int side = 0; side < 2; ++side) {
        const int col = side ? A.col + A.kind->w : A.col - B.kind->w;
        if (col < 0 || col + B.kind->w > cols || A.floor + B.kind->h > floors) continue;
        std::vector<int> g = grid(b), out;
        for (int y = 0; y < B.kind->h; ++y) for (int x = 0; x < B.kind->w; ++x) {
            const int o = g[(size_t) (A.floor + y) * cols + col + x];
            if (o >= 0 && std::find(out.begin(), out.end(), o) == out.end()) out.push_back(o);
        }
        for (int& c : g) if (std::find(out.begin(), out.end(), c) != out.end()) c = -1;
        for (int y = 0; y < B.kind->h; ++y) for (int x = 0; x < B.kind->w; ++x) g[(size_t) (A.floor + y) * cols + col + x] = b;
        std::sort(out.begin(), out.end(), [&](int p, int q) { return rooms[p].kind->w * rooms[p].kind->h > rooms[q].kind->w * rooms[q].kind->h; });
        std::vector<Move> moves {{b, col, A.floor}};
        double cost = 5. * out.size() + (std::abs(col - B.col) + 2 * std::abs(A.floor - B.floor)) * .3 + 6. * (B.kind->w - below(g, B.kind->w, col, A.floor)) / B.kind->w + roll();
        bool ok = true;
        for (int o : out) {
            Move m {o, 0, 0};
            const Room& O = rooms[o];
            if (!best(g, o, m.col, m.floor, [&](int c, int f) { return std::abs(c - O.col) + 1.5 * std::abs(f - O.floor) + f * .8 + (std::abs(c * 2 + O.kind->w - cols)) * .15; })) { ok = false; break; }
            moves.push_back(m);
            cost += .4 * (std::abs(m.col - O.col) + 2 * std::abs(m.floor - O.floor));
        }
        if (ok && cost < leastCost) { leastCost = cost; least = moves; }
    }
    return least;
}

// Doors open between two rooms on one floor line, once both have stopped.
void House::doors() {
    for (Room& r : rooms) r.outer[0] = r.outer[1] = true;
    const auto g = grid();
    for (size_t i = 0; i < rooms.size(); ++i) for (int side = 0; side < 2; ++side) {
        const Room& r = rooms[i];
        const int c = side ? r.col + r.kind->w : r.col - 1;
        if (c >= 0 && c < cols && g[(size_t) r.floor * cols + c] >= 0 && !rooms[g[(size_t) r.floor * cols + c]].shut) rooms[i].outer[side] = false;
    }
}

static int nextTo(const House& h, int i, int side) {           // the room through that door, or -1
    const Room& r = h.rooms[i];
    if (r.hand || r.shut) return -1;
    for (size_t o = 0; o < h.rooms.size(); ++o) {
        const Room& n = h.rooms[o];
        if (!n.hand && !n.shut && (int) o != i && n.floor == r.floor && (side ? n.col == r.col + r.kind->w : n.col + n.kind->w == r.col)) return (int) o;
    }
    return -1;
}

// ---------------------------------------------------------------- carrying

void House::carry(const std::vector<Move>& moves, int first) {
    if (loose()) { settle(moves); return; }
    // Two hands, one Wib's and one Wob's, and each takes the next one when it has put the last one down.
    auto todo = std::make_shared<std::deque<Move>>(moves.begin(), moves.end());
    auto next = std::make_shared<int>(first == kWob ? 2 : 1);
    plan.push_back([this, todo, next](double) {
        for (int h : {*next, 3 - *next}) {
            bool busy = false;
            for (const Carry& c : carried) busy = busy || c.hand == h;
            if (busy || todo->empty()) continue;
            const Move m = todo->front();
            Room& r = rooms[m.room];
            if (r.hand) continue;
            todo->pop_front();
            Carry c {m, h, 0, 1, r.x, r.y, (double) (left + m.col * kWide), (double) (ground - (m.floor + r.kind->h) * kTall)};
            const double far = std::hypot(c.x1 - c.x0, 2 * (c.y1 - c.y0));
            if (far < 1) continue;
            c.takes = std::max(1.6, .9 + far / 46);
            r.hand = h; r.z = ++top;
            carried.push_back(c);
            ++count["moved"]; ++count[r.kind->name];
            heard("lift " + r.kind->name + " " + std::to_string(r.kind->w * r.kind->h));
        }
        return todo->empty() && carried.empty();
    });
}

void House::later(double secs) { auto left = std::make_shared<double>(secs); plan.push_back([left](double dt) { return (*left -= dt) <= 0; }); }
void House::then(std::function<void()> f) { plan.push_back([f](double) { f(); return true; }); }
void House::shot(const std::string& what) { if (what != shotNow) { shotNow = what; heard("shot " + what); } }

void House::say(int w, const std::string& text, double secs) {
    said.erase(std::remove_if(said.begin(), said.end(), [&](const Speech& s) { return s.who == w; }), said.end());
    static const char* const names[] = {"wib", "wob", "scramble", "niff", "bartholomew", "mech", "wibbler", "wibbler", "gary"};
    said.push_back({w, text, names[w], secs > 0 ? secs : 2.4 + text.size() * .065});
    who[w].talk = w == kCat || w == kNiff ? 0 : text.size() * .05;
    heard("say " + std::string(names[w]) + " " + text);
}

static std::string hourShape(double h);

// ---------------------------------------------------------------- the director

int House::seatFor(int w, int room) const {
    const auto& s = rooms[room].kind->seats;
    for (int x : s) {
        bool taken = false;
        for (int o = 0; o < kEverybody; ++o) if (o != w && who[o].room == room && std::abs(who[o].to - x) < 10) taken = true;
        if (!taken) return x;
    }
    return s.back();
}

void House::bring(int w, int room, const std::string& item, const std::string& reply, bool go) {
    const int a = who[w].room;
    if (nextTo(*this, a, 0) != room && nextTo(*this, a, 1) != room) {
        const auto moves = beside(a, room);
        if (moves.empty()) return;
        then([this] { shot("wide"); table = false; });
        later(.6);
        carry(moves, w == kWob || w == kBart ? kWob : kWib);
        later(.8);
        for (size_t i = 1; i < moves.size(); ++i) {     // somebody who was in the way
            const int out = moves[i].room;
            int m = -1;
            for (int o : {kWib, kWob, kBart, kCat}) if (o != w && who[o].room == out) m = o;
            if (m < 0 || roll() > .6) continue;
            then([this, m, out] {
                shot("room " + rooms[out].kind->name);
                say(m, aside(m));
            });
            later(5);
            break;
        }
    }
    then([this, a, room] { shot("pair " + rooms[a].kind->name + " " + rooms[room].kind->name); });
    later(1.4);
    if (!item.empty()) {
        then([this, w, room, item] {
            const Room& r = rooms[room];
            Thing t;
            t.art = item; t.to = w; t.on = true;
            t.x = r.x + r.W() / 2; t.y = r.y + r.H() - 6;
            things.push_back(t);
            heard("pass " + item);
        });
        plan.push_back([this](double) { return things.empty(); });
        later(.5);
    }
    if (go) {
        then([this, w, room] {
            const Being& b = who[w];
            count["steps"] += 4; (void) b;
            who[w].way = {room};
            who[w].holds.clear();
        });
        plan.push_back([this, w, room](double) { return who[w].room == room && std::abs(who[w].x - who[w].to) < .6; });
        later(.6);
    }
    then([this, w, reply] { say(w, reply); });
    later(3.2 + reply.size() * .06);
    if (roll() < .22 && w != kCat && who[kCat].room >= 0) {
        then([this] { shot("room " + rooms[who[kCat].room].kind->name); });
        later(1.2);
        then([this] { say(kCat, aside(kCat)); });
        later(4.2);
    }
    then([this] { shot("wide"); });
}

std::string House::aside(int w) {
    auto one = [&](const auto& lines) { return std::string(lines[dice() % (sizeof lines / sizeof lines[0])]); };
    return w == kWib ? one(kMovedWib) : w == kWob ? one(kMovedWob) : w == kBart ? one(kMovedBart) : one(kCatLines);
}

// In the afternoon the garden is carried to the one who lives outside, and it is not much of a garden after that.
void House::gary() {
    const int garden = find("garden");
    if (garden < 0 || W < 300) return;
    ++count["garden eaten"];
    const auto& g = kGarys[dice() % (sizeof kGarys / sizeof kGarys[0])];
    then([this] { shot("gary"); });
    later(2.5);
    then([this] { say(kDonkey, "mm."); });
    later(3);
    then([this, g] { shot("room " + rooms[who[kWib].room].kind->name); say(kWib, g.wib); });
    later(4);
    then([this, g] { shot("room " + rooms[who[kWob].room].kind->name); say(kWob, g.wob); });
    later(5);
    then([this, garden] {
        shot("wide");
        std::deque<Step> tail;
        tail.swap(plan);
        carry(into(garden, cols - rooms[garden].kind->w, 0), kWib);
        for (auto& k : tail) plan.push_back(k);
    });
    later(1.5);
    then([this] { shot("gary"); });
    later(4);
    then([this] { count["garden eaten"] = 2; heard("munch"); });
    later(5);
    then([this] { say(kDonkey, "mm."); });
    later(3.5);
    then([this] { shot("room " + rooms[who[kCat].room].kind->name); });
    later(1);
    then([this, g] { say(kCat, g.cat); });
    later(4.5);
    then([this] { shot("wide"); });
}

void House::act(int n) {
    const Ask& a = kAsks[n];
    const int room = find(a.room), from = who[a.who].room;
    recent.push_back(n);
    if (recent.size() > 60) recent.pop_front();
    ++count["asked"];
    then([this, a, from] { shot("room " + rooms[from].kind->name); });
    later(1.6);
    then([this, a] { say(a.who, a.why); });
    later(2.6 + std::string(a.why).size() * .06);
    then([this, a, from, room] {
        const std::string line = "put " + rooms[room].kind->title + " and " + rooms[from].kind->title + " side by side";
        said.clear();
        said.push_back({a.who, line, "F9", 2.2 + line.size() * .055, 0, true});
        heard("ask " + line);
        if (understand) {
            const auto got = understand(line);
            ++count[got.first.empty() ? "misheard" : "understood"];
        }
    });
    later(3.0 + 40 * .055);
    then([this] { said.clear(); });
    then([this, a, room] {
        // The rest is worked out from where everything is by then.
        std::deque<Step> tail;
        tail.swap(plan);
       
        bring(a.who, room, a.thing, a.then, a.go);
        for (auto& s : tail) plan.push_back(s);
    });
}

void House::choose() {
    const double h = hour();
    // A hand can stop anything half way. What is still out goes home first.
    if (loose()) { tile(hourShape(h)); return; }
    for (size_t i = 0; i < rooms.size(); ++i) if (rooms[i].shut) {
        choose("Open " + rooms[i].kind->title);
        then([this, i] { rooms[i].shut = false; heard("open " + rooms[i].kind->name); doors(); });
        return;
    }
    // The big ones have their hours; the odd ones come when it has been quiet.
    const double set = sunset(), rise = sunrise();
    const struct { const char* name; double from, to; } day[] = {
        {"dawn", rise - .3, rise + .5}, {"work", std::max(9., rise + .8), 11}, {"lunch", 12.4, 13.5}, {"sunset", set - .7, set + .1}, {"supper", 19, 20}, {"night", 22.6, 23.9}, {"mirror", 3.5, 3.9}};
    for (int i = 0; i < 7; ++i) if (h >= day[i].from && h < day[i].to && shape != i) { shape = i; formation(day[i].name); return; }
    if (h >= 14 && h < 15 && !count.count("garden eaten")) { gary(); return; }
    if (clock > nextShape && h > 6.6 && h < 23) {
        nextShape = clock + 600 + roll() * 600;
        static const char* const odd[] = {"close", "us", "cascade", "plug", "flat", "tall", "long", "gap"};
        for (const Room& r : rooms) if (r.plugged) { formation("unplug"); return; }
        formation(odd[oddly < 5 ? oddly : dice() % 8]);
        ++oddly;
        return;
    }
    const bool night = h < 6.4 || h > 23.4;
    std::vector<int> can;
    for (int i = 0; i < kAskCount; ++i) {
        const Ask& a = kAsks[i];
        const int room = find(a.room);
        if (h < a.from || h > a.to || room < 0 || who[a.who].room < 0 || who[a.who].room == room || (who[a.who].asleep && a.who != kCat)) continue;
        if (std::find(recent.begin(), recent.end(), i) != recent.end()) continue;
        bool same = false;
        for (size_t k = recent.size() > 3 ? recent.size() - 3 : 0; k < recent.size(); ++k) same = same || std::string(kAsks[recent[k]].room) == a.room;
        if (!same) can.push_back(i);
    }
    if (night) {                                    // the house turns over in its sleep
        const int r = (int) (dice() % rooms.size());
        if (roll() < .5 && rooms[r].kind->w * rooms[r].kind->h < 3) {
            const auto moves = beside(r, find("spare") >= 0 ? find("spare") : r);
            if (r != find("spare") && !moves.empty()) { carry({moves[0]}, 0); if (moves.size() > 1) carry({moves.begin() + 1, moves.end()}, 0); }
        }
        return;
    }
    if (!can.empty()) act(can[dice() % can.size()]);
}

bool House::ask(int w, const std::string& name) {
    const int room = find(name);
    if (room < 0 || who[w].room < 0 || who[w].room == room || loose()) return false;
    pointing = false; menuAt = -2;
    plan.clear(); said.clear();
    plan.push_back([this](double) { return carried.empty(); });
    then([this, w, room] { std::deque<Step> t; t.swap(plan); bring(w, room, "", "that's it. thank you.", false); });
    return true;
}

// ---------------------------------------------------------------- the desk's own moves

// Turbo Vision's Window menu as the desk has it, and under it the rooms that are shut.
std::vector<std::string> House::menu() const {
    std::vector<std::string> m {"Text Editor", "Browser|Ctrl-B", "Terminal", "Pause or Play Terminal|Alt-P", "Grab Keyboard (Terminal)", "Open Text File (Transparent)...", "-", "Cascade", "Tile", "Send to Back", "-", "Next|F6", "Previous|Shift-F6", "-", "Close|Alt-F3", "Close All"};
    bool line = false;
    for (const Room& r : rooms) if (r.shut && !about) for (int k = 0; k < 2; ++k) { if (k && r.kind->w * r.kind->h > 1) break; if (!line) m.push_back("-"); line = true; m.push_back(k ? "Calculator" : "Open " + r.kind->title); }
    for (const Room& r : rooms) if (r.plugged && !r.shut) { if (!line) m.push_back("-"); line = true; m.push_back("Open " + r.kind->title); }
    return m;
}

void House::point(double x, double y, double secs) {
    auto from = std::make_shared<std::array<double, 3>>(std::array<double, 3> {{-1, 0, 0}});
    plan.push_back([this, x, y, secs, from](double dt) {
        auto& f = *from;
        if (f[0] < 0) { if (!pointing) { px = std::min(W - 8., x + 34); py = std::min(H - 6., y + 16); pointing = true; } f = {{0, px, py}}; }
        f[0] += dt / secs;
        const double k = std::min(1., f[0]), e = k * k * (3 - 2 * k);
        px = f[1] + (x - f[1]) * e; py = f[2] + (y - f[2]) * e;
        return k >= 1;
    });
}
void House::click() { later(.25); then([this] { heard("click"); }); later(.12); }

void House::choose(const std::string& item) {
    then([this] { shot("menu"); });
    later(.5);
    point(23, 0, .9);
    click();
    then([this] { menuAt = -1; });
    later(.5);
    plan.push_back([this, item, at = std::make_shared<double>(-.6)](double dt) {        // down the rows to the one that is wanted
        const auto m = menu();
        const int to = (int) (std::find(m.begin(), m.end(), item) - m.begin());
        *at = std::min((double) to, *at + dt * 11);
        menuAt = std::max(0, (int) *at);
        if (menuAt < (int) m.size() && m[menuAt] == "-") ++menuAt;
        px = 30; py = 2 + *at;
        return *at >= to;
    });
    later(.45);
    click();
    then([this] { menuAt = -2; shot("wide"); });
    later(.35);
    then([this] { pointing = false; });
}

// Every window in a row down the desk, the big ones underneath, each with its title showing.
void House::cascade(bool opening) {
    then([this, opening] {
        std::vector<int> order;
        for (size_t i = 0; i < rooms.size(); ++i) order.push_back((int) i);
        std::shuffle(order.begin(), order.end(), dice);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return rooms[a].kind->w * rooms[a].kind->h > rooms[b].kind->w * rooms[b].kind->h; });
        const double n = order.size(), dx = std::min(12., (W - 60.) / n), dy = std::min(3., (H - 26.) / n);
        for (size_t k = 0; k < order.size(); ++k) {
            Room& r = rooms[order[k]];
            Glide q;
            q.room = order[k]; q.x1 = 3 + std::floor(k * dx); q.y1 = 1 + std::floor(k * dy);
            q.wait = k * (opening ? .24 : .17); q.takes = opening ? .01 : .75;
            if (opening) { r.x = q.x1; r.y = q.y1; }
            r.downTo = 1;
            glides.push_back(q);
        }
    });
    plan.push_back([this](double) { return glides.empty(); });
}

// From wherever they are to a place of their own.
void House::settle(const std::vector<Move>& all) {
    double wait = 0;
    std::vector<char> in(rooms.size(), 0);
    std::vector<Move> moves = all;
    for (const Move& m : all) in[m.room] = 1;
    for (size_t i = 0; i < rooms.size(); ++i) if (!in[i]) moves.push_back({(int) i, rooms[i].col, rooms[i].floor});
    std::stable_sort(moves.begin(), moves.end(), [](const Move& a, const Move& b) { return a.floor < b.floor; });
    for (const Move& m : moves) {
        Glide q;
        q.room = m.room; q.col = m.col; q.floor = m.floor;
        q.x1 = left + m.col * kWide; q.y1 = ground - (m.floor + rooms[m.room].kind->h) * kTall;
        q.wait = wait; q.takes = .8;
        wait += .15;
        glides.push_back(q);
    }
}

void House::tile(const std::string& shape) {
    then([this, shape] {
        std::deque<Step> tail;
        tail.swap(plan);
        arrange(shape);
        for (auto& k : tail) plan.push_back(k);
    });
    plan.push_back([this](double) { return glides.empty(); });
    then([this] { active = -1; });
}

void House::flat() {
    then([this] { heard("roll"); for (Room& r : rooms) { r.hand = 4; r.downTo = 0; } });
    later(1.6);
    then([this] {
        std::vector<int> order;
        for (size_t i = 0; i < rooms.size(); ++i) order.push_back((int) i);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return rooms[a].y > rooms[b].y; });
        for (size_t k = 0; k < order.size(); ++k) { const Room& r = rooms[order[k]]; Glide q; q.room = order[k]; q.x1 = std::floor((cols * kWide - r.W()) / 2.) + left; q.y1 = ground - 1. - k; q.wait = k * .16; q.takes = .7; glides.push_back(q); }
    });
    plan.push_back([this](double) { return glides.empty(); });
}

static std::string hourShape(double h) { return h < 6 || h > 22.5 ? "night" : h < 9 ? "dawn" : h < 12 ? "work" : h < 14 ? "lunch" : "work"; }

// It is shut, there is a hole, and it has to be opened again.
void House::closing(int room, bool plug) {
    const struct { const char* a; const char* b; const char* cat; } k = [&] {
        const auto& s = kShut[dice() % (sizeof kShut / sizeof kShut[0])]; const auto& c = kPlug[dice() % (sizeof kPlug / sizeof kPlug[0])];
        return plug ? decltype(k) {c.a, c.b, c.cat} : decltype(k) {s.a, s.b, s.cat};
    }();
    then([this] { shot("wide"); });
    later(3.5);
    then([this, k] { shot("room " + rooms[who[kWob].room].kind->name); say(kWob, k.a); });
    later(4);
    then([this, k] { shot("room " + rooms[who[kWib].room].kind->name); say(kWib, k.b); });
    later(4);
    choose(plug ? "Calculator" : "Open " + rooms[room].kind->title);
    then([this, room, plug] { rooms[room].shut = false; rooms[room].plugged = plug; rooms[room].z = ++top; heard("open " + rooms[room].kind->name); doors(); if (plug) { who[kCat].asleep = false; who[kCat].way = {room}; } });
    later(plug ? 4 : 2);
    then([this] { shot("room " + rooms[who[kCat].room].kind->name); });
    later(1);
    then([this, k] { say(kCat, k.cat); });
    later(4.5);
    then([this] { shot("wide"); });
}

bool House::shutBy(int room) {
    if (room < 0 || room >= (int) rooms.size() || !plan.empty() || rooms[room].hand || rooms[room].shut || W < 300) return false;
    for (int w : {kWib, kWob, kCat}) if (who[w].room == room) { say(w, w == kCat ? "no." : "excuse us. we're in."); return false; }
    rooms[room].shut = true;
    heard("shut " + rooms[room].kind->name);
    closing(room);
    return true;
}

void House::start(const std::string& name) {
    plan.clear(); said.clear();
    table = false;
    if (name == "open") {                           // an empty desk, and what it is called
        for (Room& r : rooms) { r.shut = true; r.hand = 4; }
        shotNow = "about"; heard("shot about");
        later(1.6);
        then([this] { about = true; heard("open about"); });
        later(4.2);
        point(W / 2. + 1, H / 2. + 8, 1.1);
        click();
        then([this] { about = pointing = false; heard("shut about"); shot("wide"); });
        later(.9);
        cascade(true);
        later(2.2);
        choose("Tile");
        tile(hourShape(hour()));
        later(3);
        return;
    }
    if (name == "unplug") {                         // the calculator goes and the room comes back
        for (size_t i = 0; i < rooms.size(); ++i) if (rooms[i].plugged) {
            choose("Open " + rooms[i].kind->title);
            then([this, i] { rooms[i].plugged = false; heard("open " + rooms[i].kind->name); });
            later(3);
        }
        return;
    }
    if (name == "close" || name == "plug") {
        std::vector<int> can;
        for (const char* n : {"loo", "spare", "pantry", "door"}) { const int i = find(n); bool in = i < 0; for (const Being& b : who) in = in || b.room == i; if (!in) can.push_back(i); }
        if (can.empty()) return;
        const int room = can[dice() % can.size()];
        then([this, room] { shot("room " + rooms[room].kind->name); });
        later(1.6);
        point(rooms[room].x + 3, rooms[room].y, 1.5);
        then([this, room] { active = room; });
        later(.5);
        click();
        then([this, room] { rooms[room].shut = true; active = -1; pointing = false; heard("shut " + rooms[room].kind->name); });
        later(1.8);
        closing(room, name == "plug");
        return;
    }
    const Trick* t = nullptr;
    int of = 0;
    for (const Trick& k : kTricks) if (name == k.name && roll() * ++of < 1) t = &k;
    if (!t) return;
    then([this, t] { shot("room " + rooms[who[t->who1].room].kind->name); });
    later(1.5);
    then([this, t] { say(t->who1, t->a); });
    later(4);
    then([this, t] { shot("room " + rooms[who[t->who2].room].kind->name); say(t->who2, t->b); });
    later(4.4);
    if (name == "cascade") { choose("Cascade"); cascade(false); } else { then([this] { shot("wide"); }); later(.8); flat(); }
    later(name == "flat" ? 1.2 : 2.5);
    if (name == "flat") { then([this] { shot("stack"); }); later(2.5); }
    then([this, t] { say(kCat, t->cat); });
    later(5.5);
    choose("Tile");
    tile(hourShape(hour()));
    later(3);
}

bool House::formation(const std::string& name) {
    if (W >= 300 && (name == "open" || name == "cascade" || name == "flat" || name == "close" || name == "plug" || name == "unplug")) {
        if (!carried.empty() || loose()) return false;
        start(name);
        return true;
    }
    if (loose()) return false;
    const Shape* s = nullptr;
    int of = 0;
    for (const Shape& k : kShapes) if (name == k.name && roll() * ++of < 1) s = &k;
    if (!s || !carried.empty()) return false;
    plan.clear(); said.clear();
    table = false;
    then([this] { shot("wide"); });
    then([this, s] { if (s->who1 >= 0) { shot("room " + rooms[who[s->who1].room].kind->name); } });
    later(1.5);
    if (s->who1 >= 0) {
    then([this, s] { say(s->who1, s->a); });
    later(4);
    }
    if (s->who2 >= 0) then([this, s] { { shot("room " + rooms[who[s->who2].room].kind->name); say(s->who2, s->b); } });
    later(4.4);
    then([this, name] { shot("wide"); heard("shape " + name); std::deque<Step> t; t.swap(plan); arrange(name); for (auto& k : t) plan.push_back(k); });
    later(2);
    then([this, name] { if (name == "supper") { table = true; heard("table"); } });
    later(name == "us" ? 14 : 6);
    if (s->who3 >= 0) {
        then([this, s] { shot("room " + rooms[who[s->who3].room].kind->name); });
        later(1.2);
        then([this, s] { say(s->who3, s->c); });
        later(5);
        then([this] { shot("wide"); });
    }
    return true;
}

// Two shapes are the whole house at once, room by room. In "us" it has two heads up, three legs, and them for eyes.
static const struct { const char* room; int col, floor; } kUs[] = {
    {"studio", 0, 5}, {"telly", 0, 4}, {"clock", 2, 4}, {"stairs", 5, 4}, {"study", 6, 5}, {"wibblers", 6, 4}, {"bedroom", 0, 3}, {"garden", 3, 3}, {"dining", 5, 3},
    {"library", 0, 1}, {"bath", 2, 2}, {"weather", 4, 2}, {"flat", 6, 1}, {"pantry", 2, 1}, {"laundry", 3, 1}, {"loo", 4, 1}, {"spare", 5, 1}, {"boiler", 1, 0}, {"kitchen", 3, 0}, {"door", 6, 0}};

// Every room's place in one of the shapes, then the carrying.
void House::arrange(const std::string& name) {
    if (name == "mirror" || name == "us") {
        std::vector<Move> all;
        if (name == "mirror") for (size_t i = 0; i < rooms.size(); ++i) all.push_back({(int) i, cols - rooms[i].kind->w - rooms[i].col, rooms[i].floor});
        else if (cols >= 10 && floors >= 6) for (const auto& u : kUs) all.push_back({find(u.room), u.col + 1, u.floor});
        // Whoever has moved house since takes the place of an eye with them.
        for (int w : {kWib, kWob}) if (name == "us") {
            const int here = who[w].room, eye = find(w == kWib ? "studio" : "study");
            if (here == eye || here < 0 || rooms[here].kind->w != 2 || rooms[here].kind->h != 1) continue;
            Move *a = nullptr, *b = nullptr;
            for (Move& m : all) { if (m.room == here) a = &m; if (m.room == eye) b = &m; }
            if (a && b) std::swap(a->room, b->room);
        }
        all.erase(std::remove_if(all.begin(), all.end(), [&](const Move& m) { return m.room < 0 || (rooms[m.room].col == m.col && rooms[m.room].floor == m.floor); }), all.end());
        std::shuffle(all.begin(), all.end(), dice);
        carry(all, kWob);
        return;
    }
    std::vector<int> g((size_t) cols * floors, -1), order;
    auto lived = [&](int i) { return who[kWib].room == i || who[kWob].room == i || who[kCat].room == i; };
    auto weight = [&](int i) {
        const Kind& k = *rooms[i].kind;
        double v = -k.w * k.h * .5;
        if (k.needs == "ground") v -= 3;
        if ((name == "night" && (k.name == "bedroom" || k.name == "boiler")) || (name == "lunch" && k.name == "kitchen") || (name == "supper" && k.name == "dining")) v -= 20;
        if (lived(i)) v -= name == "sunset" || name == "dawn" || name == "supper" || name == "night" ? 12 : 1;
        if (name == "long" && k.h > 1) v -= 6;
        return v;
    };
    for (size_t i = 0; i < rooms.size(); ++i) order.push_back((int) i);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return weight(a) < weight(b); });
    const double mid = cols / 2. - .3, at = std::max(1., mid - 1 + roll() * 2);
    std::vector<Move> moves;
    for (int i : order) {
        const Kind& k = *rooms[i].kind;
        Move m {i, rooms[i].col, rooms[i].floor};
        best(g, i, m.col, m.floor, [&](int c, int f) {
            const double cx = c + k.w / 2., cy = f + k.h / 2.;
            double v = 0;
            if (name == "sunset") v = (lived(i) ? 5 : .8) * c + f * .7;
            else if (name == "dawn") v = (lived(i) ? 5 : .8) * (cols - c - k.w) + f * .7;
            else if (name == "supper") v = f * 5 + std::abs(cx - mid) * (lived(i) ? .8 : .5);
            else if (name == "night") v = std::hypot((cx - mid) * 1.15, cy - .5) * 3;
            else if (name == "lunch") v = std::hypot(cx - mid, (cy - 1.5) * 1.4) * 2;
            else if (name == "tall") v = std::abs(cx - at) * 6 + f * .4;
            else if (name == "long") v = f * 7 + std::abs(cx - mid) * .4;
            else if (name == "gap") v = f * .9 + std::abs(cx - mid) * .3 + (std::hypot(cx - mid, (cy - 2) * 1.2) < 1.9 ? 40 : 0);
            else v = f * 1.3 + std::abs(cx - mid) * .55;
            if (k.needs == "sun" && f + k.h < 3) v += 1.5;
            return v;
        });
        if (m.col != rooms[i].col || m.floor != rooms[i].floor) moves.push_back(m);
        else if (rooms[i].x == 0 && rooms[i].y == 0) moves.push_back(m);
    }
    std::shuffle(moves.begin(), moves.end(), dice);
    if (rooms[0].x == 0 && rooms[0].y == 0) { for (const Move& m : moves) carried.push_back({m, 1, 0, 1, 0, 0, 0, 0}); return; }
    carry(moves, kWob);
}

// ---------------------------------------------------------------- by hand

void House::hold(int room, bool on, double x, double y) {
    if (room < 0 || room >= (int) rooms.size()) return;
    Room& r = rooms[room];
    if (r.hand == 1 || r.hand == 2) return;
    if (on && r.hand != 3) { r.hand = 3; r.z = ++top; if (loose()) active = room; }
    r.push = std::max(-60., std::min(60., (x - r.x) * 12));
    r.x = x; r.y = y;
}

std::vector<Move> House::into(int room, int col, int floor) {
    const Room& r = rooms[room];
    std::vector<int> g = grid(room), out;
    for (int y = 0; y < r.kind->h; ++y) for (int x = 0; x < r.kind->w; ++x) {
        const int o = g[(size_t) (floor + y) * cols + col + x];
        if (o >= 0 && std::find(out.begin(), out.end(), o) == out.end()) out.push_back(o);
    }
    for (int& c : g) if (std::find(out.begin(), out.end(), c) != out.end()) c = -1;
    for (int y = 0; y < r.kind->h; ++y) for (int x = 0; x < r.kind->w; ++x) g[(size_t) (floor + y) * cols + col + x] = room;
    std::vector<Move> moves {{room, col, floor}};
    for (int o : out) {
        Move k {o, rooms[o].col, rooms[o].floor};
        const Room& O = rooms[o];
        best(g, o, k.col, k.floor, [&](int c, int f) { return std::abs(c - O.col) + 1.5 * std::abs(f - O.floor) + f; });
        moves.push_back(k);
    }
    return moves;
}

bool House::drop(int room, double x, double y) {
    if (room < 0 || room >= (int) rooms.size()) return false;
    Room& r = rooms[room];
    if (loose()) { r.hand = 4; r.push = 0; r.x = x; r.y = y; return true; }        // everything is out: leave it where it is put
    const double c0 = (x - left) / kWide, f0 = (ground - y) / kTall - r.kind->h;
    r.hand = 0;
    // To the nearest place there is, and what was there makes room.
    const std::vector<Move> moves = into(room, std::max(0, std::min(cols - r.kind->w, (int) std::lround(c0))), std::max(0, std::min(floors - r.kind->h, (int) std::lround(f0))));
    ++count["by hand"];
    plan.clear(); said.clear(); pointing = false; menuAt = -2;
    carry(moves, kWib);
    wait = 6;
    return true;
}

// ---------------------------------------------------------------- hours and sun

double House::hour() const {
    const std::time_t t = (std::time_t) now();
    const std::tm* l = std::localtime(&t);
    return l->tm_hour + l->tm_min / 60. + (l->tm_sec + (now() - std::floor(now()))) / 3600.;
}
static double season(double epoch) { const std::time_t t = (std::time_t) epoch; return std::cos((std::localtime(&t)->tm_yday + 10) / 365.25 * 2 * M_PI); }
double House::sunrise() const { return 6.4 + 1.5 * season(now()); }
double House::sunset() const { return 18.2 - 1.7 * season(now()); }
double House::sunHeight() const { const double h = hour(), a = sunrise(), b = sunset(); return std::sin((h - a) / (b - a) * M_PI) * (h > a - 1.2 && h < b + 1.2 ? 1 : 0) - (h <= a - 1.2 || h >= b + 1.2 ? .4 : 0); }

// ---------------------------------------------------------------- light

// What comes through a door is worked out properly: a line from the lamp to the cell has to go through the hole in the wall.
void House::light(Room& r, int me) {
    const int w = r.W(), h = r.H(), floorRow = h - 2;
    std::fill(r.warm.begin(), r.warm.end(), 0.f);
    const double high = sunHeight(), hr = hour(), noon = (sunrise() + sunset()) / 2;
    const double day = std::max(0., std::min(1., high * 2.2 + .25)) * (1 - .45 * cloud);
    std::fill(r.cool.begin(), r.cool.end(), (float) (.46 * day));
    auto shine = [&](const Lamp& l, double lx, double ly, double strength, int side, double hole) {
        if (l.on * strength < .02) return;
        const bool cold = l.kind == 'g';
        for (int y = 1; y < h - 1; ++y) for (int x = 1; x < w - 1; ++x) {
            const double dx = x - lx, dy = 2 * (y - ly), d = std::sqrt(dx * dx + dy * dy);
            if (d > l.reach) continue;
            if (side >= 0) {                    // from next door
                const double wall = side ? w - .5 : -.5, k = (wall - lx) / (x - lx), yy = ly + (y - ly) * k;
                if (yy < floorRow - hole + 1 || yy > floorRow + 1) continue;
            }
            double v = l.on * strength * std::pow(1 - d / l.reach, .8);
            if (l.kind == 'l') v *= y < ly ? .5 : 1.25;
            if (l.kind == 'f' && y > ly + 3) v *= .6;
            (cold ? r.cool : r.warm)[(size_t) y * w + x] += (float) v;
        }
    };
    auto each = [&](const Room& n, double ox, double oy, int side, double hole) {
        for (const Lamp& l : n.lamps) {
            if (l.kind == 'n') continue;
            const double cord = l.kind == 'l' ? 1 + l.drop : 0;
            const double lx = l.x + 1 + std::sin(l.swing) * cord * 2 + ox, ly = l.kind == 'l' ? 1 + std::cos(l.swing) * cord + oy : l.drop + 1 + oy;
            shine(l, lx, ly, side < 0 ? 1 : .85, side, hole);
        }
    };
    each(r, 0, 0, -1, 0);
    for (int side = 0; side < 2; ++side) {
        const int o = nextTo(*this, me, side);
        if (o >= 0 && r.door[side] > 1) each(rooms[o], rooms[o].x - r.x, rooms[o].y - r.y, side, r.door[side]);
    }
    // The sun: from the right in the morning, the left in the evening, low at both ends, through every open door in line.
    if (high > .01 && !r.hand) {
        const bool fromRight = hr < noon;
        const int s = fromRight ? 1 : 0;
        const double slope = std::tan(std::min(1.2, high * 1.15 + .06)) * .5, strong = .95 * (1 - .8 * cloud);
        const bool glass = r.kind->name == "garden";
        const int g0 = glass && grid()[(size_t) std::min(floors - 1, r.floor + 1) * cols + r.col] < 0;
        for (int y = 1; y < h - 1; ++y) for (int x = 1; x < w - 1; ++x) {
            if (glass && g0) { r.warm[(size_t) y * w + x] += (float) (.62 * strong * (x % 6 ? 1 : .5)); continue; }
            double gy = r.y + y, gx = r.x + x;
            int in = me;
            bool lit = false;
            for (int hops = 0; hops < 7; ++hops) {
                const Room& n = rooms[in];
                const double wall = fromRight ? n.x + n.W() : n.x;
                gy -= std::abs(wall - gx) * slope; gx = wall;
                const double low = n.y + n.H() - 1;
                const int o = nextTo(*this, in, s);
                if (o >= 0) { if (gy < low - n.door[s] || gy > low) break; in = o; continue; }
                lit = n.outer[s] && gy > low - 11 && gy < low - 4;
                break;
            }
            if (lit) r.warm[(size_t) y * w + x] += (float) strong;
        }
    }
}

// ---------------------------------------------------------------- the family

std::vector<int> House::route(int from, int to) const {
    std::vector<int> prev(rooms.size(), -2);
    std::deque<int> q {from};
    prev[from] = -1;
    const auto g = grid();
    while (!q.empty() && prev[to] == -2) {
        const int i = q.front(); q.pop_front();
        const Room& r = rooms[i];
        std::vector<int> near;
        for (int s = 0; s < 2; ++s) { const int o = nextTo(*this, i, s); if (o >= 0) near.push_back(o); }
        for (int c = 0; c < r.kind->w; ++c) for (int f : {r.floor - 1, r.floor + r.kind->h}) if (f >= 0 && f < floors) { const int o = g[(size_t) f * cols + r.col + c]; if (o >= 0) near.push_back(o); }
        for (int o : near) if (prev[o] == -2 && !rooms[o].hand) { prev[o] = i; q.push_back(o); }
    }
    std::vector<int> way;
    if (prev[to] == -2) return way;
    for (int i = to; i != from; i = prev[i]) way.insert(way.begin(), i);
    return way;
}

void House::catThinks() {                       // the warmest bit of floor there is
    Being& c = who[kCat];
    if (c.room < 0 || !c.way.empty() || rooms[c.room].hand) return;
    int room = c.room, at = (int) c.x;
    auto warmth = [&](int i, int x) { const Room& r = rooms[i]; double v = 0; for (int k = 0; k < 9; ++k) v += r.warm[(size_t) (r.H() - 3) * r.W() + std::min(r.W() - 2, x + 1 + k)]; return v / 9; };
    double most = warmth(room, at) + .16;
    for (size_t i = 0; i < rooms.size(); ++i) for (int x = 2; x + 14 < rooms[i].W(); x += 3) {
        bool taken = rooms[i].hand;
        for (int o = 0; o < kEverybody; ++o) if (o != kCat && who[o].room == (int) i && who[o].x > x - (o == kBart ? 20 : 12) && who[o].x < x + 13) taken = true;
        const double v = warmth((int) i, x) - ((int) i == c.room ? 0 : .06);
        if (!taken && v > most) { most = v; room = (int) i; at = x; }
    }
    if (room == c.room) { c.to = at; return; }
    const auto way = route(c.room, room);
    if (way.empty()) return;
    c.way.assign(way.begin(), way.end());
    c.to = at; c.asleep = false;
}

void House::family(double dt) {
    const double h = hour();
    const bool bed = h > 23.2 || h < 6.4;
    for (int w = 0; w < kEverybody; ++w) {
        Being& b = who[w];
        if (b.room < 0) continue;
        b.talk = std::max(0., b.talk - dt);
        b.blink -= dt;
        if (b.blink < -.14) b.blink = 2 + roll() * 5;
        if (w != kCat) b.asleep = bed && (w > kWob || rooms[b.room].kind->name == "bedroom" || plan.empty());
        if (rooms[b.room].hand) continue;
        const double pace = w == kCat ? 15 : 11;
        if (!b.way.empty()) {                   // towards the door, or up through the ceiling if it is the cat
            const int o = b.way.front();
            const Room &r = rooms[b.room], &n = rooms[o];
            b.asleep = false; b.still = 0;
            if (n.hand) continue;
            const bool level = n.floor == r.floor;
            const double span = w == kCat ? 9 : 11;
            const double door = level ? (n.x > r.x ? r.W() - 1. : -span) : std::max(2., std::min(r.W() - 14., n.x + n.W() / 2 - r.x));
            const double go = door - b.x;
            if (std::abs(go) > pace * dt) { b.x += (go > 0 ? 1 : -1) * pace * dt; continue; }
            b.x += r.x - n.x + (level ? (n.x > r.x ? 0 : 0) : 0);
            if (level) b.x = n.x > r.x ? -span + 1 : n.W() - 2;
            else { b.x = std::max(2., std::min(n.W() - 12., b.x)); b.hop = .5; }
            b.room = o; b.way.pop_front();
            if (w == kCat) ++count["cat rooms"];
            if (b.way.empty() && w != kCat) b.to = seatFor(w, o);
        } else {
            const double go = b.to - b.x;
            if (std::abs(go) > .5) { b.x += (go > 0 ? 1 : -1) * std::min(std::abs(go), pace * dt); b.still = 0; }
            else { b.x = b.to; b.still += dt; if (w == kCat) b.asleep = b.still > 12; }
        }
        b.hop = std::max(0., b.hop - dt);
    }
}

// ---------------------------------------------------------------- time goes by

void House::step(double dt) {
    since += dt; clock += dt;
    const double hr = hour();
    const std::time_t tt = (std::time_t) now();
    const int yday = std::localtime(&tt)->tm_yday;
    if (dayOf >= 0 && yday != dayOf) { count.clear(); heard("day"); }
    dayOf = yday;

    for (size_t i = 0; i < carried.size();) {
        Carry& c = carried[i];
        Room& r = rooms[c.m.room];
        c.t += dt / c.takes;
        const double k = std::min(1., c.t), e = k * k * (3 - 2 * k), x = c.x0 + (c.x1 - c.x0) * e, lift = std::sin(k * M_PI) * std::min(6., c.takes);
        r.push = (x - r.x) / std::max(dt, 1e-3);
        r.x = x; r.y = std::max(0., c.y0 + (c.y1 - c.y0) * e - lift);
        if (k >= 1) {
            r.col = c.m.col; r.floor = c.m.floor; r.hand = 0; r.push = 0;
            place(r);
            for (double& f : r.flow) f += (roll() - .5) * 3;
            heard("dock " + r.kind->name + " " + std::to_string(r.kind->w * r.kind->h));
            carried.erase(carried.begin() + i);
            doors();
        } else ++i;
    }
    for (size_t i = 0; i < glides.size();) {
        Glide& q = glides[i];
        Room& r = rooms[q.room];
        if ((q.wait -= dt) > 0) { ++i; continue; }
        if (!q.going) {
            q.going = true; q.x0 = r.x; q.y0 = r.y;
            if (r.shut) { r.shut = false; heard("open " + r.kind->name); } else heard("flick " + r.kind->name);
            r.hand = 4; r.z = ++top; active = q.room;
            if (q.col >= 0) r.downTo = 1;
        }
        q.t += dt / q.takes;
        const double k = std::min(1., q.t), e = 1 - (1 - k) * (1 - k) * (1 - k), x = std::round(q.x0 + (q.x1 - q.x0) * e);
        r.push = std::max(-60., std::min(60., (x - r.x) / dt));
        r.x = x; r.y = std::round(q.y0 + (q.y1 - q.y0) * e);
        if (k < 1) { ++i; continue; }
        r.push = 0;
        if (q.col >= 0) { r.col = q.col; r.floor = q.floor; r.hand = 0; place(r); heard("snap " + r.kind->name); }
        glides.erase(glides.begin() + (long) i);
        if (glides.empty()) doors();
    }
    for (Room& r : rooms) r.down += std::max(-3 * dt, std::min(3 * dt, r.downTo - r.down));
    const bool evening = hr > sunset() - .4 && hr < 22.7;
    for (size_t i = 0; i < rooms.size(); ++i) {
        Room& r = rooms[i];
        for (int s = 0; s < 2; ++s) {
            const double want = nextTo(*this, (int) i, s) >= 0 && carried.empty() && glides.empty() ? 9 : 0;
            r.door[s] += std::max(-26 * dt, std::min(9 * dt, want - r.door[s]));
        }
        bool in = false;
        for (int w : {kWib, kWob, kBart, kMech, kWibbler, kNiff}) in = in || (who[w].room == (int) i && !who[w].asleep);
        r.empty = in ? 0 : r.empty + dt;
        const std::string& n = r.kind->name;
        for (Lamp& l : r.lamps) {
            const double want = l.kind == 'l' ? (r.hand ? .55 : r.empty < 25 ? 1 : evening && (i * 7 + (int) (hr * 2) * 3) % 10 < 6 ? .8 : 0) : l.kind == 'g' ? (hr > 11 || hr < .5 ? .8 : 0) : l.kind == 'f' ? (n == "boiler" ? .85 : (hr > 6.5 && hr < 23 ? .5 : 0)) : 0;
            l.on += (want - l.on) * std::min(1., dt * 2.5);
            l.speed += (-l.swing * 9 - l.speed * .55 - r.push * .11) * dt;
            l.swing = std::max(-1.1, std::min(1.1, l.swing + l.speed * dt));
        }
        if (!r.water.empty()) {                 // it slops the way it was pushed
            const int m = (int) r.water.size();
            for (int x = 1; x + 1 < m; ++x) r.flow[x] += ((r.water[x - 1] + r.water[x + 1]) * .5 - r.water[x]) * 60 * dt - r.water[x] * .6 * dt - r.push * .25 * (x - m / 2.) / m * dt;
            for (int x = 0; x < m; ++x) { r.flow[x] *= 1 - .5 * dt; r.water[x] = std::max(-1.6, std::min(1.6, r.water[x] + r.flow[x] * dt)); }
        }
    }
    for (size_t i = 0; i < things.size();) {
        Thing& t = things[i];
        const Being& b = who[t.to];
        const Room& r = rooms[b.room];
        const double tx = r.x + b.x + 6, ty = r.y + r.H() - 6, go = tx - t.x;
        t.x += (go > 0 ? 1 : -1) * std::min(std::abs(go), 14 * dt);
        t.y += (ty - t.y) * std::min(1., dt * 2);
        if (std::abs(go) < 1) { who[t.to].holds = t.art; things.erase(things.begin() + i); } else ++i;
    }
    for (size_t i = 0; i < said.size();) { said[i].shown += dt; if ((said[i].left -= dt) <= 0) said.erase(said.begin() + i); else ++i; }

    family(dt);
    if ((lightDue -= dt) <= 0) {
        lightDue = .12;
        for (size_t i = 0; i < rooms.size(); ++i) light(rooms[i], (int) i);
    }
    if ((pastDue -= dt) <= 0) {                 // what the telly will show in a minute
        pastDue = 1;
        std::string s((size_t) cols * floors, ' ');
        const auto g = grid();
        for (size_t i = 0; i < g.size(); ++i) if (g[i] >= 0) s[i] = (char) ('A' + g[i]);
        past.push_back(s);
        if (past.size() > 60) past.pop_front();
        if ((int) clock % 4 == 0) catThinks();
        cloud += ((std::sin(now() / 5200) + std::sin(now() / 1730 + 2) > .9 ? 1 : .1) - cloud) * .02;
        rain += ((cloud > .75 ? 1 : 0) - rain) * .03;
    }
    if (!plan.empty()) {
        Step now = std::move(plan.front());      // taken out first: a step may put a new plan in place of this one
        plan.pop_front();
        if (!now(dt)) plan.push_front(std::move(now));
        if (plan.empty()) wait = pauseLow + roll() * (pauseHigh - pauseLow);
    } else if (alone && (wait -= dt) <= 0) {
        choose();
        if (plan.empty()) wait = pauseLow + roll() * (pauseHigh - pauseLow);
    }
}

// Which cells the camera has: the whole desk, or 160 x 45 of them (twice the size) round the room or the two rooms the shot is of.
void House::view(double& x, double& y, double& w) const {
    x = 0; y = -1; w = W;
    if (shotNow == "wide" || W < 300) return;
    if (shotNow == "menu") { w = W / 2; return; }
    if (shotNow == "about") { x = W / 4; y = H / 2 - 22; w = W / 2; return; }
    if (shotNow == "stack") { x = std::max(0., left + cols * kWide / 2. - W / 4.); y = H + 1 - 45; w = W / 2; return; }
    if (shotNow == "gary") { x = W / 2; y = H + 1 - 45; w = W / 2; return; }
    std::istringstream in(shotNow);
    std::string word;
    in >> word;
    double x0 = 1e9, x1 = -1e9, y1 = 0;
    while (in >> word) { const int i = find(word); if (i < 0) continue; const Room& r = rooms[i]; x0 = std::min(x0, r.x); x1 = std::max(x1, r.x + r.W()); y1 = std::max(y1, r.y + r.H()); }
    if (x1 < x0 || x1 - x0 > 158) return;
    w = W / 2;
    x = std::max(0., std::min((double) W - w, (x0 + x1 - w) / 2));
    y = std::max(-1., std::min(H + 1. - 45, y1 - 14 - 15.));
}

// ---------------------------------------------------------------- to keep

std::string House::state() const {
    std::ostringstream o;
    for (const Room& r : rooms) o << r.kind->name << "," << r.col << "," << r.floor << ";";
    o << "|" << who[kWib].room << "," << who[kWob].room << "|";
    for (const auto& c : count) o << c.first << "=" << c.second << ";";
    o << "|" << dayOf;
    return o.str();
}

bool House::restore(const std::string& s) {
    std::vector<std::string> part;
    std::istringstream in(s);
    for (std::string p; std::getline(in, p, '|');) part.push_back(p);
    if (part.size() < 4) return false;
    std::vector<Move> to;
    std::istringstream r(part[0]);
    for (std::string p; std::getline(r, p, ';');) {
        char name[32]; int c, f;
        if (std::sscanf(p.c_str(), "%31[^,],%d,%d", name, &c, &f) != 3) return false;
        const int i = find(name);
        if (i < 0 || c < 0 || f < 0 || c + rooms[i].kind->w > cols || f + rooms[i].kind->h > floors) return false;
        to.push_back({i, c, f});
    }
    if (to.size() != rooms.size()) return false;
    glides.clear(); pointing = about = false; menuAt = -2; active = -1;
    for (const Move& m : to) { rooms[m.room].hand = 0; rooms[m.room].shut = false; rooms[m.room].down = rooms[m.room].downTo = 1; rooms[m.room].col = m.col; rooms[m.room].floor = m.floor; place(rooms[m.room]); }
    int a, b;
    if (std::sscanf(part[1].c_str(), "%d,%d", &a, &b) == 2 && a >= 0 && b >= 0 && a < (int) rooms.size() && b < (int) rooms.size()) {
        who[kWib].room = a; who[kWib].x = who[kWib].to = seatFor(kWib, a);
        who[kWob].room = b; who[kWob].x = who[kWob].to = seatFor(kWob, b);
    }
    const std::time_t t = (std::time_t) now();
    if (std::atoi(part[3].c_str()) == std::localtime(&t)->tm_yday) {
        std::istringstream c(part[2]);
        for (std::string p; std::getline(c, p, ';');) { const size_t e = p.find('='); if (e != std::string::npos) count[p.substr(0, e)] = std::atoi(p.c_str() + e + 1); }
    }
    doors();
    return true;
}

std::string House::json() const {
    std::ostringstream o;
    double vx, vy, vw;
    view(vx, vy, vw);
    o << "{\"hour\":" << hour() << ",\"sun\":" << sunHeight() << ",\"shot\":\"" << shotNow << "\",\"view\":[" << vx << "," << vy << "," << vw << "],\"busy\":" << (plan.empty() ? "false" : "true") << ",\"carried\":" << carried.size() << ",\"left\":" << left << ",\"ground\":" << ground << ",\"rain\":" << rain << ",\"rooms\":[";
    for (size_t i = 0; i < rooms.size(); ++i) {
        const Room& r = rooms[i];
        o << (i ? "," : "") << "{\"name\":\"" << r.kind->name << "\",\"shut\":" << (r.shut ? "true" : "false") << ",\"plugged\":" << (r.plugged ? "true" : "false") << ",\"down\":" << r.down << ",\"col\":" << r.col << ",\"floor\":" << r.floor << ",\"x\":" << (int) r.x << ",\"y\":" << (int) r.y << ",\"w\":" << r.W() << ",\"h\":" << r.H() << ",\"hand\":" << r.hand << ",\"lit\":" << (r.lamps.empty() ? 0 : r.lamps[0].on) << "}";
    }
    o << "],\"wib\":\"" << (who[kWib].room < 0 ? "" : rooms[who[kWib].room].kind->name) << "\",\"wob\":\"" << (who[kWob].room < 0 ? "" : rooms[who[kWob].room].kind->name) << "\",\"cat\":\"" << (who[kCat].room < 0 ? "" : rooms[who[kCat].room].kind->name) << "\",\"count\":{";
    bool first = true;
    for (const auto& c : count) { o << (first ? "" : ",") << "\"" << c.first << "\":" << c.second; first = false; }
    o << "}}";
    return o.str();
}

}  // namespace removals
