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
// This file is the language: what a file says, its values, and what happens when something in it is pressed. The window
// is desk_app_window.cpp, and what writes an app from a sentence is desk_app_make.cpp. There is no way to loop, wait or
// name a file in the language, so an app always ends its turn, and it reaches the desk only through `run`, which asks
// `may` first.
#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "command_scope.h"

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

struct List { std::vector<std::string> items; std::vector<bool> ticked; int at = 0; };

struct Item {                                                 // something in the window, from the top down
    enum Kind { Text, Big, Field, Button, Check, Meter, Show, Art, Line, Gap } kind;
    std::string text;                                         // its words, with {expressions} in them
    std::string name;                                         // the value or list it shows
    std::string a, b;                                         // a meter's expressions
    int rows = 1;
    std::string act;                                          // what pressing it does
    int line = 0;
};
struct Every { double seconds = 1; std::string when, act; double next = 0; int line = 0; };
struct When { std::string when, act; bool was = false; int line = 0; };
struct Key { std::string key, act; int line = 0; };

class App {
public:
    // "" or what is wrong and on which line.
    std::string parse(const std::string& text);

    std::string source, title, about, by, from;               // from: the desk or visitor it came from, "" for one made here
    int width = 40, height = 0;                               // height 0: as much as it holds
    ww::Scopes can;                                           // what its label asks for
    std::vector<Item> items;
    std::vector<Every> every;
    std::vector<When> when;
    std::vector<Key> keys;
    std::string atStart;

    std::map<std::string, Value> values;
    std::map<std::string, List> lists;

    // What the values and lists that are kept hold, as text; and back. Only names the app has are taken.
    std::string kept() const;
    void restore(const std::string& text);

    bool moves() const { return !every.empty() || clock; }    // it needs a timer
    void begin(double now);
    bool tick(double now);                                    // true when something ran
    std::string act(const std::string& actions);              // "" or an error
    std::string fill(const std::string& text) const;          // {expressions} in their places
    Value eval(const std::string& expression, std::string* err = nullptr) const;

    // Set by the window. run answers why it may not, or ""; what the command said comes later, in answered().
    std::function<std::string(const std::string& command, const std::map<std::string, std::string>& kv)> run;
    std::function<void()> ring;
    void answered(const std::string& text);                   // the value `said`
    bool has(const std::string& name) const { return values.count(name) || lists.count(name); }
    bool changed = false;                                     // a kept value did, since the window last looked

private:
    std::vector<std::string> keeps;                           // names, in the order they were written
    bool clock = false;                                       // it shows the time
    std::string check();
    void set(const std::string& name, const Value& v);
    void settle();                                            // the `when` lines, until nothing new is true
    friend struct Reader;
};

// The same text with its `from` line set (or taken out when it is empty): done to an app that arrives.
std::string language();                                       // how an app is written, for whoever writes one
std::string withFrom(const std::string& text, const std::string& from);
bool shelved(const std::string& name, std::string& text);      // an app of this desk's shelf, by the name it has there

}  // namespace deskapp
