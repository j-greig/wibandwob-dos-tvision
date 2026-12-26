// The house of removals (docs/removals.md): rooms that are carried to whoever wants them. This part knows no Turbo Vision:
// it keeps the plan, the light and the family, and draws a room, the outside or the whole of it into cells.
#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace removals {

struct Cell { char32_t ch {' '}; uint8_t fg {7}, bg {0}; };
struct Picture {
    int W {0}, H {0};
    std::vector<Cell> c;
    Picture() = default;
    Picture(int w, int h, Cell fill = {}) : W(w), H(h), c((size_t) w * h, fill) {}
    Cell* at(int x, int y) { return x < 0 || y < 0 || x >= W || y >= H ? nullptr : &c[(size_t) y * W + x]; }
    void put(int x, int y, char32_t ch, int fg, int bg = -1) { if (Cell* p = at(x, y)) { p->ch = ch; p->fg = (uint8_t) fg; if (bg >= 0) p->bg = (uint8_t) bg; } }
    // A space is left alone; a backquote is a space that is drawn.
    void text(int x, int y, const std::u32string& s, int fg, int bg = -1, bool solid = false);
};
std::u32string wide(const std::string& utf8);
std::string narrow(const std::u32string& s);

const int kWide = 24, kTall = 14;               // a module, with the frame

struct Lamp { int x, drop; double reach; char kind; double swing {0}, speed {0}, on {0}; };
struct Tint { int colour, x, y, w, h; };
struct Kind {                                   // a room as rooms.txt has it
    std::string name, title, needs;
    int w {1}, h {1};
    std::vector<int> seats;
    std::vector<Lamp> lamps;
    std::vector<Tint> tints;
    std::vector<std::u32string> art;
};
struct Room {
    const Kind* kind {nullptr};
    int col {0}, floor {0};                     // the module its left bottom is in; floor 0 is on the ground
    double x {0}, y {0};                        // where its left top is, in cells of the desk
    double push {0};                            // how fast it is being carried sideways, for what hangs and slops in it
    int hand {0};                               // who carries it: 0 nobody, 1 Wib, 2 Wob, 3 the person at the desk, 4 nobody and it is not in the house either
    int z {0};
    bool shut {false};                          // closed: there is no window
    bool plugged {false};                       // a calculator is where it was
    double down {1}, downTo {1};                // rolled up to its title bar at 0
    double door[2] {0, 0};                      // rows open to the next room, left and right
    bool outer[2] {true, true};                 // nothing there but weather
    std::vector<Lamp> lamps;
    std::vector<float> warm, cool;
    std::vector<double> water, flow;
    double lit {0}, empty {99};
    int W() const { return kind->w * kWide; }
    int H() const { return kind->h * kTall; }
};

enum Who { kWib, kWob, kCat, kNiff, kBart, kMech, kWibbler, kWibbler2, kDonkey, kEverybody };
struct Being {
    int room {-1};
    double x {0}, to {0};                       // the left of it, inside the room
    std::deque<int> way;                        // rooms still to go through
    double blink {0}, talk {0}, hop {0}, still {0};
    bool asleep {false};
    std::string holds;
};
struct Speech { int who; std::string text, title; double left {0}, shown {0}; bool typing {false}; };
struct Thing { std::string art; double x, y; int to; double t {0}; bool on {false}; };

struct Move { int room, col, floor; };
struct Glide { int room; double x1, y1, wait, takes; int col {-1}, floor {-1}; double t {0}, x0 {0}, y0 {0}; bool going {false}; };
struct Over { Picture p; int x, y; };           // a menu, a dialog or the pointer: above every window

struct Carry { Move m; int hand; double t {0}, takes {1}, x0, y0, x1, y1; };

class House {
public:
    void begin(int width, int height, unsigned seed);
    void step(double dt);                       // seconds
    void setTime(double epoch, double pace) { base = epoch; since = 0; rate = pace; }
    double now() const { return base + since * rate; }
    double hour() const;                        // local, 0 to 24

    // What the outside asks of it.
    bool ask(int who, const std::string& room);         // by hand: bring it
    bool formation(const std::string& kind);
    bool drop(int room, double x, double y);            // the person let go of a window
    void hold(int room, bool on, double x, double y);
    std::string state() const;                          // to keep, and to begin from
    bool restore(const std::string& s);
    std::string json() const;
    int find(const std::string& name) const;
    void view(double& x, double& y, double& w) const;   // where the camera is, in cells

    Picture draw(int room);                             // with its frame
    void outside(Picture& p);                           // all that is behind the windows
    std::vector<Over> overs() const;
    Picture whole();                                    // everything, as the desk shows it
    Picture bubble(const Speech& s) const;
    void bubblePlace(const Speech& s, int& x, int& y) const;

    int W {320}, H {88}, cols {11}, floors {6}, left {3}, ground {84};
    std::vector<Room> rooms;
    Being who[kEverybody];
    std::vector<Speech> said;
    std::vector<Thing> things;
    std::vector<Carry> carried;
    std::map<std::string, int> count;                   // what Wob has on the list
    std::function<void(const std::string&)> heard = [](const std::string&) {};
    std::function<std::pair<std::string, std::string>(const std::string&)> understand;    // a sentence, to the two rooms in it
    bool alone {true};                                  // it finds things to do by itself
    double pauseLow {20}, pauseHigh {75};
    bool loose() const { for (const Room& r : rooms) if (r.hand == 4) return true; return false; }
    bool shutBy(int room);                              // the person clicked its close button
    int active {-1};                                    // the window in front, while they are loose
    std::string shotNow {"wide"};

private:
    using Step = std::function<bool(double)>;
    std::deque<Step> plan;
    double base {0}, since {0}, rate {1}, clock {0}, wait {4}, lightDue {0}, nextShape {240};
    std::mt19937 dice;
    int top {1}, asked {-1}, shape {-1}, dayOf {-1}, oddly {0};
    std::deque<int> recent;
    std::deque<std::string> past;                       // the letters of the house, one picture a second, for the telly
    double pastDue {0};
    bool table {false};
    double rain {0}, cloud {0}, wetDue {0};

    double roll() { return std::uniform_real_distribution<double>(0, 1)(dice); }
    void place(Room& r);
    std::vector<int> grid(int without = -1) const;
    int below(const std::vector<int>& g, int w, int col, int floor) const;
    bool best(std::vector<int>& g, int room, int& col, int& floor, const std::function<double(int, int)>& cost);
    std::vector<Move> beside(int a, int b);
    void carry(const std::vector<Move>& moves, int first);
    void doors();
    void light(Room& r, int me);
    double sunHeight() const;
    double sunrise() const, sunset() const;
    void family(double dt);
    void catThinks();
    std::vector<int> route(int from, int to) const;
    int seatFor(int who, int room) const;
    int roomBy(int who) const { return this->who[who].room; }
    void say(int who, const std::string& text, double secs = 0);
    void shot(const std::string& what);
    void choose();
    void act(int askIndex);
    void bring(int who, int room, const std::string& item, const std::string& reply, bool go);
    void arrange(const std::string& kind);
    std::vector<Move> into(int room, int col, int floor);   // there, whatever is there now
    void gary();
    // The desk's own moves, with a pointer to see them by.
    std::vector<Glide> glides;
    double px {0}, py {0}, pw {0};                      // the pointer, and how long it stays
    bool pointing {false}, about {false};
    int menuAt {-2};                                    // the row that is lit in the Window menu; -2: it is not open
    void point(double x, double y, double secs);
    void click();
    void choose(const std::string& item);               // from the Window menu
    void cascade(bool opening);
    void tile(const std::string& shape);
    void flat();
    void closing(int room, bool plug = false);
    std::vector<std::string> menu() const;
    void settle(const std::vector<Move>& all);
    void start(const std::string& name);
    std::string aside(int who);                         // what somebody says who was not asked
    void later(double secs);
    void then(std::function<void()> f);
    void drawBeing(Picture& p, int w, int x, int feet, const Room& r, int ox, int oy);
    void inside(Picture& p, Room& r, int me);
};

}  // namespace removals
