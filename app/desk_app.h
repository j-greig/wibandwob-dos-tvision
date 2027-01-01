// A desk app: a small program somebody wrote in a few lines of text, or asked for in a sentence (docs/desk-apps.md).
//
//   app Tea timer
//   about Times a pot of tea.
//   can sound
//   keep minutes = 4
//   let left = 0
//   big {mmss(left)}
//   meter left of minutes * 60
//   button Start : left = minutes * 60
//   button + : minutes = minutes + 1
//   every 1 if left > 0 : left = left - 1; ring if left == 0
//
// Blocks end with `end` and hold one another: box, row, if. A map is a place to walk about in (desk_app_map.cpp).
//
// This file is the language: what a file says, its values, and what happens when something in it is pressed. The window
// is desk_app_window.cpp, and what writes an app from a sentence is desk_app_make.cpp. There is no way to loop, wait or
// name a file in the language, so an app always ends its turn, and it reaches the desk only through `run`, which asks
// `may` first.
#pragma once

#include "big_button.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "command_scope.h"

struct TEvent;

namespace deskapp {

struct Value {
    bool isNumber = true;
    double n = 0;
    std::string s;
    Value() = default;
    Value(double v) : n(v) {}
    Value(const std::string& v) : isNumber(false), s(v) {}
    double number() const;                                    // of text that is no number: 0
    bool numeric() const;                                     // a number, or text that reads as one
    std::string text() const;
    bool yes() const { return isNumber ? n != 0 : !s.empty() && s != "0"; }
};

struct List { std::vector<std::string> items; std::vector<bool> ticked; int at = 0;  bool head = false; };

struct Ink { int ink = -1, paper = -1; };                    // EGA 0-15; -1 is what is around it

struct Item {                                                 // something in the window; the ones in a block come after it
    enum Kind { Text, Big, Field, Button, Check, Meter, Show, Art, Line, Gap,
                Row, Box, If, Head, Foot, Menu, Entry, Tabs, Choice, Table, Chart, Feed, Ticker, Place, Page } kind;
    std::string text;                                         // its words, with {expressions} in them
    std::string name;                                         // the value, list or map it shows
    std::string a, b;                                         // a meter's expressions; a = an If's condition
    int rows = 1;
    std::string act;                                          // what pressing it does
    int line = 0;
    int up = -1;                                              // the block it is in, or -1 for the window
    big::Look look;                                           // of a Button with a big label
    bool centred = false;                                     // its words are
    int edge = -1;                                            // the colour of a box's frame and title
    bool snug = false;                                        // a box no taller than what is in it
    Ink colour;
    std::string colourBy;                                     // or an expression that says which
    std::map<std::string, Ink> dyes;                          // of single letters of a drawing
    std::vector<int> widths;                                  // of what is in a Row; 0 shares what is left
    std::vector<std::string> options;                         // of Tabs and Choice; the headings of a Table
    bool placed = false, middle = false;                      // `at X Y`, `at centre`: over the rest, not in the flow
    int px = 0, py = 0, pw = 0, ph = 0;
    std::string pxBy, pyBy;                                   // expressions for them

    bool block() const { return kind == Row || kind == Box || kind == If || kind == Menu; }
    bool holds() const {                                      // it can have the focus
        return kind == Button || kind == Field || kind == Check || kind == Show || kind == Menu || kind == Tabs || kind == Choice || kind == Table || kind == Place || kind == Page;
    }
};

// One letter of a map: how it looks and what it does.
struct Tile {
    std::string glyph;                                        // "" is the letter itself
    Ink colour;
    bool solid = false, take = false, push = false;
    enum Course { Fly, Roll, Pace } course = Fly;             // at the end of its line: gone, in again at the other side, back
    bool any = false;                                         // what walks by itself sets off its actions too
    bool slide = false;                                       // ice: the player goes on over it
    bool sideways = false;                                    // the player walks left and right only
    enum Way { Still, Wander, Chase, Flee, Seek, Left, Right, Up, Down } way = Still;
    std::string goal;                                         // the letter a seek goes to
    double slow = 1;                                          // how hard a step onto it is, for a seek
    double seconds = 0.5;                                     // between steps
    std::string act;
    int line = 0;
};
struct Thing { std::string tile; int x = 0, y = 0; double next = 0, spoke = 0; int turn = 1; };
struct Map {
    int w = 0, h = 0;
    std::string floor = " ";
    std::vector<std::string> base;                            // a letter for each cell, what moves taken out
    std::vector<Thing> things;                                // what moves; the player's tile is @
    struct Sign { int x, y; std::string words; Ink colour; };
    std::vector<Sign> signs;
    const std::string& at(int x, int y) const { return base[(size_t)y * w + x]; }
    std::string& at(int x, int y) { return base[(size_t)y * w + x]; }
    bool in(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    int thing(const std::string& tile) const { for (size_t i = 0; i < things.size(); ++i) if (things[i].tile == tile) return (int)i; return -1; }
};

// The colours of a window: one of the named schemes, or worked out from two colours.
struct Scheme { Ink page, lit, dim, bar, button, field, pick, pop; bool pair = false; };      // pair: worked out from two
bool schemeOf(const std::string& words, Scheme& out);         // "green", "yellow on brown"
bool inkOf(const std::string& words, Ink& out);               // "bright green on black"; true when all of it was read
struct Every { double seconds = 1; std::string when, act; double next = 0; int line = 0; };
struct When { std::string when, act; bool was = false; int line = 0; };
struct Key { std::string key, act; int line = 0; };

class App {
public:
    // "" or what is wrong and on which line.
    std::string parse(const std::string& text);

    std::string source, title, about, by, from;               // from: the desk or visitor it came from, "" for one made here
    bool coloured = false;                                    // it has a scheme; without one it looks like the desk
    Scheme scheme;
    std::vector<std::pair<std::string, Ink>> tints;           // `tint OOPS red`: lines of lists that have the word
    std::string schemeBy, groundBy;                           // expressions for the colours of the window and its ground
    std::string ground;                                       // what the window is filled with, "" is nothing
    Ink groundInk;
    bool sized = false;                                       // it says how wide it is
    bool whole = false;                                       // as wide and tall as the desk
    int width = 40, height = 0;                               // height 0: as much as it holds
    ww::Scopes can;                                           // what its label asks for
    std::vector<Item> items;
    std::vector<Every> every;
    std::vector<When> when;
    std::vector<Key> keys;
    std::string atStart;

    std::map<std::string, Value> values;
    std::map<std::string, List> lists;
    std::map<std::string, Map> maps;
    std::map<std::string, Tile> tiles;
    std::map<std::string, std::string> sums;                  // `calc NAME = EXPRESSION`: worked out each time it is read
    std::map<std::string, int> deedLines;                     // where each was written
    std::map<std::string, std::string> deeds;                 // `do NAME : ACTIONS`
    std::string wanted;                                       // what `focus NAME` asked for, until the window has done it
    std::string saying;                                       // what `say` said last, until a key

    bool shown(int item) const;                               // none of the blocks it is in is an If that is false
    const Tile& tile(const std::string& t) const;
    // The player of a map takes a step. False when there is no player in it.
    bool walk(const std::string& map, int dx, int dy);
    bool step(const std::string& map, int dx, int dy);
    bool hears = false;                                       // `said` is what a command answered
    void fresh();                                             // colours and places that expressions say
    std::string pressed(int item, const std::string& option); // one of its options was

    // What the values and lists that are kept hold, as text; and back. Only names the app has are taken.
    std::string kept() const;
    void restore(const std::string& text);

    bool moves() const { return !every.empty() || clock || flips || !maps.empty(); }    // it needs a timer
    void begin(double now);
    // Goes on from where the app stood before its text was changed: every value, list and map whose own line is the same
    // has what it held, and every timer whose line is the same goes on from where it was. In place of begin().
    void goOn(const App& before, double now);
    mutable std::string unfound;                              // field() asked an answer for a word that is not in it. Told by app_state only: `said` may well be the answer to another command for a moment
    std::string wrong;                                        // why something it did by itself was refused, until the window has read it
    bool tick(double now);                                    // true when something ran
    std::string act(const std::string& actions);              // "" or an error
    std::string fill(const std::string& text) const;          // {expressions} in their places
    Value eval(const std::string& expression, std::string* err = nullptr) const;

    // Set by the window. run answers why it may not, or ""; what the command said comes later, in answered().
    std::function<std::string(const std::string& command, const std::map<std::string, std::string>& kv)> run;
    std::function<void()> ring;
    std::function<std::string(const std::string& side)> beside;                // the ids of the windows next to its own
    std::function<bool(const std::string& window, const std::string& what, int& out)> where;      // x y w h of a window
    void answered(const std::string& text);                   // the value `said`
    bool has(const std::string& name) const { return values.count(name) || lists.count(name) || sums.count(name); }
    bool changed = false;                                     // a kept value did, since the window last looked

private:
    std::vector<std::string> keeps;                           // names, in the order they were written
    bool clock = false;                                       // it shows the time
    std::string check();
    void set(const std::string& name, const Value& v);
    void settle();                                            // the `when` lines, until nothing new is true
    std::string parseMap(const std::string& name, const std::vector<std::string>& rows, int line);
    std::string mapAct(const std::string& what, const std::string& rest, bool* handled);
    bool creep(double now);                                   // what walks by itself
    bool fly(const std::string& map, size_t thing, double now);   // one that goes on in a line; false when it is gone
    bool roll(const std::string& map, size_t thing);
    std::vector<double> wayTo(const Map& m, const std::string& goal) const;
    bool seek(const std::string& map, size_t thing, const std::vector<double>& far, double now);
    void touch(const std::string& map, int thing, const std::string& by);            // it met the player
    struct { std::string map, tile; int x = 0, y = 0; } about_;        // the one thing or cell the ACTIONS of a tile are about: `become`
    void meant(const std::string& map, const std::string& tile, int x, int y) { about_.map = map; about_.tile = tile; about_.x = x; about_.y = y; }
    struct Later { double at; std::string act; };
    std::vector<Later> later;                                 // `after 2 ...`
    std::map<std::string, std::string> flaps;                 // `flip NAME = ...`: what each value is on its way to
    double nextFlap = 0;
    bool flips = false;                                       // its text has a flip in it
    bool turn(double now);                                    // the letters that are not there yet, one flap on
    double at = 0;                                            // when the last tick was
    std::map<std::string, Value> firstValues;                 // for `restart`
    std::map<std::string, List> firstLists;
    int deedsDeep = 0;
    std::string refused;                                      // what the desk said to a run in this line
    mutable int sumsDeep = 0;
    std::string floorAt(const Map& m, int x, int y) const;
    std::map<std::string, Map> firstMaps;                     // as they were written, for `reset`
    std::map<std::string, std::string> written;               // name -> how the app sets it at first
    friend struct Reader;
};

// The same text with its `from` line set (or taken out when it is empty): done to an app that arrives.
std::vector<std::string> argsOf(const std::string& s);         // "!" x(sky) y(sky) - 1  is three
const std::vector<std::pair<const char*, const char*>>& screens();        // the ones that come with the desk (screens/): name, text
std::string faults(const std::string& text);                    // every mistake in it, "" for none; parse() stops at the first
std::string language();                                       // how an app is written, for whoever writes one
void handMoves(const TEvent& ev);                                   // the hand on an app goes on, or is let go: a mouse event that is sent to a window and not to the desk
bool takesKey(TEvent& ev);                                    // the app in front has named this F key; it is done
std::string withFrom(const std::string& text, const std::string& from);
bool shelved(const std::string& name, std::string& text);      // an app of this desk's shelf, by the name it has there

// Above 0 while a program is read to find its mistakes. It is read again whenever its file is touched, and reading it must not
// throw the dice, or a desk with a seed plays two different games according to how fast the disk was.
extern int reading;

}  // namespace deskapp
