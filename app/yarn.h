// What the back of the desk (desk_back.cpp) needs to know about the strings (yarn.cpp). Places are in the world: columns,
// and rows counted twice.
#pragma once

#include <string>
#include <vector>

struct TScreenCell;

namespace yarn {

struct Plug { std::string id, other; bool out; int ink; };
std::vector<Plug> plugs(const std::string& window);              // what is tied to it, those that leave it first
double total(const std::string& id);                             // how long it hangs, 0 when there is no such string
void at(const std::string& id, double s, double& x, double& y);
void weigh(const std::string& id, double s, double kilos);       // somebody stands on it, until the next step of the string
void row(int y, TScreenCell* cells, int width);                  // the strings and their words, over one row of the desk
void again();                                                    // their ends have moved

}  // namespace yarn
