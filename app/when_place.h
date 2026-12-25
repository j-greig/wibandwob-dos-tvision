// One place, at any time: the picture behind the windows of docs/when.md.
//
// Pure drawing with no desktop in it. x 0 is the middle of the desk and y 0 is the ground beside
// the stone; y grows downwards. A word left at one time is known to every later time, and each
// time has its own way of knowing it.
#ifndef WW_WHEN_PLACE_H
#define WW_WHEN_PLACE_H

#include <string>
#include <vector>

namespace when {

struct Cell { std::string g {" "}; int fg {7}, bg {0}; };

struct Picture {                       // a piece of the place: w by h cells with its corner at x, y
    int x, y, w, h;
    std::vector<Cell> cells;
    Picture(int x_, int y_, int w_, int h_) : x(x_), y(y_), w(w_), h(h_), cells(w_ * h_) {}
    Cell* at(int px, int py) { return px < x || py < y || px >= x + w || py >= y + h ? nullptr : &cells[(py - y) * w + px - x]; }
};

struct Left { std::string word; int age; int x; };          // a word somebody left
enum Who { wib, wob };
struct Waiting { Who who; int age; int x; std::string says; bool walking {false}; };

int ages();
const char* ageName(int age);           // "900 years ago"
const char* ageId(int age);             // "castle", the name the commands use
int ageOf(const std::string& id);       // by id or number; -1 when there is none
int nowAge();
int ground(int age, int x);             // the row of the ground there
const char* catSays(int age);
const Left* knownAt(const std::vector<Left>& left, int age);    // the word this age has, or nullptr

const int kStone = 6;                   // where the stone starts, and the cat with it
const int kMeet = 15;                   // where they said they would meet: beside it

void paint(Picture& p, int age, int frame, const std::vector<Left>& left);
void paintBeings(Picture& p, int age, int frame, const std::vector<Waiting>& waiting, bool cat, const std::string& catLine);

}  // namespace when

#endif  // WW_WHEN_PLACE_H
